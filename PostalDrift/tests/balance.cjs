// Independent, deliberately simple policies. A decision sees at most the
// closest item within 55 m, the current bend and the state of the car.
'use strict'
const fs=require('node:fs'),assert=require('node:assert/strict')
const {app,cartridge}=require('./sim.cjs'),{observe}=require('./observe.cjs'),{control}=require('./pilot.cjs')
function setup(car=0,pace=1,first=false){
  const a=app(first?{}:{storage:cartridge()}),o=observe(a),v=o.view
  a.tap(40,443)
  if(1!==pace){a.tap(412,30);a.tap(350,92);if(0===pace)a.tap(350,92);a.press(1)}
  if(car){a.tap(230,332);for(let i=0;i<car;i++)a.tap(450,156);a.tap(363,437)}
  assert.equal(v.scene,1);a.tap(77,337);assert.equal(v.scene,2)
  return {a,o,v,car,pace,first}
}
function open(st,id){
  const {a,o,v}=st
  if(v.scene===7)a.tap(77,443)
  assert.equal(v.scene,2)
  if((id>=36)!==!!v.mode)a.tap(54,434)
  const cols=id<36?6:3
  for(let k=0;k<6&&v.region!==Math.floor(id/cols)%6;k++)a.tap(440,144)
  assert.equal(v.region,Math.floor(id/cols)%6)
  a.tap(12+Math.floor(456*(.5+id%cols)/cols),243);assert.equal(v.order,id);a.press(28)
  if(v.scene===4)a.tap(438,30)
  assert.equal(v.scene,5)
  let r=st.r??=id===0?o.first():o.race(id)
  assert.equal(r.id,id);assert.equal(r.car,st.car);assert.equal(r.difficulty,st.pace)
  return r
}
function nearest(r){
  let item=null,dist=55
  for(let i=0;i<r.n;i++){
    const p=r.item[i],dz=p.z-r.z
    if(p.used||dz<0||dz>=dist)continue
    if([1,2,4,5,6,7].includes(p.kind)){
      item=p;dist=dz
    }
  }
  return [item,dist]
}
function simple(r,v,policy,opt={}){
  const t=r.t
  if(policy==='idle')return []
  if(policy==='alwaysSlide')return [0,true]
  if(!t)return []
  if(policy==='tapSlide')return [0,t%90<58]
  if(policy==='skillOnly')return [0,false,r.energy===100]
  if(policy==='glide')return [0,Math.abs(r.curve)>.17&&r.charge<50]
  if(policy==='glideK')return [0,Math.abs(r.curve)>.17&&r.charge<50,r.energy===100&&!r.skill]
  let [p,d]=nearest(r),goal=0,brake=false
  const protect=policy.startsWith('slow'),mod=policy.endsWith('K')
  if(p&&policy!=='center'){
    if(p.kind===7&&r.task===8&&r.tows<r.goal*60&&d>12){
      goal=p.x
      brake=protect&&r.draft>.5&&d<34
    }else if(p.kind===7||p.kind===6||p.kind===5){
      if(Math.abs(r.x-p.x)<.50){
        goal=p.x>.2?-.32:p.x<-.2?.32:r.x<0?-.58:.58
      }else goal=r.x
    }else if(policy!=='avoid'&&policy!=='avoidK')goal=p.x
  }
  let dir=Math.abs(goal-r.x)>.185?Math.sign(goal-r.x):0
  let drift=policy!=='steer'&&Math.abs(r.curve)>.17&&r.charge<(opt.charge||50)
  let power=mod&&r.energy===100&&!r.skill
  return [dir,drift,power,brake]
}
function run(st,id,policy='idle',rate=9,opt={}){
  const {a,v}=st,r=open(st,id)
  let emits=0,lastMask=0,skillShots=0,skillTicks=0,bump=0,gap=0,follow=0
  const input=control(a,opt.touch)
  const begin=a.frame
  const info=[]
  while(v.scene===5){
    let mask=policy.call?policy(r,v,opt):simple(r,v,policy,opt)
    if(opt.trace)info.push([a.frame-begin,...mask])
    const flags=(mask[0]<0?1:mask[0]>0?2:0)|(mask[1]?4:0)|(mask[2]?8:0)|(mask[3]?16:0)
    if(flags!==lastMask){emits++;if(flags&8&&!(lastMask&8))skillShots++;lastMask=flags}
    input(mask)
    if(r.skill)skillTicks+=rate
    a.tick(rate)
    if(v.scene===5&&a.frame-begin>11000)throw Error('timeout')
    if(r.task===5){
       if(!r.air&&!(r.skill&&r.car===4)&&Math.abs(r.z-r.foe_z)<3&&Math.abs(r.x-r.foe_x)<.28)bump+=rate
       if(Math.abs(r.z-r.foe_z)<45)follow+=rate
       gap=Math.max(gap,r.z-r.foe_z)
    }
  }
  input()
  assert.equal(v.scene,6);a.tick(32);assert.equal(v.scene,7)
  const c={id,task:r.task,goal:r.goal,car:r.car,pace:r.difficulty,policy:typeof policy==='string'?policy:'custom',rate,emits,stars:r.stars,
    won:r.won,time:r.centis/100,limit:r.limit/100,gold:r.gold/100,hits:r.hurt,drifts:r.bends,perfect:r.perfect,passes:r.passes,
    gates:r.gates,air:r.jumps,letters:r.post,cash:r.cash,top:r.fastest,tow:+(r.tows/60).toFixed(2),skillShots,skillTicks,
    duel:r.task===5?{maxLead:+gap.toFixed(1),gap:Math.round(r.z-r.foe_z),bump,follow:Math.round(100*follow/(a.frame-32-begin))}:null}
  if(opt.trace)c.trace=info
  return c
}
function suite({car=0,pace=1,policy='idle',step=9,orders=Array.from({length:54},(_,i)=>i),...opt}={}){
  const st=setup(car,pace,opt.first)
  const list=[]
  try{
    for(const i of orders)list.push(run(st,i,policy,step,opt))
  }finally{
    st.a.stop()
  }
  return list
}

