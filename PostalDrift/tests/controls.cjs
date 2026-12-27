'use strict'
const assert=require('node:assert/strict'),fs=require('node:fs')
const {app,cartridge,out}=require('./sim.cjs'),{observe}=require('./observe.cjs')
const {crc32}=require('node:zlib')
const checks=[]
function check(name,test){test();checks.push(name);console.log('PASS',name)}
check('Fresh save, story focus and five P4 contacts',()=>{
  const a=app(),z=observe(a),v=z.view
  try{
    a.press(28);assert.equal(v.scene,4);a.press(15);a.press(28)
    assert.equal(v.scene,5,'Enter on focused Skip starts race')
    const r=z.first()
    a.tick(94)
    assert(r.ready===0)
    a.touch(1,37,436,0);a.touch(1,346,429,1);a.touch(1,432,435,2)
    a.touch(1,209,457,3);a.touch(1,135,438,4);a.tick()
    assert.equal(v.held,1+2+8+16+32)
    a.touch(3,37,436,0);a.tick();assert.equal(v.held,2+8+16+32)
    a.touch(2,58,439,4);a.tick();assert.equal(v.held,1+8+16+32)
    a.touch(2,210,411,3);a.tick();assert.equal(v.held,1+4+16+32)
    for(let j=1;j<5;j++)a.touch(3,0,0,j)
    a.tick();assert.equal(v.held,0)
    a.key(105,true);a.key(30,true);a.key(105,false);a.tick();assert.equal(v.held,1)
    a.host.setPaused(true);const t=r.t
    a.tick(41);assert.equal(r.t,t)
    a.host.setPaused(false);a.tick();assert.equal(v.scene,8);assert.equal(v.held,0)
    a.press(1);a.tick(5);assert(r.t>t&&r.t<t+20)
    a.press(19);assert(r.ready>132&&r.z===0)
    assert(a.audio.some(m=>m.op==='effect'&&m.desc.flags===1))
    assert(a.audio.some(m=>m.op==='effect-stop'))
    assert.equal(a.slots().length,0)
  }finally{a.stop()}
})
check('Garage tryout preserves the exact challenge, paint and progress',()=>{
  const a=app({storage:cartridge()}),z=observe(a),v=z.view
  const {tap,press,shot,touch,tick}=a
  try{
    const before=a.save()
    tap(32,440);tap(57,391);tap(90,242)
    assert.equal(v.order,51);assert.equal(v.mode,1)
    tap(202,434);tap(445,144);tap(94,373);assert.equal(v.paint,1)
    touch(1,152,121,0);const start=v.rotation
    touch(2,322,128,0);tick();touch(3,322,128,0)
    assert(start!==v.rotation)
    shot('custom')
    tap(197,439);assert.equal(v.scene,5)
    const r=z.first();assert.equal(r.paint,1);assert.equal(r.car,1)
    tick(67);touch(1,439,436,2);tick();touch(3,439,436,2);assert(r.skill>0&&r.energy<100)
    shot('skill1')
    press(1);tap(187,324);assert.equal(v.scene,9)
    press(1);assert.equal(v.scene,2);assert.equal(v.mode,1);assert.equal(v.order,51)
    press(28);assert.equal(v.scene,5);assert.equal(r.id,51)
    assert.deepEqual(a.save(),before)
  }finally{a.stop()}
})
check('Audio switch, gallery return, book, settings and handbook',()=>{
  const a=app({storage:cartridge()}),v=observe(a).view
  try{
    const {press,tap,shot}=a
    tap(50,446);tap(377,445);press(1);assert.equal(v.scene,1)
    tap(250,389);tap(248,239);tap(262,183);assert.equal(v.hidden,1)
    press(28);assert.equal(v.hidden,0);press(1);assert.equal(v.scene,12)
    tap(399,331);press(1);assert.equal(v.scene,12);press(1)
    tap(67,449)
    for(let i=0;i<8;i++){assert.equal(v.page,i);shot('help'+i);tap(390,432)}
    assert.equal(v.page,0);press(1)
    tap(415,28);tap(312,152);assert.equal(a.save()[5]&2,2)
    tap(356,90);tap(369,241);tap(345,297);shot('options');press(1)
    tap(401,381);shot('radio')
    assert.equal(v.scene,11)
    tap(352,129);assert.equal(a.save()[151],25)
    tap(129,125);assert.equal(v.scene,13)
    tap(216,302);shot('record-cover');press(1);assert.equal(v.scene,11)
    tap(392,28);assert.equal(v.scene,25);shot('tunes')
    tap(409,443);tap(413,437);shot('tunes2')
    tap(258,381);assert.equal(v.radio,23)
    tap(411,412);assert.equal(v.radio,24);tap(411,412);assert.equal(v.radio,0)
    tap(50,396);assert.equal(v.radio,24);tap(50,396);assert.equal(v.radio,23)
    tap(256,406);assert.equal(v.radio_paused,1);tap(226,418)
    for(let i=0;i<25;i++)tap(449,154)
    assert.equal(v.radio,23)
    const starts=a.audio.filter(x=>x.op==='start');assert(starts.length>=29)
    assert.equal(new Set(starts.map(x=>x.data)).size>=25,true)
    press(1);assert.equal(v.scene,1);assert(a.save()[5]&2)
  }finally{a.stop()}
})
check('Dual slots recover truncated and corrupt data, then accept writes',()=>{
  const a=app()
  a.tap(53,435);a.tap(420,29);a.tap(307,93)
  const serial=a.save()[1],pace=a.save()[147]
  a.tap(308,155)
  assert.equal(a.slots().length,2)
  const memory=a.storage,older=Buffer.from(a.slots()[1].val.data)
  a.slots()[0].val.data=a.slots()[0].val.data.subarray(0,16)
  a.stop()
  const b=app({storage:memory})
  assert(b.log.some(m=>m.message?.includes('delivered 0')))
  b.tap(68,432);b.tap(400,23);b.tap(382,193)
  assert.equal(b.save()[1],serial+1);assert.equal(b.save()[147],pace)
  assert.equal(b.save()[5],1)
  b.slots()[0].val.data[20]=255
  b.stop()
  const c=app({storage:memory});c.tap(45,430);c.tap(423,28)
  c.tap(377,237);assert.equal(c.save()[5],4);c.stop()
  memory.limit=older.length
  const d=app({storage:memory}),v=observe(d).view
  d.tap(36,438);d.tap(380,29);d.tap(365,155)
  assert(v.failed);d.shot('no-space');memory.limit=Infinity
  d.tap(380,93);assert(!v.failed);assert.equal(d.save()[147],0);d.stop()
})
check('First simulator revision migrates, preserving stars and tuning',()=>{
  const early=Buffer.from(fs.readFileSync(out+'/trials.sav').subarray(0,616))
  early.writeUInt32LE(0x50440100);early.writeUInt32LE(crc32(early.subarray(0,612)),612)
  const a=app({storage:cartridge(early)})
  assert.equal(observe(a).view.order,35)
  a.tap(69,431);a.tap(417,29);a.tap(355,89)
  assert.equal(a.save().byteLength,856);assert.equal(a.save()[2],36)
  assert.equal(a.save()[153],0);a.stop()
})
check('Upgrade debit caps and persistent car selection',()=>{
  const a=app({storage:cartridge()})
  let credit=a.save()[4]
  a.tap(424,442);a.tap(53,443)
  for(let i=0;i<4;i++)a.tap(399,89)
  assert.equal(a.save()[20],3);assert.equal(a.save()[4],credit-300)
  a.press(1);a.tap(446,147);a.tap(90,374);a.tap(380,441)
  assert.equal(a.save()[3],1);assert.equal(a.save()[7],1);assert.equal(a.save()[4],credit-351)
  a.tap(396,444);a.tap(331,433);assert.equal(a.save()[4],credit-351)
  const storage=a.storage;a.stop()
  const b=app({storage});const v=observe(b).view;b.tap(416,434)
  assert.equal(v.car,1);assert.equal(v.paint,1);b.stop()
})
check('Town weather, postcard and a held virtual joystick',()=>{
  const a=app(),o=observe(a),v=o.view
  const {tap,press,touch,tick,shot}=a
  try{
    tap(49,448);tap(390,333);tap(310,434)
    const t=o.town();assert.equal(t.weather,0)
    tap(252,28);tap(265,28);assert.equal(t.weather,2)
    shot('rain-drive');tap(423,78);assert(t.polaroid);shot('view-rain')
    tap(300,319);assert(!t.polaroid)
    press(15);assert.equal(t.weather,3)
    touch(1,233,266,0);touch(2,301,266,0);touch(1,393,422,1)
    tick(54);touch(3,393,423,1);touch(3,307,262,0);tick(6)
    assert(t.x>405&&t.near);assert.equal(v.held,0);shot('snow-drive')
    tap(405,410);assert.equal(v.scene,18);press(1)
    assert.equal(t.job,0)
    press(57);press(28);assert.equal(t.job,1)
  }finally{a.stop()}
})
fs.writeFileSync(out+'/controls.json',JSON.stringify(checks,null,2))
