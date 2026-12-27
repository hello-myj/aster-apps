// From a fresh cartridge to all six headlines. Never alter the save or game
// memory. Every action is dispatched through the simulator's public events.
const fs=require('node:fs'),assert=require('node:assert/strict')
const {app,out}=require('./sim.cjs'),{observe}=require('./observe.cjs')
const {drive}=require('./pilot.cjs')
// Retry with a different approach, never with a synthetic save. Clean-run
// contracts use a wider safety margin, leaving a pass clear even in snow.
function profiles(r,perfect){
  const careful={step:1,space:.166,temperature:892,look:.96,gold:50,hunt:false,tolerance:.05}
  const quick={step:1}
  const wide={step:1,space:.19,temperature:914,look:1.10,tolerance:.072}
  const clean=r.task===3||r.task===5||r.task===9
  const attempts=[
    ...(clean?[careful,quick]:[quick,careful]),
    wide,
    {step:2,space:.14,temperature:795,look:1.25,gold:52,hunt:false},
    {step:1,space:.09,temperature:828,look:.91,gold:54,hunt:false},
    {step:1,space:.18,temperature:840,look:1.36,gold:65,tolerance:.088},
    {step:2,space:.136,temperature:662,look:1.35,gold:53,tolerance:.09},
    {step:1,space:.18,temperature:713,look:1.22,gold:58,hunt:false},
    {step:3,space:.13,temperature:832,look:.96,gold:54},
    {step:1,space:.115,temperature:920,look:1.35,gold:56},
    {step:1,space:.167,temperature:822,look:1.15,gold:54,tolerance:.053},
    {step:1,space:.14,temperature:863,look:1.37,gold:50,hunt:false}
  ]
  if(!perfect)attempts.unshift({step:4},{step:3,hunt:false})
  return attempts
}
function tour({replay=false,hard=false,store=false,quiet=false,perfect=false}={}){
  let a=app(),z=observe(a),v=z.view
  const result=[],traces=[]
  const press=(k=28)=>a.press(k),tap=(x,y)=>a.tap(x,y)
  const checkScene=(n)=>assert.equal(v.scene,n,'Scene after '+v.order+' on frame '+a.frame)
  function story(){
    let pages=0
    while(v.scene===4||v.scene===19){
      if(v.scene===19&&v.step===1)a.shot('ending')
      if(v.scene===4&&v.act===2&&v.step===12)a.shot('intro'+v.region)
      if(v.scene===4&&v.step===0)a.shot('story'+v.region)
      if(pages++>20)throw Error('Dialogue stuck')
      if(pages%2)press()
      else tap(359,437)
    }
  }
  if(hard){tap(40,437);tap(399,32);tap(382,90);press(1);press(1)}
  press()
  function course(id){
    checkScene(5)
    assert.equal(v.order,id)
    if(!z.race0)z.race0=z.first()
    const st={view:v,race:z.race0}
    assert.equal(st.race.id,id)
    const attempts=profiles(st.race,perfect)
    for(const [attempt,profile] of attempts.entries()){
      const opt={...profile,touch:id%2===1}
      opt.onTick=(a,r)=>{
        if(id%6===0&&r.frames===310)a.shot('post'+r.region)
        if(id%6===5&&r.frames>=145&&r.frames<147)a.shot('chase'+r.region)
        if(id%6===5&&r.frames===280)a.shot('overtake'+r.region)
        if(id%6===1&&r.frames===535)a.shot('hazard'+r.region)
      }
      const info=drive(a,st,opt)
      info.attempt=attempt+1
      result.push(info)
      checkScene(7)
      if(!quiet)console.log([info.id,info.stars,info.hits,info.time,info.gold,info.drifts,
        info.mail,info.gates,info.air,info.passes,info.tow,info.goal,info.task===5?info.gap:''].join('\t'))
      if(info.won&&(!perfect||info.stars===3)){
        if(id<36)assert.equal(a.save()[2],id+1)
        assert.equal(a.save()[24+id],info.stars)
        traces.push({id,frame:a.frame,stars:info.stars,touch:opt.touch})
        a.tick(22)
        if(id%6===5)a.shot('prize'+Math.floor(id/6))
        if(id===0||id===36)a.shot('reward'+id)
        return
      }
      if(attempt===attempts.length-1){a.shot('blocked'+id);throw Error('Could not pass '+JSON.stringify(info))}
      press(19)
    }
  }
  try{
    for(let id=0;id<36;id++){story();course(id);press()}
    story()
    checkScene(1)
    assert.equal(a.save()[2],36);assert.equal(a.save()[138],1)
    if(store)fs.writeFileSync(out+'/finish.sav',a.slots()[0].val.data)
    tap(69,392);checkScene(2)
    tap(452,144)
    for(let d=0;d<6;d++){
      if(d)tap(452,144)
      assert.equal(v.order,36+d*3)
      press()
      for(let k=0;k<3;k++){course(36+d*3+k);press()}
      checkScene(2)
    }
    const record=a.save()
    for(const n of record.slice(24,78))assert(n>=1&&n<=3)
    let stars=record.slice(24,78).reduce((a,b)=>a+b,0)
    if(perfect)assert.equal(stars,162)
    console.log('All 54',stars,'stars',a.frame,'frames',a.events.length,'inputs',a.audio.filter(m=>m.op==='effect').length,'effects')
    if(store){
      fs.writeFileSync(out+'/trials.sav',a.slots()[0].val.data)
      fs.mkdirSync(out+'/recordings',{recursive:true})
      for(const [p,node] of a.storage.nodes)if(p.endsWith('.pdr'))
        fs.writeFileSync(out+'/recordings/'+require('node:path').basename(p),node.data)
    }
    if(replay)fs.writeFileSync(out+'/inputs.json',JSON.stringify({traces,frames:a.frame,events:a.events}))
  }finally{
    fs.writeFileSync(out+'/tour'+(hard?'-hard':'')+'.json',JSON.stringify(result,null,2))
    a.stop()
  }
}
if(require.main===module)tour({replay:process.argv.includes('--record'),store:true,hard:process.argv.includes('--hard'),perfect:process.argv.includes('--perfect')})
module.exports=tour
