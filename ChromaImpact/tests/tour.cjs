// Replay unmodified package in the same aster-sim Host used by the CLI.
// With --video retain the first district's emitted PNGs and audio events.
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path')
const {Host}=require('../tools/sim-root.cjs')('host')
const {MemoryFS}=require('../tools/sim-root.cjs')('memory-fs')
const {loadPackage}=require('../tools/sim-root.cjs')('package')
const {Replay}=require('../tools/sim-root.cjs')('replay')
const {createHash}=require('node:crypto')
process.chdir(path.resolve(__dirname,'..'))
const pkg=loadPackage('dist/riscv/osptek-p4/aster.chromaimpact.ast')
assert.match(pkg.manifest.version,/^1\.4\.\d+$/)
const replay=new Replay(JSON.parse(fs.readFileSync('build/story.json')))
const marks=JSON.parse(fs.readFileSync('build/marks.json'))
const filmMarks=Object.keys(marks).filter(k=>k.startsWith('film-'))
const challengeMarks=Object.keys(marks).filter(k=>k.startsWith('challenge-'))
assert.deepEqual(challengeMarks.sort(),['challenge-0','challenge-1','challenge-2','challenge-3'],
  'Regenerate the route for 1.4 with tests/route.cjs')
for(let i=0;i<4;i++){
  const n=marks['challenge-'+i]
  assert(n>marks['story-'+i+'-4-0']&&n<marks['result-'+i],'recruit duel offered out of order '+i)
}
assert.equal(filmMarks.length,39,'Regenerate with node tests/route.cjs before playing the tour')
for(let district=0;district<6;district++)for(const phase of district===5?[0,3,5]:[0,3]){
  const samples=[400,1800,3100].map(ms=>marks['film-'+district+'-'+phase+'-'+ms])
  assert(samples.every(Number.isInteger)&&samples[0]<samples[1]&&samples[1]<samples[2])
}
const tagged=new Map()
for(const [name,i] of Object.entries(marks)){
  if(!tagged.has(i))tagged.set(i,[])
  tagged.get(i).push(name)
}
const rawFrames=process.argv.includes('--desktop')
if(rawFrames)process.env.ASTER_DESKTOP_RGB565='1'
let latest565
function capture565(){
  const pixels=require('node:zlib').inflateSync(latest565)
  assert.equal(pixels.length,480*480*2)
  const {PNG}=require('../../../aster-sim-4e3835f/node_modules/pngjs')
  const dst=Buffer.alloc(480*480*4)
  for(let i=0;i<480*480;i++){
    const word=pixels.readUInt16LE(i*2)
    dst[4*i]=Math.round((word>>11)*255/31);dst[4*i+1]=Math.round((word>>5&63)*255/63)
    dst[4*i+2]=Math.round((word&31)*255/31);dst[4*i+3]=255
  }
  return PNG.sync.write({width:480,height:480,data:dst},{deflateLevel:1})
}
const memoryStorage=new MemoryFS()
const saveVideo=process.argv.includes('--video')
const reel=process.argv.includes('--reel')
const cuts=[], framesKept=new Set()
let saved=0
if(reel){
  fs.mkdirSync('build/reel',{recursive:true})
  function cut(start,frames,zone){
    assert(Number.isInteger(start))
    cuts.push({start,frames,zone})
    for(let k=0;k<frames;k++)framesKept.add(start+k)
  }
  for(let d=0;d<6;d++){
    cut(marks['quest-'+d+'-1']+6,48,d)
    cut(marks['stage-'+d+'-3']+99,68,d)
    cut(marks['stage-'+d+'-5']+27,176,d)
  }
}
if(saveVideo)fs.mkdirSync('build/video',{recursive:true})
const hashes=new Map([...pkg.assets].filter(([name])=>/mp3|wav/.test(name)).map(([k,b])=>[hash(b),k]))
// Battle voices are subranges of sound.bin. aster-sim gives us each complete
// RIFF payload when it is loaded from RAM, so recover its source name by hash.
for(const file of fs.readdirSync('res/audio').filter(k=>k.endsWith('.wav'))){
  const name='res/audio/'+file
  hashes.set(hash(fs.readFileSync(name)),name)
}
function hash(bytes){return createHash('sha256').update(bytes).digest('hex')}
let image,frames=0,won=0,album=0,paths=0,allies=0,finished=0,trials=0,encore=0
const sounds=[]
const offers=[]
function send(m){
  if(m.type==='frame'&&m.data){if(m.codec==='rgb565-z')latest565=m.data;else image=m.data}
  if(m.type==='audio'){
    const {data,...event}=m
    if(data){
      event.name=hashes.get(hash(data))
      assert(event.name,'Unidentified audio payload for '+m.op)
    }
    sounds.push({...event,at:replay.ms})
  }
}
const host=new Host(pkg,{memoryStorage,width:480,height:480,clock:()=>replay.ms,catalog:[pkg],
  deviceProfile:{board:'osptek-p4-st7102'},send})
