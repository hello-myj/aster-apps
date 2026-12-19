// Drive the actual .ast through aster-sim, including touch and in-memory saves.
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path')
const {Host}=require('../../../aster-sim/src/host')
const {MemoryFS}=require('../../../aster-sim/src/memory-fs')
const {loadPackage}=require('../../../aster-sim/src/package')
process.chdir(path.resolve(__dirname,'..'))
fs.mkdirSync('build',{recursive:true})
const pkg=loadPackage('dist/riscv/osptek-p4/aster.chromarush.ast')
const memoryStorage=new MemoryFS()
let ms=0,host,frames=0,events=[],lastFrame
const audio=[]
function boot(){
  host=new Host(pkg,{memoryStorage,width:480,height:480,clock:()=>ms,catalog:[pkg],
    deviceProfile:{board:'osptek-p4-st7102'},send:m=>{
      if(m.type==='frame')lastFrame=m.data
      if(m.type==='audio')audio.push({ms,...m})
    }})
  host.start()
}
function tick(n=1){
  for(let i=0;i<n;i++){
    host.tick()
    ms+=34;frames++
  }
}
function shot(name){
  fs.writeFileSync('build/'+name+'.png',lastFrame)
}
function press(action,x,y){
  const e={type:'touch',action,x,y,frame:frames}
  events.push(e);host.input(e)
}
function tap(x,y,n=9){press(1,x,y);tick();press(3,x,y);tick(n-1)}
function draw(points,gap=2){
  for(let i=0;i<points.length;i++){press(i?2:1,...points[i]);tick(gap)}
  press(3,...points.at(-1));tick()
}
function slots(){
  return [...memoryStorage.nodes.entries()].filter(([k])=>k.endsWith('.sav')).map(([k,v])=>v.data).sort((a,b)=>b.readUInt32LE(4)-a.readUInt32LE(4))
}
function data(){return new Int32Array(Uint8Array.from(slots()[0]).buffer)}
function main(){
  boot();tick(7);shot('title')
  tap(240,350);shot('map')
  tap(320,423);shot('cast')
  tap(220,429);shot('intro')
  tap(300,245);shot('arena')
  press(1,150,279);tick(3)
  press(2,150,191);tick(3)
  press(2,240,191);tick(2);shot('aim')
  press(3,240,191);tick(6);shot('dash')
  tick(10);shot('blast')
  tick(14);shot('clear')
  tick(26);shot('second')
  const opening={version:1,step_ms:34,seed:107,frames,events:[...events]}
  fs.writeFileSync('build/opening.json',JSON.stringify(opening,null,2))
  assert.deepEqual(opening,require('./opening.json'),'opening touch sequence changed')
  const d=host.diagnostics()
  console.log(d.trap,d.frame,d.presents,d.handles,d.guestPeakBytes,host.instance.exports.__heap_base.value)
  assert(!d.trap);assert.equal(d.handles.effect,4);assert.equal(data()[34],1)
  tap(452,26);shot('pause')
  tap(240,335);shot('saved')
  host.stop();boot();tick(6);tap(240,355);shot('resumed')
  assert.equal(data()[34],1)
  tap(450,25);tap(240,205);shot('help')
  tap(240,419);tap(242,418);shot('help3')
  tap(245,419);tap(245,275);shot('settings')
  host.stop()
}
if(require.main===module)main()
module.exports={boot,tick,shot,press,tap,draw,slots,data,audio,events,get host(){return host},get frames(){return frames},get image(){return lastFrame}}
