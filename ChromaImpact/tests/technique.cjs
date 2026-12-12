// Five fighters, four moves each. No debug exports or mutation of guest memory.
// Run from the project with: node tests/technique.cjs [--video]
'use strict'
const assert = require('node:assert/strict')
const { createHash } = require('node:crypto')
const { once } = require('node:events')
const { execFileSync, spawn } = require('node:child_process')
const fs = require('node:fs')
const path = require('node:path')
const { Host } = require('../tools/sim-root.cjs')('host')
const { MemoryFS } = require('../tools/sim-root.cjs')('memory-fs')
const { loadPackage } = require('../tools/sim-root.cjs')('package')

process.chdir(path.resolve(__dirname, '..'))
const file = 'dist/ChromaImpact-1.2.2.ast'
const pkg = loadPackage(file)
assert.match(pkg.manifest.version, /^1\.2\.\d+$/, 'build the 1.2.x package before this regression')
const video = process.argv.includes('--video')
const out = 'build/technique/'
fs.mkdirSync(out, {recursive: true})
const rate = 30
const digest = b => createHash('sha256').update(b).digest('hex')
const report = { app:pkg.manifest.id, version:pkg.manifest.version, wasm:digest(pkg.wasm),
  rate, snapshots:[], tests:[], shots:0, frames:0, timeline:[], diagnostics:[] }
const ffmpeg = process.env.FFMPEG || (process.platform==='win32' ? '../../aster-sim/.tools/desktop/ffmpeg.exe' : 'ffmpeg')
const fighters = [
  // Name, technique sound pitch, ultimate pitch, highlight frames counted
  // from the activation of neutral, moving, airborne and ultimate attacks.
  ['rei',   86500,65536,[ 3,3,6,20],46],
  ['ryo',   48000,47800,[ 7,4,6,25],59],
  ['saku',  98200,78600,[ 4,5,4,24],54],
  ['shion', 75400,84700,[10,4,4,29],51],
  ['hina', 108000,68700,[ 7,6,7,26],61]
]
const kinds = ['neutral','moving','airborne','ultimate']
const bank = new Map()
// RAM sound bank entries arrive as their original WAV payloads.
for (const wav of fs.readdirSync('res/audio').filter(s=>s.endsWith('.wav'))) {
  bank.set(digest(fs.readFileSync('res/audio/'+wav)),wav)
}
for (const [name,b] of pkg.assets) if (/\.(wav|mp3)$/i.test(name)) bank.set(digest(b),path.basename(name))
const clips = new Map()
function identify(b) {
  const name = bank.get(digest(b))
  assert(name,'unknown simulator audio sample')
  if (!clips.has(name)) clips.set(name,Buffer.from(b))
  return name
}

let encoder, completion
function beginVideo() {
  encoder = spawn(ffmpeg,['-v','error','-y','-f','rawvideo','-s','480x480','-pix_fmt','rgba',
    '-framerate',String(rate),'-i','pipe:0','-an','-c:v','libx264','-preset','fast','-crf','15',
    '-pix_fmt','yuv420p',out+'picture.mp4'], {stdio:['pipe','ignore','inherit'],windowsHide:true})
  completion = once(encoder,'close')
}

