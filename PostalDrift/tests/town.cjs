'use strict'
const assert=require('node:assert/strict'),fs=require('node:fs')
const {app,cartridge,out}=require('./sim.cjs')
const {observe}=require('./observe.cjs')
const stepCapture=process.argv.includes('--record')
const sim=app({storage:cartridge()})
const {tick,press,tap,shot,key}=sim
const state=observe(sim),v=state.view
let u,q
const timer=()=>v.age
function until(ms){while(timer()<ms)tick()}
const marks=[[110,235],[170,162],[265,200],[232,285],[341,301],[396,212]]
function finishPuzzle(d){
  assert.equal(u.stage,1)
  tick()
  if(!q)q=state.visit()
  assert.equal(q.d,d)
  shot('game'+d)
  switch(d){
    case 0:
      for(const [i,x] of [132,341,210].entries()){
        let left=150
        while(left--){
          let a=Math.floor(timer()*2/3)&1023,p=a&511
          const beam=240+Math.trunc((((p*(512-p)+32)>>6)*(a&512?-1:1))*165/1024)
          if(Math.abs(beam-x)<17&&timer()-q.last>350)break
          tick()
        }
        assert(left>=0)
        tap(227,380)
        assert.equal(q.step,i+1)
      }break
    case 1:for(const x of [59,146,407])tap(x,330)
      break
    case 2:
      tick(24);shot('song')
      until(3150)
      for(const i of [[0,2,1,0],[2,0,1,2],[1,0,2,1]][q.flavor]){tap(100+132*i,278);tick(5)}
      break
    case 3:
      for(let i=0;i<5;i++){until(1620+i*620);tap(234,391)}
      break
    case 4:
      for(let j=0;j<16;j++){
        let a=10;for(let k=0;k<4;k++)if((1<<k)&j)a^=[3,7,14,12][k]
        if(a===15){for(let k=0;k<4;k++)if((1<<k)&j)tap(90+k*100,333);break}
      }break
    case 5:for(const [x,y] of marks){tap(x,y+28);tick(3)}break
  }
  assert.equal(u.stage,2,'Win mini-game '+d)
  shot('stamp'+d)
  tap(277,337)
}
function to(k,goal,d){
  let left=240
  const which=k==='x'?(goal>u.x?32:30):(goal>u.y?31:17)
  let a=goal>u[k]?1:-1
  if(Math.abs(goal-u[k])<10)return
  key(which,true)
  while(a*(goal-u[k])>13&&left--){
    if(u.job===1&&left===194)shot('map'+d)
    tick()
  }
  key(which,false);tick(6)
  assert(left>0,'Unreachable at '+d+'/'+u.job+' '+k+' '+u[k]+' '+goal)
}
function play(){
  tap(25,440);tap(393,332);tap(445,150)
  for(let d=0;d<6;d++){
    assert.equal(v.scene,23)
    if(d)tap(440,144)
    assert.equal(v.region,d)
    shot('local'+d)
    tap(308,438)
    if(!u)u=state.town()
    assert.equal(u.d,d)
    shot('street'+d)
    for(let j=0;j<3;j++){
      assert.equal(u.job,j)
      if(Math.abs(u.y-u.gy)>60){
        const between=Math.round((u.x+u.gx)/(2*228))*228
        to('x',between,d);to('y',u.gy+13,d)
      }
      to('x',u.gx,d)
      assert.equal(u.near,1)
      shot('spot'+d+'-'+j)
      if(j===0)press(57);else tap(395,414)
      assert.equal(v.scene,18)
      shot('townTalk'+d+'-'+j)
      tap(247,338)
      if(j===2)finishPuzzle(d)
      assert.equal(v.scene,17);assert.equal(sim.save()[132+d],j+1)
    }
    press(1);tap(210,222)
  }
  const record=sim.save()
  assert.equal(record[138],3,'bonus ending')
  fs.writeFileSync(out+'/complete.sav',sim.slots()[0].val.data)
  press(1);tap(235,379);shot('full-album');tap(342,397)
  assert.equal(v.scene,19);shot('secret')
  tick(10)
  console.log({frames:sim.frame,events:sim.events.length,towns:[...record.slice(132,138)],endings:record[138]})
  if(stepCapture)fs.writeFileSync(out+'/town.json',JSON.stringify({frames:sim.frame,events:sim.events}))
}
try{play()}finally{sim.stop()}