function comparison(){
  const all=[],summaries={}
  function job(key,config){
    const result=suite(config)
    const wins=result.filter(x=>x.won)
    summaries[key]={total:result.length,won:wins.length,main:wins.filter(x=>x.id<36).length}
    all.push(...result)
    console.log(key,summaries[key])
    return wins
  }
  for(const pace of [0,1,2])assert.equal(job('idle'+pace,{pace,policy:'idle',step:15}).length,0)
  assert.equal(job('held',{policy:'alwaysSlide'}).length,0)
  job('discrete',{policy:'slow',step:9})
  job('touch',{policy:'slow',step:15,touch:true})
  for(const x of all)if(x.duel)assert.equal(x.duel.bump,0)
  fs.writeFileSync('build/qa/balance.json',JSON.stringify({summaries,all}))
}
function rivalry(){
  const duels=[]
  for(let car=0;car<7;car++){
    const s=setup(car)
    let aim=0
    try{
      for(const id of [5,11,17,23,29,35,53]){
        let controller=null,clock=0,previous=0
        const x=run(s,id,(r,v)=>{
          if(r.aim&&!previous)aim++
          previous=r.aim
          if(clock++%9===0)controller=simple(r,v,'slowK')
          return controller
        },1)
        duels.push(x)
        assert.equal(x.duel.bump,0,'overlap on '+car+', '+id)
      }
      const recent=duels.slice(-7)
      assert(recent.some(x=>x.skillShots>0))
      if(car===6)assert(aim>0)
      console.log('car',car,recent.map(x=>x.duel.gap),aim)
    }finally{s.a.stop()}
  }
  fs.writeFileSync('build/qa/duels.json',JSON.stringify(duels))
}
if(require.main===module){
  rivalry()
  if(!process.argv.includes('--duels'))comparison()
}
module.exports={suite,setup,run,comparison,rivalry,simple}
