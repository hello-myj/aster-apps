// Read-only pilot for the shipping package. A decision uses the route map
// and Host telemetry; all steering, pedals and skills go through host.input.
'use strict'
const clamp=(n,a,b)=>Math.max(a,Math.min(n,b))
const {abs,sign,min,max}=Math
const BLOCK=5,HAZARD=6,VAN=7,GATE=2,RAMP=4,BOOST=3,MAIL=1,EXTRA_TIME=8
const taskItem=[null,MAIL,null,null,GATE,null,RAMP,null,null,null,EXTRA_TIME]
const cache=new WeakMap()
function wave(a){
  const x=a&511
  return ((x*(512-x)+32)>>6)*(a&512?-1:1)
}
function itinerary(r){
  let map=cache.get(r)
  if(!map||map.id!==r.id||map.last>r.frames||map.car!==r.car||map.end!==r.end){
    map={id:r.id,car:r.car,end:r.end,jobs:[],cars:[],last:0,start:0}
    for(let j=0;j<r.n;j++){
      const p=r.item[j]
      if(p.kind===VAN)map.cars.push(p)
      else if(!p.used)map.jobs.push(p)
    }
    map.jobs.sort((a,b)=>a.z-b.z)
    cache.set(r,map)
  }
  map.last=r.frames
  return map
}
function plan(r,opt={}){
  if(r.ready)return [0,r.ready<=14,false,false,false]
  const map=itinerary(r),x=r.x,speed=r.speed,z=r.z,k=r.curve,task=r.task
  const body=task===3||task===5||task===9
  const needDraft=task===8&&r.tows<(r.goal+1)*60
  const targets=[],danger=[],air=max(r.air,r.grace,r.shield)
  const v=max(speed,31),look=v*(opt.look||1.08)
  const hitX=x+r.vx*(r.region===4?.135:.09)
  let rescue=false,urgent=false,coast=false,paceCar=false
  // Vehicles change lane after their turn indicator. Aim alongside the
  // destination lane, not the current bumper. This earns a side pass and
  // leaves us in the slipstream right up to the pass.
  for(const p of map.cars){
    const d=p.z-z
    if(d>(body?155:104)||d< -3||p.used)continue
    let dt=d/max(13,v-p.speed)
    const u=p.origin+p.change
    if(dt<1.02||needDraft&&dt<1.5||body&&dt<2.6){
      if(body&&abs(u)>.4&&air<dt*60){
        const meeting=z+dt*v
        // If a moving van will block one half of the median, commit to
        // the other route while the fork is still ahead.
        for(let m=r.bend;m<r.count&&r.arc[m].begin<z+105;m++){
          const a=r.arc[m]
          if(a.type===4&&meeting>a.begin-17&&meeting<a.end+38&&a.begin+10>z){
            targets.push({u:-u,dt:clamp((a.begin+16-z)/v,.02,.9),weight:7.2})
          }
        }
      }
      if(dt<.25&&abs(u-hitX)<.43)rescue=true
      danger.push({dt,u,h:.285,guard:air>dt*60+8,car:true})
      if(needDraft&&dt<1.4)coast=true
      if(needDraft&&d>17&&d<38&&speed>42)paceCar=true
    }
  }
  while(map.start<map.jobs.length&&map.jobs[map.start].used)map.start++
  for(let i=map.start;i<map.jobs.length;i++){
    const p=map.jobs[i],d=p.z-z
    if(d>look)break
    if(p.used||d<0)continue
    const dt=d/v
    let u=p.x,kind=p.kind
    if(kind===BLOCK||kind===HAZARD){
      if(kind===HAZARD){
        const tick=r.t+Math.round(dt*60)
        if(r.region===1)u=p.origin+wave(4*tick+20*p.id)*.00019
        if(r.region===5)u=p.origin+wave(3*tick)*.00022
      }
      if(dt<.26&&abs(u-hitX)<.45)rescue=true
      danger.push({dt,u,h:.32,guard:air>dt*60+5,car:false})
    }else{
      const main=taskItem[task]===kind
      if(main&&dt<.55)urgent=true
      const weight=main?5:kind===BOOST?2.9:kind===RAMP?2.3:kind===MAIL?1.7:opt.hunt===false?0:.45
      if(weight)targets.push({dt,u,weight})
    }
  }
  if(r.sector+1<r.segments){
    const d=(r.stage_end[r.sector]-z)/v
    if(d>=0&&d<1.18)targets.push({dt:d,u:(r.sector+r.region)%2?-.47:.47,weight:3.6})
  }
  // Reserve a shield for tight traffic in clean-run events. Resist firing
  // on the jump, where the landing would consume most of its duration.
  const skill=opt.skills!==false&&r.energy>=100&&!r.skill&&r.air<8&&
      (!body||rescue||r.end-z<155)
  let best=1e8,target=0
  const draftWeight=needDraft?13:.55
  for(let j=-16;j<=16;j++){
    const y=j/20
    let score=.46*abs(y)+.38*abs(y-hitX)
    for(const p of targets){
      const dist=abs(y-p.u),prize=max(0,1.2-p.dt)*p.weight
      score+=prize*(.45*dist+min(.67,max(0,dist-.06)))
    }
    for(const p of danger){
      const dist=abs(y-p.u)
      const avoid=(!p.guard&&!skill)
      const watching=needDraft&&p.car&&p.dt>.58
      const margin=watching?.09:p.h+(opt.space||.112)
      if(avoid&&abs(p.u)<.44&&p.dt<.75&&(y-p.u)*(hitX-p.u)<0){
        // Do not switch sides if the obstacle is closer than the lateral
        // travel required to get safely across its centreline.
        if(abs(hitX-p.u)+p.h+.15>p.dt*(k*(y-hitX)>0?1.05:1.58))score+=12
      }
      if(avoid&&dist<margin){
        const priority=body?32:urgent?10:19
        score+=(margin-dist)*priority*(1.3-min(1.17,p.dt))
      }
      if(p.car){
        const aim=needDraft?(watching?.19:.343):.37
        score+=draftWeight*max(0,1.32-p.dt)*min(.78,abs(dist-aim))
      }
    }
    if(score<best){target=y;best=score}
  }
  const arc=r.arc[r.bend],s=abs(k)
  let drift=s>.17&&r.speed>14&&!r.air&&!r.hit&&r.lock<3
  if(r.charge>=(opt.gold||50)||r.charge>=24&&arc.end-r.z<6)drift=false
  if(opt.drift===false)drift=false
  const compensate=k*min(1.75,(speed/45)**2)*.07*(1-.62*r.drift)
  const delta=target-hitX+compensate
  const threshold=opt.tolerance||.048
  let dir=abs(delta)<threshold?0:sign(delta)
  if(opt.steer===false)dir=0
  const brake=paceCar
  const heat=r.heat<(opt.temperature||900)-(r.throttle?0:158)
  const throttle=opt.gas!==false&&!coast&&!brake&&!r.hit&&!r.air&&!r.overheat&&heat&&
    (s<.8||r.drift>.45&&abs(delta)<.22)
  return [dir,drift,skill,brake,throttle]
}
function control(a,useTouch=false){
  const keys=[[30,40,430,0],[32,120,430,0],[57,329,430,1],[37,436,430,2],[31,230,455,3],[17,230,407,4]]
  let previous=[0,0,0,0,0,0]
  return ([dir=0,drift=false,skill=false,brake=false,gas=false]=[])=>{
    const events=[dir<0,dir>0,drift,skill,brake,gas].map(Boolean)
    for(const down of [false,true])for(let i=0;i<keys.length;i++){
      if(events[i]===down&&events[i]!==!!previous[i]){
        const [k,x,y,slot]=keys[i]
        if(useTouch)a.touch(down?1:3,x,y,slot)
        else a.key(k,down)
      }
    }
    previous=events
  }
}
function drive(a,state,opt={}){
  const r=state.race||state.first()
  const input=control(a,opt.touch)
  const start=a.frame
  let last=0
  while(state.view.scene===5){
    if(a.frame-start>10500)throw Error('Timeout '+r.id)
    if(!last--){input(plan(r,opt));last=(opt.step||3)-1}
    if(opt.onTick)opt.onTick(a,r)
    a.tick()
  }
  input()
  if(state.view.scene!==6)throw Error('Expected finish, got '+state.view.scene)
  a.tick(32)
  let info={id:r.id,task:r.task,won:r.won,stars:r.stars,time:r.centis,gold:r.gold,limit:r.limit,
     hits:r.hurt,drifts:r.bends,mail:r.post,gates:r.gates,air:r.jumps,passes:r.passes,
     tow:Math.floor(r.tows/60),goal:r.goal,gap:Math.floor(r.z-r.foe_z),max:r.fastest,length:r.end,metres:Math.trunc(r.z),sector:r.sector+1,intake:r.clock_gain,
      supers:r.perfect,totalBudgetLeft:r.limit+r.clock_gain-r.centis}
  return info
}
module.exports={plan,drive,control}
