const fs=require('node:fs'),assert=require('node:assert/strict')
const {app,out}=require('./sim.cjs')
const {observe}=require('./observe.cjs')
const {drive}=require('./pilot.cjs')
const a=app(),o=observe(a),v=o.view
a.tap(65,437);a.tap(234,445);a.shot('relay-cover');a.tap(306,425)
const r=o.race(v.order)
const result=[]
try {
  const state={view:v,race:r}
  for(let i=0;i<14;i++){
    assert.equal(v.relay,i);assert.equal(v.scene,5)
    assert.equal(r.region,i%6);assert.equal(r.task,10)
    const initial=r.limit
    const info=drive(a,state,{touch:i%2===1,step:3,onTick:(app,car)=>{
      if(car.frames>=475&&car.frames<477&&i<2)app.shot('bound'+i)
    }})
    assert(info.won,JSON.stringify(info));assert.equal(v.scene,22)
    assert.equal(v.relay_bonus,initial+r.clock_gain-info.time)
    assert.equal(a.save()[2],0,'relay wins cannot advance campaign')
    assert.equal(a.save()[140],v.relay_score)
    if(i===1)a.shot('supply')
    const chosen=i<4?(i%2)+1:0
    const budget=Math.min(3600,v.relay_bonus+400+(!chosen?700:0))
    result.push({id:r.id,begin:initial,gates:r.clocks,clock:r.clock_gain,time:r.centis,meters:v.relay_score})
    a.tap(230,283+61*chosen)
    assert.equal(r.limit,budget)
  }
  // Deliberately brake off the racing line to consume the timer.
  a.key(31,true);a.key(30,true)
  for(let i=0;i<2700&&v.scene===5;i++)a.tick()
  a.key(31,false);a.key(30,false)
  assert.equal(v.scene,6)
  a.tick(32);a.shot('final-relay')
  assert.equal(v.scene,21)
  const distance=a.save()[140];assert(distance>=result.at(-1).meters)
  assert.equal(a.save()[2],0)
  a.press(28)
  assert.equal(v.relay,0);assert.equal(v.relay_score,0)
  assert.equal(a.save()[140],distance)
  assert.equal(r.limit,1780)
  console.log('14 legs, bonuses, time-out and restart',distance)
  fs.writeFileSync(out+'/relay.json',JSON.stringify({result,distance}))
}finally{a.stop()}
