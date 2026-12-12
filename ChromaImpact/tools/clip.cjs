// Mix the actual audio event timeline from tests/tour.cjs. Each handle has
// one voice, so a new note on that handle interrupts the previous one.
const fs=require('node:fs'),{execFileSync}=require('node:child_process')
process.chdir(require('node:path').resolve(__dirname,'..'))
const {frames,step,sounds}=JSON.parse(fs.readFileSync('build/video/track.json'))
const ff=process.env.FFMPEG||'../../aster-sim/.tools/desktop/ffmpeg.exe'
const tracks=[],bank=new Map(),active=new Map(),files=new Map()
function stop(id,time){
  if(active.has(id)){active.get(id).stop=time;active.delete(id)}
}
for(const m of sounds){
  const key=m.handle??-1
  if(m.op==='effect-load')files.set(key,m.name)
  if(m.op==='effect-unload'||m.op==='stop'||m.op==='start'||m.op==='effect')stop(key,m.at)
  if(m.op==='effect'||m.op==='start'){
    const track={...m,name:m.name||files.get(key),stop:frames*step}
    active.set(key,track);tracks.push(track)
  }
}
let rate=44100
const mix=new Float32Array(Math.ceil(frames*step*rate/1000)*2)
for(let t of tracks){
  if(!bank.has(t.name)){
    const b=execFileSync(ff,['-v','error','-i',t.name,'-f','f32le','-ac','2','-ar',String(rate),'pipe:1'],{maxBuffer:50e6,windowsHide:true})
    bank.set(t.name,new Float32Array(b.buffer,b.byteOffset,b.byteLength/4))
  }
  const data=bank.get(t.name),gain=(t.desc?.gain??65536)/65536*.72,pitch=(t.desc?.pitch??65536)/65536
  const offset=Math.round(t.at*rate/1000)
  const n=Math.min(Math.round((t.stop-t.at)*rate/1000),Math.floor(data.length/2/pitch))
  for(let i=0;i<n;i++){
    const j=2*Math.floor(i*pitch)
    const amp=gain*Math.min(1,(n-i)/60)
    mix[(offset+i)*2]+=amp*data[j];mix[(offset+i)*2+1]+=amp*data[j+1]
  }
}
let peak=0
for(let x of mix)peak=Math.max(peak,Math.abs(x))
if(!peak)throw Error('Silent mix')
for(let i=0;i<mix.length;i++)mix[i]*=.93/peak
fs.writeFileSync('build/video/mix.f32le',Buffer.from(mix.buffer))
execFileSync(ff,['-loglevel','error','-y','-framerate','1000/'+step,'-i','build/video/%d.png','-f','f32le','-ar',String(rate),'-ac','2','-i','build/video/mix.f32le','-c:v','libx264','-crf','16','-pix_fmt','yuv420p','-c:a','aac','-b:a','160k','-movflags','+faststart','dist/GrayHarbor.mp4'],{windowsHide:true})
console.log('480x480',frames,frames*step,'ms',tracks.length,'audio cues',fs.statSync('dist/GrayHarbor.mp4').size,'bytes')
