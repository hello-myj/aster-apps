const fs=require('node:fs'),assert=require('node:assert/strict'),path=require('node:path')
const {Host}=require('../../../aster-sim/src/host')
const {MemoryFS}=require('../../../aster-sim/src/memory-fs')
const {loadPackage}=require('../../../aster-sim/src/package')
process.chdir(path.resolve(__dirname,'..'))
fs.mkdirSync('build',{recursive:true});fs.mkdirSync('docs',{recursive:true})
const pkg=loadPackage('dist/riscv/aster.tidalrecords.ast')
function sim(width=460,storage=new MemoryFS(),capture){
  let ms=0,frame,frames=0,events=[],audio=[]
  const host=new Host(pkg,{width,height:width,clock:()=>ms,catalog:[pkg],memoryStorage:storage,
    deviceProfile:{board:width===460?'fakepod-s31':'osptek-p4-st7102'},
    send(m){if(m.type==='frame')frame=m.data;if(m.type==='audio')audio.push({...m,at:ms})}})
  host.start()
  function tick(n=1){
    for(let i=0;i<n;i++){
      host.tick()
      if(capture)capture(frames,frame)
      ms+=34;frames++
    }
  }
  function touch(action,x,y,slot=0){
    const edge=(width-460)/2,e={type:'touch',action,x:x+edge,y:y+edge,slot,frame:frames}
    host.input(e);events.push(e)
  }
  function tap(x,y,n=3){touch(1,x,y);tick();touch(3,x,y);tick(n-1)}
  function shot(name){fs.writeFileSync('docs/'+name+'.png',frame)}
  function drag(cells,steps=1,after=13){
    cells.forEach((i,k)=>{
      touch(k===0?1:k===cells.length-1?3:2,90+i%6*56,106+Math.floor(i/6)*56)
      tick(steps)
    })
    tick(after)
  }
  const slots=()=>[...host.storageFs.nodes].filter(([k])=>k.endsWith('.sav')).map(([,v])=>v)
    .sort((a,b)=>b.data.readUInt32LE(4)-a.data.readUInt32LE(4))
  const save=()=>slots()[0].data
  tick(3)
  return {host,events,storage,slots,save,audio,tick,touch,tap,drag,shot,get frames(){return frames}}
}
module.exports=sim
if(require.main===module){
  for(const width of [460,480]){
    const a=sim(width),{host,tap,drag,shot,tick,touch,save,slots}=a
    shot('cover'+width)
    tap(280,413);shot('book');tap(83,147);shot('entry');tap(32,30);tap(34,30)
    tap(391,407);shot('radio');tap(386,400);shot('compose')
    tap(119,122);tap(228,411);tick(24);shot('loop')
    assert.equal(save()[33],5)
    tap(33,31);tap(38,34);tap(112,410)
    shot('board'+width)
    const before=save().readUInt32LE(48)
    touch(1,146,106);tick();touch(2,258,106);tick(3);shot('link')
    touch(2,202,106);tick();touch(3,202,106);tick(2)
    assert.equal(save().readUInt32LE(48),before,'undo is free')
    drag([1,3])
    assert.equal(save().readUInt32LE(48),before+1,'sparse drag')
    tap(424,37);shot('pause');tap(130,294);shot('help')
    tap(225,416);tap(305,289);tap(146,106);tap(202,106);tap(258,106);tap(258,106);tick(14)
    assert.equal(save().readUInt32LE(48),1,'tap entry')
    const d=host.diagnostics()
    console.log(width,d.guestPeakBytes,d.handles,a.audio.slice(-2).map(o=>[o.op,o.name,o.desc]))
    assert(!d.trap&&d.handles.effect===4)
    assert(a.audio.some(m=>m.op==='effect'))
    assert(a.audio.some(m=>m.op==='start'))
    host.stop()
    const b=sim(width,a.storage)
    b.tap(111,410)
    assert.equal(b.save().readUInt32LE(48),1,'resumed')
    assert.equal(b.save()[33],5,'melody persisted')
    b.slots()[0].data=b.slots()[0].data.subarray(0,10)
    b.host.stop()
    const c=sim(width,b.storage)
    c.tap(111,409)
    assert.equal(c.save().readUInt32LE(48),1,'previous slot recovered')
    c.host.stop()
  }
}
