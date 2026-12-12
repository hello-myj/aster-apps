'use strict'
// Verify the spatial phase using the real 16 ms combat/travel model, then
// compare the floor and shadow pixels of both complete WASM builds.
const assert=require('node:assert/strict'),fs=require('node:fs')
const {now,d}=require('./route.cjs')
const {loadPackage}=require('../tools/sim-root.cjs')('package')
const {Host}=require('../tools/sim-root.cjs')('host')
const {MemoryFS}=require('../tools/sim-root.cjs')('memory-fs')
const bank=fs.readFileSync('res/stride.bin')
const report={characters:[],frames:0}
function poses(h){
  const start=bank.readUInt32LE(h*4),end=bank.readUInt32LE(4+h*4)
  const a=bank.subarray(start,end)
  assert(a.length<=460800)
  const distinct=new Set()
  for(let i=0;i<32;i++){
    const p=2*a.readUInt32LE(4*i),limit=i<31?2*a.readUInt32LE(4*i+4):a.length
    assert.equal(a.readUInt16LE(p),84)
    const n=a.readUInt16LE(p+2)
    let j=p+4,lowest=-n
    for(let row=0;row<n;row++){
      let last=0
      while(a.readUInt16LE(j)!==65535){
        const x=a[j+1],pixels=a[j]
        assert(pixels>0&&x>=last&&x+pixels<=172)
        last=x+pixels;j+=2+2*pixels;lowest=row-n
      }
      j+=2
    }
    assert.equal(j,limit)
    if(i%16<=9)assert(lowest>=-2,'planted foot too high '+i+': '+lowest)
    if(i%16===13)assert(lowest<=-5,'flight phase did not leave ground')
    distinct.add(a.subarray(p,limit).toString('base64'))
  }
  assert.equal(distinct.size,32)
  return a.length
}
function motion(h,street,dir){
  d.runTest(h,street)
  const speed=street?(h===2?6:5):h===1?4:5
  const code=dir>0?32:30
  const span=street?1440:864
  const lo=street?30:32,hi=street?span-33:span-32
  let x=now()[5],old=x
  d.input(code,1)
  for(let i=0;i<260;i++){
    d.update(16)
    const next=Math.min(hi,Math.max(lo,x+speed*dir))
    assert.equal(now()[5],next)
    if(next===x)assert.equal(d.phaseTest(),0,'still running at wall')
    else assert.equal(d.phaseTest(),dir*(1+Math.abs(next-old-dir*speed)%160))
    x=next
  }
  d.input(code,0);d.update(16)
  assert.equal(d.phaseTest(),0)
  assert.equal(now()[5],x)
  d.input(dir===1?30:32,1);d.update(16)
  assert.equal(d.phaseTest(),-dir)
  d.input(57,1);d.update(16)
  // In free travel, elevation is integrated last. The take-off pose is
  // suppressed by P.z immediately, then the next step clears ground phase.
  assert(now()[6]>0);d.update(16);assert.equal(d.phaseTest(),0)
  return speed
}
function instance(pkg,i){
  let ms=0,errors=[]
  const host=new Host(pkg,{memoryStorage:new MemoryFS(),width:480,height:480,catalog:[pkg],
    clock:()=>ms,deviceProfile:{board:'osptek-p4-st7102'},
    send:m=>{if(m.type==='log'&&/unavailable|invalid/.test(m.message))errors.push(m.message)}})
  function tick(n=1){for(let j=0;j<n;j++){host.tick();ms+=34}}
  function tap(x,y){for(const action of [1,3])host.input({type:'touch',action,x,y});tick(6)}
  // Keep the real canvas renderer. No PNG encoding is needed for pixel reads.
  host.screen.toBuffer=()=>null
  host.start();tick(8);tap(89,265)
  if(pkg===base){
    tap(80+i*160,172);tap(245,421);tap(160,425)
  }else{
    tap(48+i*96,172);tap(72,431)
    assert.equal(host.diagnostics().handles.effect,4,'preview did not start')
  }
  tick(23)
  const read=host.diagnostics().abiCalls.aster_fs_read
  function event(code,pressed){host.input({type:'key',code,pressed})}
  // Only compare the ground visible between the technique and burst buttons.
  function ground(){return Buffer.from(host.screen.getContext('2d').getImageData(112,324,250,13).data)}
  function close(){
    assert(!host.diagnostics().trap);assert.equal(errors.length,0)
    assert.equal(host.diagnostics().abiCalls.aster_fs_read,read,'file read during run')
    host.stop()
  }
  return {tick,event,ground,close}
}
const base=loadPackage('dist/ChromaImpact-1.1.2.ast')
const live=loadPackage('dist/riscv/osptek-p4/aster.chromaimpact.ast')
for(let i=0;i<5;i++){
  const bytes=poses(i)
  const speeds=[0,1].map(t=>{motion(i,t,-1);return motion(i,t,1)})
  const a=i<3?instance(base,i):null,b=instance(live,i)
  const steps=[[30,true,49],[30,false,3],[32,true,21],[32,false,7],[30,true,10]]
  for(const [key,down,n] of steps){
    a?.event(key,down);b.event(key,down)
    for(let j=0;j<n;j++){
      a?.tick();b.tick()
      if(a)assert(a.ground().equals(b.ground()),'shadow drift at frame '+report.frames)
      report.frames++
    }
  }
  a?.close();b.close()
  report.characters.push({id:i,bytes,frames:32,combatSpeed:speeds[0],streetSpeed:speeds[1]})
}
console.log('Matching ground tracks, unchanged speeds, synchronized contacts',report)
fs.writeFileSync('build/gait.json',JSON.stringify(report,null,2))
