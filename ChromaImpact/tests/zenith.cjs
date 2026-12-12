// 1.4.0 native ABI 4.7 capture. Inspect the displayed HUD and the audio
// events, with no guest memory hooks, seeded roster or simulated combat.
// node tests/zenith.cjs [--video] [--survey]   -> dist/Impact140.mp4
'use strict'
const assert=require('node:assert/strict')
const fs=require('node:fs')
const path=require('node:path')
const {createHash}=require('node:crypto')
const {execFileSync,spawn}=require('node:child_process')
const {once}=require('node:events')
const {Host}=require('../tools/sim-root.cjs')('host')
const {loadPackage}=require('../tools/sim-root.cjs')('package')
const {MemoryFS}=require('../tools/sim-root.cjs')('memory-fs')
const abi=require('../tools/sim-root.cjs')('sdk-compat.json').abi
process.chdir(path.resolve(__dirname,'..'))
const file='dist/riscv/osptek-p4/aster.chromaimpact.ast'
const pkg=loadPackage(file)
assert.match(pkg.manifest.version,/^1\.4\.\d+$/)
const version=pkg.manifest.version.replaceAll('.','')
assert.match(abi,/^4\.7\./,'Use the Aster Desktop 4.7 host for this test')
const rate=30,hz=48000
const video=process.argv.includes('--video'),survey=process.argv.includes('--survey')
const dir='build/zenith-'+version+'/'
const ffmpeg=process.env.FFMPEG||(process.platform==='win32'?'../../aster-sim/.tools/desktop/ffmpeg.exe':'ffmpeg')
const hash=b=>createHash('sha256').update(b).digest('hex')
const report={version:pkg.manifest.version,abi,wasm:hash(pkg.wasm),package:hash(fs.readFileSync(file)),
  rate,hz,scenes:[],events:[],checks:[],muted:[],diagnostics:[],stills:[],frames:0}