function session(hero) {
  const files = new MemoryFS()
  const voices = new Map(), cues = []
  let clock = 0, frames = 0, track, trackStart, filming = false
  function send(m) {
    if (m.type !== 'audio') return
    if (m.op === 'start') { track=identify(m.data); trackStart=clock }
    if (m.op === 'effect-load') voices.set(m.handle,identify(m.data))
    if (m.op === 'effect' || m.op === 'effect-unload') {
      const name = voices.get(m.handle)
      assert(name,'unregistered effect voice')
      const action = { frame:frames, handle:m.handle, op:m.op, name, pitch:m.desc?.pitch??65536,
        gain:m.desc?.gain??65536 }
      if (filming) report.timeline.push({...action, hero, frame:report.frames})
      if (m.op==='effect') cues.push(action)
      else voices.delete(m.handle)
    }
  }
  const host = new Host(pkg,{width:480,height:480,memoryStorage:files,clock:()=>clock,catalog:[pkg],
    maxTouchPoints:5,deviceProfile:{board:'osptek-p4-st7102'},send})
  // Capture directly from the simulator's displayed 480x480 screen. Encoding
  // every intermediate frame as a PNG would only slow down this local test.
  const png = host.screen.toBuffer.bind(host.screen)
  host.screen.toBuffer = () => null
  host.start()
  const advance = () => { host.tick(); clock=Math.round(++frames*1000/rate) }
  const tick = n => { for(let i=0;i<n;i++)advance() }
  const key = (code,pressed)=>host.input({type:'key',code,pressed})
  const pulse = code => { key(code,true);key(code,false) }
  const touch = (slot,action,x,y)=>host.input({type:'touch',slot,action,x,y})
  const tap = (x,y,n=6)=>{touch(0,1,x,y);touch(0,3,x,y);tick(n)}
  const snap = tag => {
    const name = hero+'-'+tag+'.png'
    const bytes=png('image/png')
    fs.writeFileSync(out+name,bytes)
    const hash=digest(bytes)
    report.snapshots.push({name,hash,frame:frames})
    report.shots++
    return hash
  }
  async function next() {
    advance()
    if (filming) {
      if (video && !encoder.stdin.write(Buffer.from(host.screen.data()))) await once(encoder.stdin,'drain')
      report.frames++
    }
  }
  function choose(i) {
    tick(7)
    tap(90,263)
    tap(48+i*96,163)
    snap('selection')
    tap(242,424)
    const saved = [...files.nodes].find(([n])=>n.endsWith('.sav'))?.[1]?.data
    assert(saved,'selection was not saved')
    assert.equal(saved.readInt32LE(saved.length-24),i,'wrong fighter')
    tap(167,430,30)
    assert.equal(track,'district1.mp3','training BGM')
  }
  function restart() {
    tap(447,24)
    tap(240,343,30)
  }
  function begin() {
    filming=true
    if (!report.frames) {
      report.music=track
      report.musicStartMs=clock-trackStart
    }
    assert.equal(track,report.music)
  }
  function finish() {
    filming=false
    const d=host.diagnostics()
    assert(!d.trap)
    assert(d.handles.effect<=4)
    assert(d.guestPeakBytes<=pkg.manifest.memory.initial)
    report.diagnostics.push({hero,frames:d.frame,presents:d.presents,peak:d.guestPeakBytes,trap:d.trap})
    host.stop()
  }
  return {choose,restart,advance,tick,key,pulse,touch,snap,next,cues,begin,finish,get frame(){return frames}}
}

async function runHero(i) {
  const [hero,rushPitch,ultPitch,highlights,end] = fighters[i]
  const s=session(hero)
  s.choose(i)
  const distinct=new Set()
  for (let k=0;k<4;k++) {
    const name=kinds[k]
    if (k) s.restart()
    if (k===3) {
      // One uninterrupted in-game sequence per fighter. Start with a grounded
      // technique, cancel into the actual full-meter attack, then let it land.
      s.begin()
      for (let j=0;j<5;j++)await s.next()
      s.pulse(22)
      for (let j=0;j<21;j++)await s.next()
    }
    if (k===2) {
      s.pulse(57)
      s.tick(4)
    }
    const first=s.cues.length, start=s.frame
    const dir=i===4?54:154
    if (k===1) s.touch(3,1,dir,421)
    if (k===3) s.pulse(38)
    else if (k===2) s.pulse(22)
    else s.touch(4,1,54,318)
    for (let j=0;j<(k===3?end:35);j++) {
      await s.next()
      if (!j) {
        if (k===1) s.touch(3,3,dir,421)
        if (k<2) s.touch(4,3,54,318)
      }
      if (k===3 && j===5) s.snap('cut-in')
      if (j===highlights[k]) distinct.add(s.snap(name))
      if (k===3 && j===end-16) s.snap('finish')
    }
    const events=s.cues.slice(first)
    const signal=k===3?'burst.wav':'rush.wav'
    const expected=k===3?ultPitch:rushPitch
    const cast=events.find(e=>e.name===signal && e.pitch===expected)
    assert(cast,hero+' '+name+' did not trigger '+signal+' at '+expected+' ('+JSON.stringify(events)+')')
    assert(cast.frame-start<=1,'activation delayed')
    const contacts=events.filter(e=>['crush.wav','strike.wav','shatter.wav'].includes(e.name))
    assert(contacts.length>0,hero+' '+name+' never landed on the training dummy')
    report.tests.push({hero,name,onset:cast.frame-start,pitch:cast.pitch,
      sounds:events.map(e=>[e.frame-start,e.name,e.pitch])})
  }
  assert.equal(distinct.size,4,'all four screenshots must differ for '+hero)
  s.finish()
  console.log(hero,'4/4 moves',report.frames,'montage frames')
}

