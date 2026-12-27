// A real completion save, six districts, every page and all 28 garage
// swatches. Viewing and trial drives cannot spend coins or rewrite a record.
const assert=require('node:assert/strict'),fs=require('node:fs')
const {app,cartridge,out}=require('./sim.cjs'),{observe}=require('./observe.cjs')
const {drive}=require('./pilot.cjs')
const a=app({storage:cartridge(fs.readFileSync(out+'/complete.sav'))})
const {tap,press,shot,tick}=a,state=observe(a),v=state.view
const initial=a.save()
const pages=new Set()
function seeGallery(){
  tap(55,437);tap(235,375);tap(68,330)
  assert.equal(v.scene,13)
  const seen=new Set()
  for(let i=0;i<24;i++){
    seen.add(v.photo)
    const id=v.photo
    if(id>0&&id<=12){
      tap(260,436)
      while(v.scene===4){
        const key=v.chapter+'-'+v.step
        assert(!pages.has(key),key);pages.add(key)
        if([3,6,8,13].includes(v.step)){
          tick(24);shot('page'+key)
        }
        press(28)
      }
    }else if(id===13||id===14){
      tap(232,442)
      for(let j=0;j<5;j++){assert.equal(v.scene,19);press(28)}
      assert.equal(v.scene,12)
      tap(63,330)
      for(let j=0;j<id;j++)tap(457,243)
      assert.equal(v.photo,id)
    }else if(id>=18){
      shot('card'+(id-18));tap(219,438);assert(v.hidden)
      press(28);assert(!v.hidden)
    }
    assert.equal(v.scene,13)
    tap(450,239)
  }
  assert.equal(seen.size,24);assert.equal(pages.size,108)
  press(1);press(1);press(1)
  assert.equal(v.scene,0)
}
function garage(){
  tap(423,441)
  for(let i=0;i<7;i++){
    if(i)tap(447,133)
    assert.equal(v.car,i)
    for(let j=0;j<4;j++){
      tap(46+49*j,370);tick(12)
      assert.equal(v.paint,j)
      if(j===0)shot('car'+i)
    }
    tap(184,438)
    const r=state.race(Math.max(0,i-1)*6)
    assert.equal(r.car,i);assert.equal(r.paint,3)
    tick(71);press(37);tick(7)
    assert(r.skill>0)
    shot('burst'+i)
    press(1);tap(192,325)
    assert.equal(v.scene,9)
  }
  press(1);assert.deepEqual(a.save(),initial)
}
function bonus(){
  tap(421,439);tap(68,428)
  for(let i=0;i<6;i++){
    tap(74+i%2*230,316+(i>>1)*50)
    assert.equal(a.save()[23],i+1)
  }
  shot('tuned');tap(333,418);assert.equal(a.save()[23],0)
  press(1);press(1);assert.equal(v.scene,0)
}
try{
  seeGallery();garage();bonus()
  console.log('Gallery 24/24, both endings, scenes 108/108, 28 paints, 7 skills and 6 souvenirs')
}finally{a.stop()}
// Change car and upgrade the fleet after setting a record. Neither setting
// should change the initial conditions of an existing replay.
const b=app({storage:cartridge()}),st=observe(b)
try{
  b.tap(418,440);b.tap(447,138);b.tap(61,443)
  for(let i=0;i<3;i++)for(let k=0;k<3;k++)b.tap(374,94+63*i)
  b.press(1);b.tap(92,370);b.tap(350,443)
  b.tap(53,440);b.tap(67,330);b.tap(452,138);b.tap(39,242);b.press(28)
  const race=st.first()
  assert.equal(race.car,1)
  const r=drive(b,{view:st.view,race},{step:2})
  assert(r.won)
  if(b.save()[78]===r.time){
    b.press(1);b.press(1);b.tap(193,342)
    for(let i=0;i<3;i++)b.tap(449,141)
    b.tap(337,427);b.tap(66,335);b.tap(455,140);b.tap(39,238);b.tap(361,173);b.tap(126,374)
    assert.equal(st.view.scene,24);assert.equal(race.car,1)
    b.tap(269,432);b.tap(273,432);b.tick(500)
    assert(race.won);assert.equal(race.centis,r.time)
    console.log('Tuned run replayed with the recorded car',r.time)
  }else throw Error('Record not beaten')
}finally{b.stop()}