const heroes=['rei','ryo','saku','shion','hina']
const lowPitch=[65536,47800,78600,84700,68700]
const actor=name=>/^effort_[a-z]+_.+\.wav$/.test(name)
const effortTicks=[[27,131],[53,121],[49,134],[40,53],[37,166]]
const order=[1,0,2,3,4]
// The 300-energy attacks have different lengths. Leave all 57 recovery
// ticks, the final contact freeze and a short view of the restored stance.
const lead=6
const contactTicks=[
  [114,144],[132],[61,98,151],
  [124,132,140,147,153,159,165,174],
  [70,81,92,103,114,125,136,144,149,154,159,164,182]
]
// A measured tick number belongs to the combat clock. The hit pause after
// the last contact advances the audio clock but freezes that combat clock.
const hitStop=[5,10,5,7,5]
const scoreCues=[
  {vacuum:[48],invert:[144]},
  {charge:[57],punch:[132],after:[149]},
  {whirl:[39,93],heel:[151]},
  // A single crossing, a distinct latch at the end of the sheathing motion,
  // seven delayed cuts and the final fracture. The crossing deals no damage.
  {cut_a:[124,140,153,165],cut_b:[62,132,147,159],lock:[110],slice:[174]},
  {fall:[62,84,106,128,174],thunder:contactTicks[4].slice(0,-1),laser:[182]}
]
const lengths=[130,124,129,137,140]
const output='dist/Impact'+version+'.mp4'
const expectedFrame=tick=>Math.round(tick*16*rate/1000)
function cueFrame(i,t){
  return expectedFrame(t+(t>contactTicks[i].at(-1)?hitStop[i]:0))
}
function verifyTimeline(i,list,label){
  const actual=list.filter(e=>e.name.startsWith('z_'))
  const expected=Object.entries(scoreCues[i])
    .flatMap(([effect,ticks])=>ticks.map(tick=>({name:'z_'+effect+'.wav',tick,frame:cueFrame(i,tick)})))
    .sort((a,b)=>a.tick-b.tick)
  assert.deepEqual(actual.map(e=>e.name),expected.map(e=>e.name),label+' unexpected sound sequence')
  for(const [j,want] of expected.entries()){
    const got=actual[j]
    assert(Math.abs(got.frame-want.frame)<=1,
      label+' '+want.name+' expected frame '+want.frame+', saw '+got.frame)
    assert(got.gain>0&&got.pitch>0,label+' invalid effect gain/pitch')
  }
  return expected
}
// Group by the actual four slot handles rather than filename: loading a new
// WAV can evict a ringing clip even if no second play for the old file occurs.
function tracks(){
  const pieces=[],active=new Map()
  for(const event of report.events){
    const key=event.clip+'-'+event.handle
    if(active.has(key)){active.get(key).last=event.at;active.delete(key)}
    if(event.op!=='effect')continue
    const part={...event,last:report.scenes[event.clip].end}
    pieces.push(part);active.set(key,part)
  }
  return pieces
}
function actorCoverage(){
  return tracks().filter(e=>actor(e.name)).map(e=>{
    const wav=samples.get(e.name)
    const data=wav.indexOf('data',12)
    assert(data>=0,e.name+' WAV data chunk missing')
    const duration=1000*wav.readUInt32LE(data+4)/wav.readUInt32LE(28)*65536/e.pitch
    const played=(e.last-e.at)*1000/rate
    return {name:e.name,at:e.at,gain:e.gain,pitch:e.pitch,
      durationMs:Math.round(duration),playedMs:Math.round(Math.min(played,duration)),
      truncatedMs:Math.round(Math.max(0,duration-played))}
  })
}
// Read six rendered digits with the package's own 6x12 numerical glyphs.
// This captures actual target hits even when a special has no generic hit SFX.
function numberGlyphs(){
  const raw=pkg.assets.get('res/font.bin'),n=raw.readUInt32LE(12)
  const digits=new Map()
  for(let i=0;i<n;i++){
    const index=32+i*8,cp=raw.readUInt32LE(index)
    if(cp<48||cp>57)continue
    assert.equal(raw[index+6],6)
    const off=32+n*8+24*raw.readUInt16LE(index+4)
    let bitmap=''
    for(let y=0;y<12;y++)for(let x=0;x<6;x++)
      bitmap+=Number(!!(raw[off+2*y]&(128>>x)))
    digits.set(bitmap,cp-48)
  }
  assert.equal(digits.size,10)
  return digits
}
const glyphs=numberGlyphs()
function score(rgba){
  let value=0
  for(let i=0;i<6;i++){
    let pixels=''
    for(let y=0;y<12;y++)for(let x=0;x<6;x++){
      const n=4*((17+2*y)*480+339+i*12+x*2)
      pixels+=Number(rgba[n]>190&&rgba[n+1]>165)
    }
    const digit=glyphs.get(pixels)
    assert.notEqual(digit,undefined,'unreadable score at digit '+i)
    value=value*10+digit
  }
  return value
}
const files=new Map(),samples=new Map()
for(const f of fs.readdirSync('res/audio').filter(s=>s.endsWith('.wav')))
  files.set(hash(fs.readFileSync('res/audio/'+f)),f)
