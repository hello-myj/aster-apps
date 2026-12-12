// Drive the actual .ast through aster-sim, including touch and in-memory saves.
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path')
const {Host}=require('../tools/sim-root.cjs')('host')
const {MemoryFS}=require('../tools/sim-root.cjs')('memory-fs')
const {crc32}=require('node:zlib')
const {loadPackage}=require('../tools/sim-root.cjs')('package')
process.chdir(path.resolve(__dirname,'..'))
fs.mkdirSync('build',{recursive:true})
const pkg=loadPackage('dist/riscv/osptek-p4/aster.chromaimpact.ast')
assert.match(pkg.manifest.version,/^1\.4\.\d+$/)
const memoryStorage=new MemoryFS()
let ms=0,host,frames=0,events=[],lastFrame
const audio=[]
// Layout is in little-endian 32-bit words. Keep the trailing fields named
// so adding another release doesn't silently move album or score assertions.
const save14={magic:0x43520107,words:88,active:32,run:33,roster:77,pace:78,album:79,choice:80,vocals:81,
  allies:82,paths:83,clear120:84,trials:85,encore:86}
const save13=save14
function assertRecord(data){
  assert.equal(data.length,4*save13.words)
  assert.equal(data.readUInt32LE(),save13.magic)
  assert.equal(data.readUInt32LE(data.length-4),crc32(data.subarray(0,-4)),'bad save CRC')
  return data
}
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
function press(action,x,y,slot=0){
  const e={type:'touch',action,x,y,slot,frame:frames}
  events.push(e);host.input(e)
}
function tap(x,y,n=9){press(1,x,y);tick();press(3,x,y);tick(n-1)}
function key(code,pressed){
  const e={type:'key',code,pressed,frame:frames};events.push(e);host.input(e)
}
function test(){
  boot();tick(8);shot('title')
  tap(246,336,7);shot('intro')
  tap(440,28,4);shot('start')
  for(let n=0;n<7;n++){
    press(1,413,409,1);tick(2);press(3,413,409,1)
    shot('hit'+n);tick(5)
  }
  press(1,150,423);tick(3);press(1,241,415,1);tick(4);shot('dash');press(3,241,415,1)
  press(3,150,423);tick(6)
  key(36,true);tick(17);shot('charge');key(36,false);tick(4);shot('heavy')
  tick(14);tap(453,20);shot('pause')
  tap(229,213);shot('guide')
  const d=host.diagnostics()
  console.log('frames, heap, peak, handles',frames,host.instance.exports.__heap_base.value,d.guestPeakBytes,d.handles)
  console.log('playback',audio.filter(m=>m.op==='effect').map(m=>[m.ms,m.desc.pitch]))
  assert(!d.trap);assert(d.handles.effect<=4)
  assert(audio.some(m=>m.op==='effect'&&m.desc.pitch===63800))
  assert(audio.some(m=>m.op==='effect'&&m.desc.pitch===66800))
  // The checked-in first-fight replay is a regression fixture, never overwritten.
  assert.deepEqual({version:1,step_ms:34,seed:2069,frames,events},
    JSON.parse(fs.readFileSync('tests/first-fight.json')))
  const slots=[...memoryStorage.nodes].filter(([k])=>k.endsWith('.sav'))
  assert.equal(slots.length,2)
  for(const [,node] of slots)assertRecord(node.data)
  fs.writeFileSync('build/report.json',JSON.stringify(d,null,2))
  host.stop()
}
if(require.main===module)test()
module.exports={boot,press,tap,tick,key,shot,events,audio,save13,save14,assertRecord,get host(){return host},get frame(){return lastFrame},get clock(){return ms}}
