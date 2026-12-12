// Optional recorder for node tests/recruit.cjs --video. Keep the simulated
// frame interval, including menus, and follow music and SFX channel changes.
'use strict'
const fs=require('node:fs')
const {execFileSync}=require('node:child_process')
const ffmpeg=process.env.FFMPEG||(process.platform==='win32'?'../../aster-sim/.tools/desktop/ffmpeg.exe':'ffmpeg')
module.exports=(dt,dir,output)=>{
  const stream=fs.openSync(dir+'replay.mpng','w')
  const rate=48000,step=rate*dt/1000
  const voices=new Map(),playing=new Map(),events=[]
  let frames=0
  function stop(id){
    if(playing.has(id))playing.get(id).end=frames
    playing.delete(id)
  }
  function start(id,data,gain,pitch=1){
    stop(id)
    const event={id,data,gain,pitch,begin:frames}
    playing.set(id,event)
    events.push(event)
  }
  function sound(m){
    const h=m.handle
    if(m.op==='start')start('bg',m.data,.5)
    if(m.op==='stop')stop('bg')
    if(m.op==='effect-load')voices.set(h,Buffer.from(m.data))
    if(m.op==='effect-stop'||m.op==='effect-unload')stop(h)
    if(m.op==='effect')start(h,voices.get(h),(m.desc?.gain??65536)/65536,(m.desc?.pitch??65536)/65536)
  }
  function frame(encode){fs.writeFileSync(stream,encode('image/png'));frames++}
  function finish(){
    fs.closeSync(stream)
    const pcm=new Map(),mix=new Float32Array(frames*step*2)
    for(const {id,data,pitch,gain,begin,end=frames} of events){
      if(begin===end)continue
      if(!pcm.has(data)){
        const bytes=execFileSync(ffmpeg,['-v','error','-i','pipe:0','-ar',String(rate),'-ac','2','-f','f32le','pipe:1'],
          {input:data,maxBuffer:64000000,windowsHide:true})
        pcm.set(data,new Float32Array(bytes.buffer,bytes.byteOffset,bytes.length/4))
      }
      const wav=pcm.get(data)
      const count=Math.min((end-begin)*step,Math.floor((wav.length/2-1)/pitch))
      for(let t=0;t<count;t++){
        const pos=t*pitch,offset=Math.floor(pos),r=pos-offset
        const level=.70*gain*Math.min(1,(count-t)/(id==='bg'?2800:150),id==='bg'?t/1400:1)
        for(let c=0;c<2;c++){
          const i=offset*2+c
          mix[2*(begin*step+t)+c]+=level*(wav[i]+r*(wav[i+2]-wav[i]))
        }
      }
    }
    const peak=mix.reduce((n,s)=>Math.max(n,Math.abs(s)),0)
    if(!(peak>.02))throw Error('Missing mix')
    mix.forEach((s,i)=>mix[i]=s*Math.min(1,.95/peak,(mix.length-i)/38000))
    execFileSync(ffmpeg,['-v','error','-y','-f','image2pipe','-framerate','1000/'+dt,'-vcodec','png','-i',dir+'replay.mpng',
      '-f','f32le','-ar',String(rate),'-ac','2','-i','pipe:0','-c:v','libx264','-crf','15','-pix_fmt','yuv420p',
      '-c:a','aac','-b:a','192k','-movflags','+faststart',output],{input:Buffer.from(mix.buffer),windowsHide:true})
    console.log(output,frames,'frames',events.length,'cues',frames*dt/1000,'seconds')
  }
  return {frame,sound,finish}
}