// Reconstruct playback from the Host's actual effect-load/play/unload messages.
// The same training song continues across cuts, with each character's own
// voice IDs, pitch, stop times and gain. No substitute sounds are mixed in.
async function finishVideo(){
  encoder.stdin.end()
  const [code]=await completion
  assert.equal(code,0,'frame encoding failed')
  const hz=48000, cache=new Map()
  function pcm(name) {
    if (!cache.has(name)){
      const buf=execFileSync(ffmpeg,['-v','error','-i','pipe:0','-f','f32le','-ac','2',
        '-ar',String(hz),'pipe:1'],{input:clips.get(name),maxBuffer:64*1024*1024,windowsHide:true})
      cache.set(name,new Float32Array(buf.buffer,buf.byteOffset,buf.length/4))
    }
    return cache.get(name)
  }
  const voices=new Map(), songs=[]
  for(const item of report.timeline){
    const key=item.hero+'/'+item.handle
    if(voices.has(key)){voices.get(key).end=item.frame;voices.delete(key)}
    if(item.op!=='effect')continue
    const part={...item,end:report.frames}
    voices.set(key,part)
    songs.push(part)
  }
  const len=report.frames*hz/rate
  const mix=new Float32Array(len*2), backing=pcm(report.music)
  const begin=Math.round(report.musicStartMs*hz/1000)
  for(let i=0;i<mix.length;i++)mix[i]=backing[(begin*2+i)%backing.length]*.72
  for(const cue of songs){
    const input=pcm(cue.name), step=cue.pitch/65536
    const start=cue.frame*hz/rate, gain=.72*cue.gain/65536
    const n=Math.min(Math.floor((input.length/2-1)/step), (cue.end-cue.frame)*hz/rate)
    for(let i=0;i<n;i++){
      const at=i*step, floor=Math.floor(at), frac=at-floor, v=gain*Math.min(1,(n-i)/90)
      for(let c=0;c<2;c++){
        const p=2*floor+c
        mix[2*(start+i)+c]+=v*((1-frac)*input[p]+frac*input[p+2])
      }
    }
  }
  let peak=0
  for(let i=0;i<mix.length;i++){
    mix[i]*=Math.min(1,i/(hz*.06),(mix.length-i)/(hz*.6))
    peak=Math.max(peak,Math.abs(mix[i]))
  }
  assert(peak>.01,'empty mix')
  for(let i=0;i<mix.length;i++)mix[i]*=.94/peak
  execFileSync(ffmpeg,['-v','error','-y','-i',out+'picture.mp4','-f','f32le','-ac','2','-ar',
    String(hz),'-i','pipe:0','-map','0:v:0','-map','1:a:0','-c:v','copy','-c:a','aac','-b:a','192k',
    '-movflags','+faststart','dist/Heroes.mp4'],{input:Buffer.from(mix.buffer),windowsHide:true})
  console.log('dist/Heroes.mp4',report.frames/rate,'seconds',songs.length,'effect cues')
}

async function main() {
  if(video)beginVideo()
  for(let i=0;i<fighters.length;i++)await runHero(i)
  assert.equal(new Set(report.tests.filter(s=>s.name==='ultimate').map(e=>e.pitch)).size,5)
  assert.equal(report.tests.length,20)
  if(video)await finishVideo()
  fs.writeFileSync(out+'report.json',JSON.stringify(report,null,2))
  console.log('OK',report.tests.length,'moves,',report.shots,'stills')
}
main().catch(e=>{
  if(encoder)encoder.stdin.end()
  console.error(e)
  process.exitCode=1
})
