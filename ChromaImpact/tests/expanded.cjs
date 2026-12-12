// Exercise the 1.4 release, including locked-character previews. Real touch
// inputs and screen/audio observations only; never modify a user profile.
'use strict'
const assert=require('node:assert/strict')
const fs=require('node:fs')
const {loadPackage}=require('../tools/sim-root.cjs')('package')
const {Host}=require('../tools/sim-root.cjs')('host')
const {MemoryFS}=require('../tools/sim-root.cjs')('memory-fs')
const {assertRecord,save14}=require('./sim.cjs')
const store=new MemoryFS(),folder='dist/riscv/osptek-p4/'
const pkg=loadPackage(folder+'aster.chromaimpact.ast')
assert.match(pkg.manifest.version,/^1\.4\.\d+$/)
let app,ms=0,encode
const songs=[],effects=[]
function boot(p=pkg){
  app=new Host(p,{width:480,height:480,clock:()=>ms,memoryStorage:store,catalog:[p],
    deviceProfile:{board:'osptek-p4-st7102'},send:m=>{
      if(m.type==='audio'&&m.op==='start'){
        const song=[...p.assets].find(([n,b])=>n.endsWith('mp3')&&b.equals(m.data))
        assert(song,'unexpected track')
        songs.push(song[0])
      }
      if(m.type==='audio'&&m.op==='effect')effects.push(m.desc.pitch)
    }})
  encode=app.screen.toBuffer.bind(app.screen)
  app.screen.toBuffer=()=>null
  app.start();tick(7)
}
function snap(id){fs.writeFileSync('build/ex-'+id+'.png',encode('image/png'))}
function tick(n){for(let j=0;j<n;j++){app.tick();ms+=34}}
function tap(x,y,n=6){
  for(const action of [1,3])app.input({type:'touch',action,x,y,slot:0})
  tick(n)
}
function file(){
  return [...store.nodes].filter(([k])=>k.endsWith('.sav')).map(([,n])=>n.data)
    .sort((a,b)=>b.readUInt32LE(4)-a.readUInt32LE(4))[0]
}
function back(){tap(36,25)}
function bars(){
  const ctx=app.screen.getContext('2d')
  return [21,77,141].map(x=>[...ctx.getImageData(x,36,1,1).data].slice(0,3))
}
const old='dist/ChromaImpact-1.0.1.ast'
if(fs.existsSync(old)){
  boot(loadPackage(old));tap(251,351)
  assert.equal(file().readUInt32LE(),0x43520102)
  app.stop()
}
boot();snap('title')
tap(402,264);snap('radio')
assert.equal(songs.at(-1),'res/audio/title.mp3')
for(let i=0;i<12;i++)tap(75,408)
assert.equal(songs.at(-1),'res/audio/neon.mp3')
tick(67);snap('lyrics')
for(let j=0;j<27;j++)tap(393,408)
assert.equal(songs.at(-1),'res/audio/neon.mp3','radio did not wrap')
assert.equal(new Set(songs).size,27)
assert(songs.includes('res/audio/trials.mp3'))
const starts=songs.length
tap(235,414);tap(394,414)
assert.equal(songs.length,starts,'radio mute did not persist across tracks')
back();tap(294,264);snap('collection')
assert.equal(songs.at(-1),'res/audio/hub.mp3','radio mute leaked into game')
// Selecting the same fighter may correctly do no write. Force the migration
// with a real settings round trip, leaving the original value in place.
back();tap(436,32);tap(370,231);tap(370,231);tap(231,417)
const profile=Buffer.from(assertRecord(file()))
if(fs.existsSync(old))assert.equal(profile.readInt32LE(save14.active*4),1,'lost legacy checkpoint')
assert.equal(profile.readUInt32LE(save14.roster*4),0,'legacy boot granted an unearned fighter')
tap(68,267);tap(48,174);tap(245,423)
assert.deepEqual(file(),profile,'selecting the same fighter wrote the checkpoint')
const heroes=['rei','ryo','saku','shion','hina']
const gold=[255,227,25],empty=[66,57,99]
for(const [i,name] of heroes.entries()){
  tap(70,267);tap(48+96*i,175);snap('crew-'+name)
  tap(72,431);snap(name)
  assert.deepEqual(bars(),[gold,gold,gold],name+' training starts with 300 energy')
  const start=effects.length
  tap(416,317)
  assert(effects.slice(start).includes([65536,47800,78600,84700,68700][i]),name+' burst')
  assert.deepEqual(bars(),[[8,235,255],[255,20,132],empty],name+' burst must spend exactly 100')
  tap(451,24);tap(230,349)
  assert.deepEqual(bars(),[gold,gold,gold],name+' training restart')
  tap(234,84,11)
  assert.deepEqual(bars(),[empty,empty,empty],name+' full-bar technique')
  snap('full-'+name)
  tap(450,26);tap(232,416)
  assert.deepEqual(file(),profile,'temporary preview wrote the story slot')
}
tap(66,264);tap(144,190);tap(248,431)
snap('crew-locked')
assert.equal(songs.at(-1),'res/audio/hub.mp3','ineligible recruit should stay in crew')
tap(72,431)
assert.deepEqual(bars(),[gold,gold,gold],'locked info did not return to crew controls')
assert.equal(songs.at(-1),'res/audio/district1.mp3','crew preview unavailable after lock hint')
assert.deepEqual(file(),profile)
assert.equal(app.diagnostics().trap,null)
assert(app.diagnostics().handles.effect<=4)
console.log('27 radio tracks, 5 free previews, 300/100 meter, locked info and legacy checkpoint OK',
  app.diagnostics().guestPeakBytes,app.instance.exports.__heap_base.value)
app.stop()
