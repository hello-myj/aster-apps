// Exercise the exact shipping AST in the local aster-sim Host. Fast captures
// omit only the desktop-to-Qt PNG encoding, never an application frame.
'use strict'
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path')
const sim=require('../tools/sim-root.cjs')
const {Host}=sim('host'),{MemoryFS}=sim('memory-fs'),{loadPackage}=sim('package')
const {PNG}=require(require.resolve('pngjs',{paths:[sim.root]}))
const {crc32}=require('node:zlib')
process.chdir(path.resolve(__dirname,'..'))
const packageFile='dist/riscv/osptek-p4/aster.postaldrift.ast'
const pkg=loadPackage(packageFile)
assert.equal(pkg.manifest.id,'aster.postaldrift')
const out='build/qa'
fs.mkdirSync(out,{recursive:true})
function rgb(raw){
  const result=new PNG({width:480,height:480})
  for(let j=0;j<480*480;j++){
    const c=raw.readUInt16LE(j*2),p=j*4
    result.data[p]=Math.round((c>>11)*255/31)
    result.data[p+1]=Math.round((c>>5&63)*255/63)
    result.data[p+2]=Math.round((c&31)*255/31)
    result.data[p+3]=255
  }
  return result
}
function app({fast=true,storage=new MemoryFS(),watch=null,source=pkg,hz=30}={}){
  let ms=0,image=null,raw=null,frames=0,events=[],audio=[],log=[]
  const host=new Host(source,{width:480,height:480,maxTouchPoints:5,clock:()=>ms,catalog:[source],memoryStorage:storage,
    deviceProfile:{board:'osptek-p4-st7102'},send(m){
      if(m.type==='frame')image=m.data
      if(m.type==='audio')audio.push({at:ms,...m})
      if(m.type==='log'||m.type==='error')log.push(m)
    }})
  if(fast)host.present=s=>{
    assert.equal(s.w,480);assert.equal(s.h,480);assert(s.ptr>0)
    host.fit=null;host.presentCount++
    raw=host.bytes(s.ptr,480*480*2)
    return 0
  }
  host.start()
  function tick(n=1){
    for(let i=0;i<n;i++){
      ms=Math.round(frames*1000/hz)
      host.tick()
      if(watch)watch(frames,raw)
      frames++
    }
  }
  const emit=event=>{events.push({...event,frame:frames});host.input(event)}
  const key=(code,pressed)=>emit({type:'key',code,pressed})
  const touch=(action,x,y,slot=0)=>emit({type:'touch',action,x,y,slot})
  const press=(code,delay=2)=>{key(code,true);tick();key(code,false);tick(delay-1)}
  const tap=(x,y,delay=2)=>{touch(1,x,y);tick();touch(3,x,y);tick(delay-1)}
  function png(){return fast?PNG.sync.write(rgb(raw)):image}
  function shot(name){fs.writeFileSync(out+'/'+name+'.png',png())}
  function slots(){
    return [...storage.nodes].filter(([k])=>k.endsWith('.sav')).map(([name,val])=>({name,val}))
      .sort((a,b)=>b.val.data.readUInt32LE(4)-a.val.data.readUInt32LE(4))
  }
  function save(){
    const p=slots()[0].val.data
    assert.equal(p.readUInt32LE(0),0x50440110)
    assert.equal(p.readUInt32LE(p.length-4),crc32(p.subarray(0,-4)))
    return new Uint32Array(p.buffer.slice(p.byteOffset,p.byteOffset+p.byteLength))
  }
  function stop(){
    const d=host.diagnostics()
    assert(!d.trap,JSON.stringify(d.trap))
    assert((d.handles.effect||0)<=4)
    host.stop()
    return d
  }
  tick(3)
  return {host,log,events,audio,storage,slots,save,tick,key,touch,press,tap,shot,stop,png,
          get frame(){return frames},get raw(){return raw},get ms(){return ms}}
}
function cartridge(data=fs.readFileSync(out+'/trials.sav')){
  const storage=new MemoryFS()
  const root=path.join(sim.root,'memory-session',pkg.manifest.id,'data')
  storage.mkdirSync(root,{recursive:true})
  storage.writeFileSync(path.join(root,(data.readUInt32LE(4)&1)?'station-b.sav':'station-a.sav'),data)
  return storage
}
module.exports={app,cartridge,pkg,packageFile,sim,PNG,rgb,out}
if(require.main===module){
  const a=app({fast:false})
  a.shot('title');a.press(28);a.shot('letter')
  a.tap(432,30);a.shot('ready')
  a.press(1);a.shot('pause')
  const d=a.stop()
  console.log(a.log.slice(-4),d.guestPeakBytes,d.handles,a.audio.filter(m=>m.op==='start').map(m=>m.name))
  const b=app()
  b.tap(232,439);b.tap(432,30)
  b.tick(82);b.shot('start')
  b.tick(52);b.shot('road')
  b.tick(66);b.shot('bend')
  b.key(57,true);b.tick(19);b.shot('slide');b.key(57,false);b.tick(8);b.shot('release')
  b.tick(55);b.shot('bridge')
  console.log(b.log.slice(-3),b.stop().guestPeakBytes)
}
