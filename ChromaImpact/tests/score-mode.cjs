// Migrate archived packages' actual saves in MemoryFS. A supplied snapshot
// directory is only read and never handed to the simulator as writable state.
'use strict'
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path')
const {crc32}=require('node:zlib')
const {loadPackage}=require('../tools/sim-root.cjs')('package')
const {Host}=require('../tools/sim-root.cjs')('host')
const {MemoryFS}=require('../tools/sim-root.cjs')('memory-fs')
const {save14,assertRecord}=require('./sim.cjs')
const current=loadPackage('dist/riscv/osptek-p4/aster.chromaimpact.ast')
assert.match(current.manifest.version,/^1\.4\.\d+$/)
const old13={magic:0x43520106,words:87,choice:79,trials:84,encore:85}
let ms=0,app,store,song
function open(pkg,files){
  if(files)store=new MemoryFS()
  app=new Host(pkg,{width:480,height:480,memoryStorage:store,clock:()=>ms,catalog:[pkg],
    deviceProfile:{board:'osptek-p4-st7102'},send:m=>{
      if(m.type==='audio'&&m.op==='start')song=[...pkg.assets].find(([id,data])=>id.endsWith('mp3')&&data.equals(m.data))[0]
    }})
  if(files)for(const [name,data] of files)store.writeFileSync(path.join(app.root,'data',name),data)
  app.screen.toBuffer=()=>null
  app.start();tick()
}
function tap(x,y){
  for(const action of [1,3])app.input({type:'touch',action,slot:0,x,y})
  tick()
}
function tick(){for(let i=0;i<6;i++){app.tick();ms+=34}}
function files(){
  return [...store.nodes].filter(([name])=>name.endsWith('.sav')).map(([name,node])=>[path.basename(name),Buffer.from(node.data)])
}
function latest(){
  const slots=files().map(([,b])=>b).filter(b=>b.length>=12&&b.readUInt32LE(b.length-4)===crc32(b.subarray(0,-4)))
    .sort((a,b)=>b.readUInt32LE(4)-a.readUInt32LE(4))
  assert(slots.length,'no valid source slot')
  return slots[0]
}
function expected(old){
  const magic=old.readUInt32LE()
  assert.equal(old.length,({0x43520102:192,0x43520103:228,0x43520104:232,0x43520105:340,
    [old13.magic]:old13.words*4,[save14.magic]:save14.words*4})[magic])
  const fresh=Buffer.alloc(save14.words*4)
  const put=(i,x)=>fresh.writeUInt32LE(x,i*4)
  const get=i=>fresh.readUInt32LE(i*4)
  if(magic===save14.magic){
    old.copy(fresh,0,0,old.length-4)
  }else if(magic>=0x43520105){
    // Both versions end Run at word 77; only the metadata tail moves.
    old.copy(fresh,0,0,save14.roster*4)
    old.copy(fresh,save14.pace*4,save14.roster*4,old.length-4)
    if(magic===0x43520105&&get(save14.pace)===1)put(save14.pace,0)
    if(magic===old13.magic){
      let earned=0
      for(let i=0;i<4;i++){
        const mask=7<<(3*i)
        if((get(save14.trials)&mask)===mask)earned|=1<<i
      }
      put(save14.roster,earned)
      const pick=get(save14.choice)
      if(get(save14.active))put(save14.choice,get(save14.run+14))
      else if(pick&&!(earned&(1<<(pick-1))))put(save14.choice,0)
    }
  }else{
    // Up through 1.1.2 the extended Run fields and pace were absent.
    const prefix=Math.min(54*4,old.length-4)
    old.copy(fresh,0,0,prefix)
    old.copy(fresh,save14.album*4,prefix,old.length-4)
    const room=get(save14.run+1)
    if(room===3)for(const [field,value] of [[16,70],[17,0],[18,0]])put(save14.run+field,value)
    put(save14.run+35,room===2?5:room===1?2:0)
    put(save14.run+36,2)
  }
  if(magic<old13.magic&&!get(save14.active))put(save14.choice,0)
  put(save14.vocals,1-get(save14.vocals))
  put(0,save14.magic);put(1,get(1)+1)
  put(save14.words-1,crc32(fresh.subarray(0,-4)))
  return fresh
}
function fighterTag(){
  return Buffer.from(app.screen.getContext('2d').getImageData(11,4,56,12).data)
}
function resumeActor(hero,phase){
  // Obtain a visual reference from a normal preview of this actual character.
  open(current)
  const snapshot=latest()
  tap(66,260);tap(48+96*hero,164);tap(72,430)
  const expectedTag=fighterTag()
  tap(451,23);tap(225,416)
  assert.deepEqual(latest(),snapshot,'preview wrote an active checkpoint')
  tap(245,345)
  if(phase===100)tap(440,29)
  assert.deepEqual(fighterTag(),expectedTag,'legacy story resumed with a different fighter')
  assert.equal(latest().readUInt32LE((save14.run+14)*4),hero)
  assert.equal(app.diagnostics().trap,null)
  app.stop()
}
function check(snapshot,label,play=false){
  open(current,snapshot)
  const old=latest(),next=expected(old)
  assert.deepEqual(files().sort(),snapshot.slice().sort(),'boot must not rewrite legacy slots')
  tap(432,32);tap(368,297)
  assert.deepEqual(assertRecord(latest()),next,label+' migration changed unrelated fields')
  app.stop()
  const toggled=next.readUInt32LE(4*save14.vocals)
  for(const value of [toggled,1-toggled]){
    open(current)
    assert.equal(latest().readUInt32LE(save14.vocals*4),value)
    if(latest().readUInt32LE(29*4)){tap(433,31);tap(368,111);tap(220,414)}
    tap(400,268)
    assert.equal(song,value?'res/audio/neon.mp3':'res/audio/title.mp3')
    tap(37,24);tap(433,31);tap(368,298);tap(222,412)
    assert.equal(app.diagnostics().trap,null)
    app.stop()
  }
  if(play)resumeActor(next.readUInt32LE((save14.run+14)*4),next.readUInt32LE((save14.run+40)*4))
  console.log(label,'CRC, progress, recruit state and music toggle OK')
  return next
}
function archived(version){
  open(loadPackage('dist/ChromaImpact-'+version+'.ast'),[])
  // Select someone other than Rei, once while inactive and once on a live run.
  tap(89,264);tap(322,144);tap(251,420)
  const inactive=files()
  if(version==='1.2.2'){tap(433,32);tap(368,352);tap(220,417)}
  tap(223,337)
  const active=files()
  assert.equal(latest().readUInt32LE(save14.active*4),1)
  assert.notEqual(latest().readUInt32LE((save14.run+14)*4),0)
  app.stop()
  check(inactive,version+' inactive')
  check(active,version+' active',version==='1.2.2')
}
function archived13(){
  // Generate a 106 layout using the original binary. The variations below
  // adjust only archived metadata and its CRC, in this disposable MemoryFS.
  open(loadPackage('dist/ChromaImpact-1.3.3.ast'),[])
  tap(432,32);tap(368,231);tap(220,416)
  const quiet=Buffer.from(latest())
  assert.equal(quiet.readUInt32LE(0),old13.magic)
  tap(240,343)
  const live=Buffer.from(latest())
  assert.equal(live.readUInt32LE(save14.active*4),1)
  app.stop()
  function variant(base,badges,choice,runHero){
    const data=Buffer.from(base)
    data.writeUInt32LE(badges.reduce((bits,n,d)=>bits|(n<<(3*d)),0),old13.trials*4)
    data.writeUInt32LE(choice,old13.choice*4)
    if(runHero!==undefined)data.writeUInt32LE(runHero,(save14.run+14)*4)
    data.writeUInt32LE(crc32(data.subarray(0,-4)),data.length-4)
    return [['night-a.sav',data]]
  }
  const mixed=[7,3,7,1,7,7]
  const keep=check(variant(quiet,mixed,3),'1.3.3 earned choice')
  assert.equal(keep.readUInt32LE(save14.roster*4),5,'partial or late badges leaked into the roster')
  assert.equal(keep.readUInt32LE(save14.choice*4),3)
  const fallback=check(variant(quiet,mixed,2),'1.3.3 incomplete badges')
  assert.equal(fallback.readUInt32LE(save14.choice*4),0)
  const active=check(variant(live,[3,7,1,7,1,3],2,4),'1.3.3 live run',true)
  assert.equal(active.readUInt32LE(save14.roster*4),10)
  assert.equal(active.readUInt32LE(save14.choice*4),4,'active run owns fighter choice')
  check(variant(live,[1,0,0,0,0,0],0,2),'1.3.3 inherited 1.2 run',true)
}
const arg=process.argv[2]
if(!arg){
  for(const version of ['1.1.1','1.1.2','1.2.2'])archived(version)
  archived13()
}
else if(arg==='--133')archived13()
else if(arg==='--112'||arg==='--122')archived(arg==='--112'?'1.1.2':'1.2.2')
else {
  const snapshot=[]
  for(const name of ['night-a.sav','night-b.sav']){
    const src=path.resolve(arg,name)
    if(fs.existsSync(src))snapshot.push([name,fs.readFileSync(src)])
  }
  check(snapshot,'external snapshot')
}