for(const [key,v] of pkg.assets)if(/\.(mp3|wav)$/.test(key))files.set(hash(v),path.basename(key))
function identify(data){
  const f=files.get(hash(data))
  assert(f,'Could not identify audio payload by hash')
  if(!samples.has(f))samples.set(f,Buffer.from(data))
  return f
}
let encoder,encoded
function beginVideo(){
  encoder=spawn(ffmpeg,['-v','error','-y','-f','rawvideo','-s','480x480','-pix_fmt','rgba','-framerate',String(rate),
    '-i','pipe:0','-c:v','libx264','-crf','14','-preset','fast','-pix_fmt','yuv420p','-an',dir+'silent.mp4'],
    {stdio:['pipe','ignore','inherit'],windowsHide:true})
  encoded=once(encoder,'close')
}
function session(i,memoryStorage=new MemoryFS(),variant='default'){
  const hero=heroes[i],prefix=variant==='default'?hero:hero+'-'+variant
  const profile=()=>[...memoryStorage.nodes].filter(([k])=>k.endsWith('.sav'))
    .map(([k,file])=>[path.basename(k),hash(file.data)]).sort()
  let saved=profile()
  let f=0,clock=0,music='',start=0,scene=null
  const voices=new Map(),events=[]
  function send(msg){
    if(msg.type!=='audio')return
    if(msg.op==='start'){music=identify(msg.data);start=clock}
    if(msg.op==='effect-load')voices.set(msg.handle,identify(msg.data))
    if(!['effect','effect-stop','effect-unload'].includes(msg.op))return
    const name=voices.get(msg.handle)
    assert(name,'play before voice load')
    const event={frame:f,ms:clock,op:msg.op,name,handle:msg.handle,pitch:msg.desc?.pitch??65536,gain:msg.desc?.gain??65536}
    if(msg.op==='effect')events.push(event)
    if(scene)report.events.push({...event,clip:scene.id,at:report.frames})
    if(msg.op==='effect-unload')voices.delete(msg.handle)
  }
  const host=new Host(pkg,{width:480,height:480,memoryStorage,clock:()=>clock,catalog:[pkg],
    maxTouchPoints:5,deviceProfile:{board:'osptek-p4-st7102'},send})
  // The display is still composited by Aster Desktop. Suppress the redundant
  // per-frame PNG sent to an absent live viewer and read its native RGBA buffer.
  const png=host.screen.toBuffer.bind(host.screen)
  host.screen.toBuffer=()=>null
  host.start()
  function advance(){host.tick();clock=Math.round(++f*1000/rate)}
  function tick(n){for(let k=0;k<n;k++)advance()}
  function touch(action,x,y){host.input({type:'touch',slot:0,action,x,y})}
  function tap(x,y,n=6){touch(1,x,y);touch(3,x,y);tick(n)}
  function pulse(code){for(const pressed of [true,false])host.input({type:'key',code,pressed})}
  function snap(tag,relative){
    const name=prefix+'-'+tag+'.png',data=png('image/png'),digest=hash(data)
    fs.writeFileSync(dir+name,data)
    report.stills.push({name,frame:f-1,relative,videoFrame:scene?report.frames-1:undefined,hash:digest})
    return digest
  }
  function muteVoice(){
    tick(7);tap(435,28)
    const before=snap('on')
    tap(362,173)
    const after=snap('off')
    assert.notEqual(before,after,'voice button did not update')
    tap(238,412)
    saved=profile()
    assert(saved.length>0,'no settings file to restore')
  }
  function launch(){
    tick(7);tap(64,265);tap(48+96*i,164)
    snap('pick')
    tap(72,431,34)
    assert.equal(music,'district1.mp3','training mode not entered')
    assert.deepEqual(profile(),saved,'tryout changed profile')
    snap('full')
  }
  // The three 54-pixel cells are visible on the real device HUD. Measuring
  // their coloured widths avoids relying on any private WASM struct layout.
  function meter(expected){
    const rgba=host.screen.data(),segments=[]
    for(let i=0;i<3;i++){
      let lit=0
      for(let x=0;x<54;x++){
        const n=4*(480*35+11+58*i+x)
        if(Math.max(rgba[n],rgba[n+1],rgba[n+2])>180)lit++
      }
      segments.push(lit)
    }
    assert.deepEqual(segments,[0,1,2].map(i=>expected>100*i?54:0),
      hero+' expected '+expected+' energy on the HUD')
    return segments
  }
  async function frame(){
    advance()
    if(!scene)return
    if(video){
      const raw=Buffer.from(host.screen.data())
      assert.equal(raw.length,480*480*4)
      if(!encoder.stdin.write(raw))await once(encoder.stdin,'drain')
    }
    report.frames++
  }
  async function cast(high){
    const name=high?'zenith':'special',input=high?(i===1||i===2||i===4?'touch':'I'):'L'
    const castFrames=high?lengths[i]-lead:99
    const predicted=high?contactTicks[i].map(expectedFrame):[]
    const inReel=high&&variant==='default'
    if(inReel){
      if(!report.frames){report.music=music;report.offset=clock-start}
      assert.equal(music,report.music)
      scene={id:report.scenes.length,hero,name,input,start:report.frames,contactTicks:contactTicks[i]}
      report.scenes.push(scene)
      for(let k=0;k<lead;k++)await frame()
      scene.activation=report.frames
    }else if(high)tick(lead)
    const begin=f,time=clock,from=events.length,before=meter(300)
    const initial=score(host.screen.data())
    assert.equal(initial,0,'training must begin with a fresh score')
    if(input==='touch')tap(234,83,0)
    else pulse(input==='I'?23:38)
    const seen=new Set(),hits=[]
    let previous=initial
    for(let j=0;j<castFrames;j++){
      await frame()
      const current=score(host.screen.data())
      const changed=current!==previous
      if(changed){
        assert(current>previous,'score moved backwards')
        hits.push({frame:j,score:current})
        previous=current
      }
      if(j===0||j===2)meter(high?0:200)
      const bladeCheck=high&&i===3&&[55,58,62,67,90,104,110,118,124,132,140,147,153,159,165,174].some(t=>j===cueFrame(i,t))
      if(changed||bladeCheck||j===castFrames-1||(survey?j%3===0:[0,9,24,38,51,63,78,93,108].includes(j)))
        seen.add(snap(name+'-'+String(j).padStart(3,'0'),j))
    }
    assert(seen.size>=4,hero+' frozen '+name)
    if(inReel){
      scene.end=report.frames
      scene.contactFrames=hits.map(hit=>scene.activation+hit.frame)
      scene=null
    }
    const list=events.slice(from).map(e=>({...e,frame:e.frame-begin,ms:e.ms-time}))
    const first=(file,pitch)=>list.find(e=>e.name===file&&(pitch===undefined||e.pitch===pitch))
    const label=hero+' '+name
    const spent=meter(high?0:200)
    const result={hero,name,input,duration:castFrames,before,spent,events:list,hits,predicted}
    if(variant==='muted')report.muted.push(result)
    else report.checks.push(result)
    console.log(prefix,name,list.map(m=>m.name.slice(0,-4)+'@'+m.frame).join(' '),'HUD',hits.map(hit=>hit.frame).join(','))
    assert(hits.length,label+' did not score a hit')
    if(high){
      result.expectedCues=verifyTimeline(i,list,label)
      const voices=list.filter(event=>actor(event.name))
      assert(!list.some(e=>e.name.startsWith('voice_')),label+' old voice clip heard')
      if(variant==='muted'){
        assert.deepEqual(voices,[],'actor toggle lost on reboot')
        const normal=report.checks.find(check=>check.name===name&&check.hero===hero)
        assert.deepEqual(hits,normal.hits,'disabling the actors changed contact timing')
        const signature=({frame,name,pitch,gain})=>[frame,name,pitch,gain]
        assert.deepEqual(list.map(signature),normal.events.filter(e=>!actor(e.name)).map(signature),
          'muting actors also changed the effects')
      }else{
        const stems=['hold','release'].map(s=>'effort_'+hero+'_'+s+'.wav')
        assert.deepEqual(voices.map(e=>e.name),stems,label+' missing or wrong performer')
        assert.notEqual(hash(samples.get(stems[0])),hash(samples.get(stems[1])),label+' duplicate recording')
        for(const [index,e] of voices.entries()){
          const frame=cueFrame(i,effortTicks[i][index])
          assert(e.gain>0&&Math.abs(e.frame-frame)<=1,label+' mistimed effort '+e.name+' expected frame '+frame)
        }
      }
      const impact=hits.at(-1).frame
      assert.equal(hits.length,predicted.length,label+' number of distinct contacts')
      for(let j=0;j<hits.length;j++)
        assert(Math.abs(hits[j].frame-predicted[j])<=2,label+' hit at '+hits[j].frame+' expected near '+predicted[j])
      const strike=list.find(e=>e.name.startsWith('z_')&&Math.abs(e.frame-impact)<=1)
      assert(strike,label+' final contact has no synchronous impact cue')
      if(i===3){
        const sheath=list.find(e=>e.name==='z_lock.wav')
        assert(hits[0].frame-sheath.frame>=5,'Shion dealt damage before the blade was fully sheathed')
      }
      assert((castFrames-impact)/rate>=(57+10)*.016,label+' recovery cut short')
    }else{
      const click=first('burst.wav',lowPitch[i])
      assert(click&&click.frame<=1,label+' activation missing or delayed')
      assert(!list.some(e=>e.name.startsWith('z_')||actor(e.name)||e.name.startsWith('voice_')),
        label+' triggered a 300 cue')
      if(i===1){
        const beam=first('horizon.wav')
        assert(beam&&beam.frame>10,label+' missing beam')
      }
    }
    const after=events.length
    // With only 200 left, and again after spending the full 300, I must fail.
    pulse(23);tick(12)
    assert(!events.slice(after).some(e=>e.name.startsWith('z_')||actor(e.name)),label+' allowed 300 move below maximum')
    meter(high?0:200)
    snap(name+'-spent')
  }
  function close(){
    assert.deepEqual(profile(),saved,'practice run wrote to the profile')
    const d=host.diagnostics()
    assert(!d.trap);assert(d.handles.effect<=4)
    assert(d.guestPeakBytes<=pkg.manifest.memory.initial)
    report.diagnostics.push({hero,variant,frames:d.frame,presents:d.presents,peak:d.guestPeakBytes,effects:d.handles.effect,trap:d.trap})
    host.stop()
  }
  return {launch,cast,close,muteVoice}
}

