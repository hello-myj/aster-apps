// On-device features are exercised through the released WASM in aster-sim.
// The only data written here is in per-test memory filesystems and QA output.
'use strict'
const fs=require('node:fs'),assert=require('node:assert/strict')
const {app,cartridge,out,pkg}=require('./sim.cjs')
const {observe}=require('./observe.cjs')
const {crc32}=require('node:zlib')
const {control,plan}=require('./pilot.cjs')
const result={}
function active(a,id){
  const e=a.audio.filter(x=>x.op==='start'||x.op==='stop').at(-1)
  return e?.op==='start'&&Buffer.from(e.data).equals(pkg.assets.get('res/snd/'+String(id).padStart(2,'0')+'.mp3'))
}
function sync(a,ms,total=209600){
  a.host.input({type:'audio-feedback',session:a.host.audio.session,event:'started',durationMs:total,positionMs:ms})
  a.tick(15)
}
function migration(){
  // Model a 1.0.0 cartridge with completed roads and a valid old time. None
  // of the old best times are valid opponents on the extended courses.
  const raw=Buffer.from(fs.readFileSync(out+'/trials.sav').subarray(0,640))
  raw.writeUInt32LE(0x50440101);raw.writeUInt32LE(2557,312);raw.writeUInt32LE(1234,16)
  raw.writeUInt32LE(crc32(raw.subarray(0,-4)),636)
  const storage=cartridge(raw),a=app({storage}),o=observe(a)
  try{
    assert.equal(o.view.order,35)
    assert(a.slots()[0].val.data.equals(raw),'eager write on load')
    a.tap(48,443);a.tap(76,340);a.tap(447,148);a.tap(43,241);a.tap(362,164)
    a.shot('old-times');assert.equal(o.view.scene,3);a.tap(328,373)
    const words=a.save()
    assert.equal(words[2],36)
    assert.equal(words[4],1234)
    assert.equal(words[78],0)
    assert.equal(words[159],2557)
    assert(a.slots()[1].val.data.equals(raw))
    for(let i=0;i<54;i++){
      assert.equal(words[24+i],3)
      assert.equal(words[159+i],raw.readUInt32LE(312+i*4))
    }
    result.migrated=54
  }finally{a.stop()}
}
function theme(){
  const a=app(),o=observe(a),v=o.view
  try{
    assert(active(a,24),'no vocal at title')
    a.tap(380,374);assert.equal(v.scene,11);assert.equal(v.radio,24)
    sync(a,17200);a.shot('verse')
    sync(a,50100);a.shot('chorus')
    sync(a,209300);assert.equal(v.radio,0)
    a.tap(420,30);a.tap(234,27);assert.equal(v.radio,24)
    a.press(1);assert.equal(v.scene,0)
    a.press(28);assert.equal(v.scene,4);a.tap(429,27)
    assert.equal(v.scene,5);assert(active(a,24))
    a.tick(102)
    sync(a,209420)
    assert(active(a,2),'song must hand off to road music even with an active engine')
    sync(a,62700,62951);assert(active(a,2))
    a.press(1);a.tap(335,273);a.tap(391,342);assert(a.save()[5]&64)
    a.press(1);a.tap(300,326);a.press(1);a.press(1)
    assert.equal(v.scene,0)
    assert(active(a,0),'instrumental preference')
    result.theme=true
  }finally{a.stop()}
  const b=app()
  try{
    b.tap(43,436);b.tap(380,392);b.tap(313,151);b.press(1)
    b.tap(403,339);b.tap(300,441);assert(active(b,24))
    b.press(1);sync(b,209400);assert(active(b,24))
    b.tap(338,264);b.tap(359,343);assert(active(b,18))
    b.press(1);b.press(1);assert(active(b,18))
  }finally{b.stop()}
}
function driveWithCamera(inside){
  const a=app({storage:cartridge(),hz:60}),o=observe(a)
  try{
    a.tap(46,437);a.tap(89,339);a.tap(450,140);a.tap(200,251)
    assert.equal(o.view.order,2)
    a.press(28);assert.equal(o.view.scene,5);assert.equal(a.host.fps,60)
    const r=o.race(2),ctl=control(a)
    if(inside){a.key(46,true);a.key(46,false)}else a.tick(0)
    const landmarks=[91,164,225,319,644,1149,1204],sign=inside?'driver':'chase'
    let sector=0,splits=[],positions=[],warnings=0,peak=0,blink=0,passed=0
    while(o.view.scene===5){
      // Read inputs once per two ticks, just like the 30Hz replay suite.
      if(!(a.frame%2))ctl(plan(r))
      a.tick()
      if(landmarks.length&&r.z>=landmarks[0])a.shot(sign+'-'+landmarks.shift())
      if(sector!==r.sector){
        assert.equal(r.sector,sector+1);assert(r.split_added>0)
        splits.push({at:r.centis,remaining:r.grant[r.sector]+r.clock_gain-r.centis,bonus:r.bonus_gate})
        sector=r.sector
      }
      if(r.t%90===0)positions.push([r.z,r.x,r.speed,r.bends,r.heat])
      for(let i=0;i<r.n;i++)if(r.item[i].kind===7){
        if(r.item[i].blinker)blink++
        if(r.item[i].change&&r.item[i].used)passed++
      }
      warnings+=r.heat>795;peak=Math.max(peak,r.speed)
      assert(a.frame<8500)
    }
    assert.equal(r.z>=r.end,true);assert.equal(r.end,3936)
    assert(r.won);assert.equal(sector,2);assert(peak>61);assert(warnings>0&&blink>0&&passed>0)
    assert.equal(a.host.fps,30)
    result[sign]={metres:r.end,drifts:r.bends,passed:r.passes,centis:r.centis,max:r.fastest,stars:r.stars,splits}
    return positions
  }finally{a.stop()}
}
function heat(){
  const a=app({hz:60}),z=observe(a)
  try{
    a.tap(416,442);a.tap(190,441)
    const r=z.first()
    a.tick(68);a.touch(1,213,402,1)
    let limit=580,dir=0
    while(limit--&&!r.overheat){
      const target=r.x+r.vx*.1, next=Math.abs(target)<.09?0:-Math.sign(target)
      if(next!==dir){
        if(dir)a.key(dir>0?32:30,false)
        if(next)a.key(next>0?32:30,true)
        dir=next
      }
      a.tick()
    }
    if(dir)a.key(dir>0?32:30,false)
    assert.equal(r.hurt,0,'test throttle separately from wall friction')
    assert(r.heat>=900&&r.overheat>0);const high=r.speed
    a.touch(3,213,412,1);a.tick(88)
    assert(r.speed<high&&r.heat<530)
    a.tick(72);assert(!r.overheat)
    a.press(1);assert.equal(z.view.scene,8)
    a.tap(260,100);assert(a.save()[5]&128)
    a.press(1);a.tap(230,21);assert.equal(a.save()[5]&128,0)
    result.heat={hotSpeed:Math.round(high*3.6),cooled:true}
  }finally{a.stop()}
}
function timeout(){
  const a=app(),z=observe(a)
  try{
    a.press(28);a.tap(435,33);a.key(31,true)
    const r=z.first()
    a.tick(1140);assert.equal(z.view.scene,7);assert.equal(r.sector,0)
    assert.equal(r.reason,1);assert(r.lost&&r.z<r.stage_end[0]&&r.centis<r.limit)
    result.checkpointFailure=true
  }finally{a.stop()}
}
migration()
theme()
heat()
timeout()
const line=driveWithCamera(false),seat=driveWithCamera(true)
assert.deepEqual(line,seat,'camera must not change handling, timing or scoring')
fs.writeFileSync(out+'/update.json',JSON.stringify(result,null,2))
console.log(JSON.stringify(result))