// The simulator still presents every RGB565 surface to its canvas. Avoid
// encoding thousands of PNG copies that neither the recording nor the
// screenshots use. --all-png leaves the host's normal encoder unchanged.
let capture=true
if(!process.argv.includes('--all-png')){
  const encode=host.screen.toBuffer.bind(host.screen)
  host.screen.toBuffer=(...args)=>capture?encode(...args):null
}
host.start()
while(replay.frame<replay.config.frames){
  const n=replay.frame
  const tags=tagged.get(n)
  const keep=framesKept.has(n)
  capture=keep||!!tags||(saveVideo&&n<=marks['result-0'])
  const presented=host.presentCount
  replay.step(host)
  // The mark may be at the end of a static menu's idle period.
  if(rawFrames&&capture)image=capture565()
  else if((tags||keep)&&host.presentCount===presented)image=host.screen.toBuffer('image/png')
  if(keep)fs.writeFileSync('build/reel/'+(saved++)+'.png',image)
  if(saveVideo&&n<=marks['result-0']){
    fs.writeFileSync('build/video/'+n+'.png',image)
    frames++
  }
  if(n===marks['result-0']&&saveVideo)fs.writeFileSync('build/video/track.json',JSON.stringify({sounds,frames,step:replay.config.step_ms}))
  if(!tags)continue
  for(const tag of tags)fs.writeFileSync('build/'+tag+'.png',image)
  const challenge=tags.find(tag=>tag.startsWith('challenge-'))
  if(challenge){
    const stage=Number(challenge.split('-')[1])
    const file=[...memoryStorage.nodes].filter(([k])=>k.endsWith('.sav')).map(([,node])=>node.data)
      .sort((a,b)=>b.readUInt32LE(4)-a.readUInt32LE(4))[0]
    assert.equal(file.readUInt32LE(),0x43520107)
    assert.equal(file.readUInt32LE(77*4),0,'offer must not grant its roster bit')
    assert.equal(file.readInt32LE(33*4),stage)
    offers.push({stage,frame:n,signature:hash(image)})
  }
  if(tags.some(tag=>tag.startsWith('result-'))){
    const slots=[...memoryStorage.nodes].filter(([k])=>k.endsWith('.sav')).map(([,node])=>node.data)
      .sort((a,b)=>b.readUInt32LE(4)-a.readUInt32LE(4))
    const clear=slots[0].readInt32LE(8)
    assert.equal(clear,++won)
    const file=slots[0],tail=file.length
    assert.equal(file.readUInt32LE(0),0x43520107)
    assert.equal(file.length,88*4)
    assert.equal(file.readUInt32LE(77*4),0,'a deferred offer changed the roster')
    assert.equal(file.readUInt32LE(32*4),0,'checkpoint must be closed before results')
    if(clear<=4){
      assert.equal(offers.length,clear)
      assert.notEqual(hash(image),offers.at(-1).signature,'still on the challenge screen')
    }
    album=file.readUInt32LE(tail-36)
    assert.equal(file.readUInt32LE(tail-32),0,'fresh route must use Rei')
    allies=file.readUInt32LE(tail-24)
    paths=file.readUInt32LE(tail-20)
    finished=file.readUInt32LE(tail-16)
    trials=file.readUInt32LE(tail-12)
    encore=file.readUInt32LE(tail-8)
    const done=(1<<clear)-1
    assert.deepEqual([album,allies,finished,encore,trials],[done,done,done,done,0],'incomplete chapter')
    assert.equal(paths,0x999&((1<<(2*clear))-1),'wrong route history')
    console.log('cleared',clear,'album',album,'allies',allies,'paths',paths,'frame',n)
  }
}
if(reel){
  assert.equal(saved,cuts.reduce((n,k)=>n+k.frames,0))
  fs.writeFileSync('build/reel/track.json',JSON.stringify({sounds,frames:saved,step:replay.config.step_ms,cuts}))
}
const d=host.diagnostics()
const report={...d,desktopRGB565:rawFrames,stepMs:replay.config.step_ms,elapsedMs:replay.ms,version:pkg.manifest.version,wasm:hash(pkg.wasm),won,album,allies,paths,finished,heapBase:host.instance.exports.__heap_base.value,
  trials,encore,offers,cinematicFrames:filmMarks.length,
  music:[...new Set(sounds.filter(m=>m.op==='start').map(m=>m.name))],
  strikes:sounds.filter(m=>m.op==='effect').length}
fs.writeFileSync('build/story-report.json',JSON.stringify(report,null,2))
host.stop()
assert.equal(won,6);assert.equal(album,63);assert(!d.trap)
assert.deepEqual(offers.map(o=>o.stage),[0,1,2,3])
assert.equal(new Set(offers.map(o=>o.signature)).size,4)
for(let i=1;i<=6;i++)for(const kind of ['district','boss'])assert(report.music.includes('res/audio/'+kind+i+'.mp3'))
assert(!report.music.some(n=>/(neon|train|tower|dawn)\.mp3$/.test(n)),'unexpected vocal')
assert(d.guestPeakBytes<=pkg.manifest.memory.initial)
console.log('verified',d.frame,d.presents,report.strikes,report.music.length,report.heapBase,d.guestPeakBytes)
