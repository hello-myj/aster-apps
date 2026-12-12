// Edit together three unmodified aster-sim excerpts per district.
// Render only the selected audio windows, preserving their playhead positions.
'use strict'
const fs=require('node:fs')
const {execFileSync}=require('node:child_process')
process.chdir(require('node:path').resolve(__dirname,'..'))
const ff=process.env.FFMPEG || (process.platform==='win32'?'../../aster-sim/.tools/desktop/ffmpeg.exe':'ffmpeg')
const {frames,step,sounds,cuts}=JSON.parse(fs.readFileSync('build/reel/track.json'))
const jobs=[],files=new Map(),active=new Map(),audio=new Map()
const rate=44100
const samples=ms=>Math.round(ms*rate/1000)
function stop(id,at){
  if(active.has(id))active.get(id).end=at
  active.delete(id)
}
for(const m of sounds){
  const id=(m.op==='start'||m.op==='stop')?'music':m.handle
  if(m.op==='effect-load')files.set(id,m.name)
  if(['effect-unload','stop','start','effect'].includes(m.op))stop(id,m.at)
  if(m.op==='start'||m.op==='effect'){
    const track={name:m.name||files.get(id),at:m.at,end:Infinity,
      gain:(m.desc?.gain??65536)/65536,pitch:(m.desc?.pitch??65536)/65536}
    jobs.push(track)
    active.set(id,track)
  }
}
function decode(name){
  if(!audio.has(name)){
    const buf=execFileSync(ff,['-v','error','-i',name,'-f','f32le','-ac','2','-ar',String(rate),'pipe:1'],
      {maxBuffer:48e6,windowsHide:true})
    audio.set(name,new Float32Array(buf.buffer,buf.byteOffset,buf.byteLength/4))
  }
  return audio.get(name)
}
const mix=new Float32Array(samples(frames*step)*2)
let startFrame=0
for(const cut of cuts){
  const from=cut.start*step,to=from+cut.frames*step
  const write=samples(startFrame*step),length=samples((startFrame+cut.frames)*step)-write
  for(const cue of jobs){
    if(cue.at>=to||cue.end<=from)continue
    const pcm=decode(cue.name),source=samples(cue.at-from)
    const end=Math.min(length,samples(cue.end-from),source+Math.floor(pcm.length/2/cue.pitch))
    for(let i=Math.max(0,source);i<end;i++){
      const j=2*Math.floor((i-source)*cue.pitch),out=2*(write+i)
      const volume=cue.gain*Math.min(1,(end-i)/48)
      mix[out]+=pcm[j]*volume;mix[out+1]+=pcm[j+1]*volume
    }
  }
  for(let i=0;i<length;i++){
    const fade=Math.min(1,i/(rate*.035),(length-i)/(rate*(startFrame+cut.frames===frames ? .42 : .055)))
    mix[(i+write)*2]*=fade;mix[(i+write)*2+1]*=fade
  }
  startFrame+=cut.frames
}
let peak=0
for(const k of mix)peak=Math.max(peak,Math.abs(k))
if(!peak||startFrame!==frames||[1,2,3,4,5,6].some(id=>!audio.has('res/audio/boss'+id+'.mp3')))throw Error('Incomplete excerpt')
for(let i=0;i<mix.length;i++)mix[i]*=.95/peak
execFileSync(ff,['-v','error','-y','-framerate','1000/'+step,'-i','build/reel/%d.png',
  '-f','f32le','-ar',String(rate),'-ac','2','-i','pipe:0','-frames:v',String(frames),
  '-c:v','libx264','-preset','fast','-crf','16','-pix_fmt','yuv420p','-c:a','aac','-b:a','160k',
  '-movflags','+faststart','dist/Districts.mp4'],{windowsHide:true,input:Buffer.from(mix.buffer)})
console.log(frames,frames*step,'ms',cuts.length,'clips',fs.statSync('dist/Districts.mp4').size,'bytes')
