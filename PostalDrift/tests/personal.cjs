// Read back all 54 runs from the real simulator VFS. This also exercises
// personal-best replay with different controls, ink and tuning afterwards.
'use strict'
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path')
const {app,cartridge,out,sim}=require('./sim.cjs')
const {observe}=require('./observe.cjs')
const {crc32}=require('node:zlib')
const storage=cartridge(),dir=path.join(sim.root,'memory-session','aster.postaldrift/data')
const report=[],files=fs.readdirSync(out+'/recordings').filter(n=>n.startsWith('long-')&&n.endsWith('.pdr'))
assert.equal(files.length,54)
for(const name of files)storage.writeFileSync(path.join(dir,name),fs.readFileSync(out+'/recordings/'+name))
const a=app({storage}),state=observe(a),v=state.view
const {press,tap,tick,shot}=a
function choose(id){
  if(v.scene===7)press(1)
  if((id>=36)!==!!v.mode)tap(55,430)
  const cols=id<36?6:3,district=Math.floor(id/cols)%6
  for(let i=0;i<6&&v.region!==district;i++)tap(449,143)
  const col=id%cols;tap(12+Math.floor((col+.5)*456/cols),243)
  assert.equal(v.order,id)
}
function run(){
  tap(40,442);tap(64,338)
  let race
  for(let id=0;id<54;id++){
    choose(id)
    const save=a.save()
    tap(350,164)
    assert.equal(v.scene,3)
    if(id===0)shot('personal')
    tap(119,375)
    assert.equal(v.scene,24)
    if(!race)race=state.first()
    assert.equal(race.id,id)
    if(!id){
      tick(120);press(28);let f=race.frames;tick(5);assert.equal(race.frames,f)
      press(28);tick(98);shot('film');tap(158,436);shot('film-clean')
      press(28);assert.equal(v.hidden,0)
    }
    tap(264,431);tap(264,431)
    let fuel=3100
    while(!v.freeze&&fuel-->0)tick()
    assert(fuel>0)
    assert.equal(race.won,1,'Not a win: '+id)
    assert.equal(race.centis,save[78+id],'Time differs: '+id)
    assert.deepEqual(a.save(),save,'Changed progress in a recording')
    report.push({route:id,centis:race.centis,frames:race.frames,hits:race.hurt})
    press(1)
    if(!id){
      tap(340,376);assert(a.save()[5]&16)
      tap(384,431);tick(221);shot('shadow')
      if(v.scene===5){press(1);tap(273,330)}
    }else press(1)
    assert.equal(v.scene,2)
  }
  fs.writeFileSync(out+'/replays.json',JSON.stringify(report))
  console.log('Verified',report.length,'personal best recordings;',a.frame,'host frames')
}
try{run()}finally{a.stop()}
// Damage one optional reel and reopen. The order, time and stars survive.
const name=path.join(dir,'long-01.pdr')
let raw=storage.readFileSync(name);raw[89]^=0xff;storage.writeFileSync(name,raw)
assert(crc32(raw.subarray(0,-4))!==raw.readUInt32LE(raw.length-4))
const b=app({storage}),s=observe(b)
try{
  b.tap(40,444);b.tap(79,330);b.tap(448,140);b.tap(40,234);b.tap(355,160)
  b.tap(112,375)
  assert.equal(s.view.scene,3);assert(s.view.toast>0)
  b.tap(331,431);assert.equal(s.view.scene,5);assert.equal(b.save()[24],3)
  console.log('Damaged replay rejected; new race started')
}finally{b.stop()}
