// Mix the actual PCM voices issued by the app, including continuously
// interpolated engine pitch and loop-point crossfades. The uncut version
// also follows the background player's real file-change events.
'use strict'
const {execFileSync}=require('node:child_process')
const {sim}=require('../tests/sim.cjs')
const {EffectVoice}=sim('audio-effects')
const SR=48000
function sample(voice,phase){
  const p=Math.floor(phase),f=phase-p
  const a=voice.pcm[p]||0,b=voice.pcm[p+1]||0
  return a+(b-a)*f
}
function signal(voice,at){
  voice.sync(at)
  if(!voice.playing||voice.paused)return 0
  const p=voice.phase
  let s=sample(voice,p)
  if(voice.loop&&voice.fade&&p>=voice.end-voice.fade){
    const delta=p-(voice.end-voice.fade),f=delta/voice.fade
    s=s*(1-f)+sample(voice,voice.start+delta)*f
  }
  return s*voice.gain/65536/32768
}
function track(ffmpeg,data){
  const bytes=execFileSync(ffmpeg,['-v','error','-i','pipe:0','-vn','-ar',String(SR),'-ac','2','-f','f32le','pipe:1'],
    {input:data,maxBuffer:SR*8*360,windowsHide:true})
  return new Float32Array(bytes.buffer,bytes.byteOffset,bytes.length/4)
}
function render(events,start,frames,ffmpeg=null,fps=30){
  const result=new Float32Array(frames*SR/fps*2)
  const channels=new Map()
  let j=0,bgm=null,origin=0
  function update(m){
    const h=m.handle
    switch(m.op){
    case 'effect-load':{
      const x=new EffectVoice(m.info)
      if(m.info.channels!==1)throw Error('Expected mono cue')
      const b=Buffer.from(m.data)
      x.pcm=new Int16Array(b.buffer,b.byteOffset+m.info.offset,m.info.frames)
      channels.set(h,x);break
    }
    case 'effect-unload':channels.delete(h);break
    case 'effect':channels.get(h).play(m.desc,m.at);break
    case 'effect-stop':channels.get(h).stop(m.ms,m.at);break
    case 'effect-params':channels.get(h).change(m.params,m.at);break
    case 'effect-suspend':for(const x of channels.values())x.suspend(m.paused,m.at);break
    case 'start':if(ffmpeg){bgm=track(ffmpeg,m.data);origin=m.at}break
    case 'stop':bgm=null;break
    }
  }
  for(let i=0;i<result.length/2;i++){
    const t=start*1000/fps+i*1000/SR
    while(j<events.length&&events[j].at<=t)update(events[j++])
    let s=0
    for(const x of channels.values())if(x.playing)s+=signal(x,t)
    let fade=Math.min(1,i/960,(result.length/2-i)/960)
    const p=Math.round((t-origin)*SR/1000)*2
    result[2*i]=fade*(s*.79+(bgm?bgm[p]||0:0)*.49)
    result[2*i+1]=fade*(s*.79+(bgm?bgm[p+1]||0:0)*.49)
  }
  return Buffer.from(result.buffer)
}
module.exports={render,SR}