function soundtrack(){
  const sounds=new Map()
  function pcm(name){
    if(!sounds.has(name)){
      const bytes=execFileSync(ffmpeg,['-v','error','-i','pipe:0','-ac','2','-ar',String(hz),'-f','f32le','pipe:1'],
        {input:samples.get(name),windowsHide:true,maxBuffer:64*1024*1024})
      sounds.set(name,new Float32Array(bytes.buffer,bytes.byteOffset,bytes.length/4))
    }
    return sounds.get(name)
  }
  const pieces=tracks()
  // Preserve one uninterrupted take of the actual training BGM across cuts.
  // SFX follow their received onset, pitch, gain, voice retrigger and unload.
  // The native desktop master is 70%; music has a separate half-level bus.
  const master=.70,musicGain=.50
  const stride=hz/rate,frames=report.frames*stride
  const mix=new Float32Array(frames*2),bgm=pcm(report.music)
  const offset=Math.round(report.offset*hz/1000)*2
  for(let i=0;i<mix.length;i++)mix[i]=master*musicGain*bgm[(offset+i)%bgm.length]
  for(const event of pieces){
    const bytes=pcm(event.name),step=event.pitch/65536,gain=event.gain/65536
    const count=Math.min((event.last-event.at)*stride,Math.floor((bytes.length/2-1)/step))
    for(let j=0;j<count;j++){
      const pos=j*step,i=Math.floor(pos),r=pos-i
      const level=master*gain*Math.min(1,(count-j)/150)
      for(let k=0;k<2;k++){
        const off=i*2+k
        mix[(event.at*stride+j)*2+k]+=level*(bytes[off]*(1-r)+bytes[off+2]*r)
      }
    }
  }
  let peak=0
  for(let i=0;i<mix.length;i++){
    mix[i]*=Math.min(1,i/(hz*.08),(mix.length-i)/(hz*.58))
    peak=Math.max(peak,Math.abs(mix[i]))
  }
  assert(peak>.03&&Number.isFinite(peak),'audio not playable')
  const ceiling=Math.min(1,.94/peak)
  report.audio={master,musicGain,peak,ceiling}
  if(ceiling<1)for(let i=0;i<mix.length;i++)mix[i]*=ceiling
  return Buffer.from(mix.buffer)
}
async function main(){
  fs.mkdirSync(dir,{recursive:true})
  if(video)beginVideo()
  for(const high of [true,false])for(const index of order){
    const s=session(index)
    try{s.launch();await s.cast(high)}
    finally{s.close()}
  }
  const scratch=new MemoryFS()
  const configure=session(1,scratch,'settings')
  try{configure.muteVoice()}finally{configure.close()}
  for(const index of order){
    const muted=session(index,scratch,'muted')
    try{muted.launch();await muted.cast(true)}finally{muted.close()}
  }
  assert.equal(report.muted.length,5)
  assert.equal(report.checks.length,10)
  assert.deepEqual(report.scenes.map(s=>s.hero),order.map(i=>heroes[i]))
  assert(report.scenes.every(s=>s.name==='zenith'&&s.end-s.start===lengths[heroes.indexOf(s.hero)]))
  assert.equal(report.frames,lengths.reduce((a,b)=>a+b,0))
  report.actors=actorCoverage()
  assert.equal(report.actors.length,10)
  assert(report.actors.every(e=>e.playedMs>0),'A voice was evicted before playback')
  console.log('Recorded effort clips',report.actors.length,'truncated',report.actors.filter(e=>e.truncatedMs))
  if(video){
    encoder.stdin.end()
    const [rc]=await encoded
    assert.equal(rc,0)
    execFileSync(ffmpeg,['-v','error','-y','-i',dir+'silent.mp4','-f','f32le','-ac','2','-ar',String(hz),
      '-i','pipe:0','-map','0:v:0','-map','1:a:0','-c:v','copy','-c:a','aac','-b:a','192k',
      '-movflags','+faststart',output],{input:soundtrack(),windowsHide:true})
    report.size=fs.statSync(output).size
    console.log(output,report.frames,'frames',report.size,'bytes')
  }
  console.log(report.checks.length,'casts verified, including insufficient charge rejection and',report.muted.length,'actor-only mute checks after restart')
}
main().catch(e=>{if(encoder)encoder.stdin.end();console.error(e);process.exitCode=1})
 .finally(()=>fs.writeFileSync(dir+'report.json',JSON.stringify(report,null,2)))
