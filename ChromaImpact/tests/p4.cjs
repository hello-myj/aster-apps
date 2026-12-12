// P4 reports native ST7123 slots, which need not be contiguous. Exercise the
// same touch traces with low and sparse IDs, and compare all rendered frames.
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path')
const {Host}=require('../tools/sim-root.cjs')('host')
const {MemoryFS}=require('../tools/sim-root.cjs')('memory-fs')
const {loadPackage}=require('../tools/sim-root.cjs')('package')
const {createHash}=require('node:crypto')
process.chdir(path.resolve(__dirname,'..'))
const pkg=loadPackage('dist/riscv/osptek-p4/aster.chromaimpact.ast')
function device(capture=false){
  let ms=0,image
  const memoryStorage=new MemoryFS(),log=[],sounds=[]
  const host=new Host(pkg,{memoryStorage,width:480,height:480,clock:()=>ms,catalog:[pkg],
    maxTouchPoints:5,deviceProfile:{board:'osptek-p4-st7102'},send:m=>{
      if(m.type==='frame')image=m.data
      if(m.type==='log')log.push(m.message.trim())
      if(m.type==='audio'&&m.op==='effect')sounds.push(m.desc.pitch)
    }})
  // The actual display still renders when watching idle mode, but there is
  // no viewer consuming the 940 PNGs.
  if(!capture)host.screen.toBuffer=()=>null
  host.start()
  return {host,log,sounds,files:()=>[...memoryStorage.nodes.keys()].filter(k=>k.endsWith('.sav')),
    tick(n){for(let i=0;i<n;i++){host.tick();ms+=34}},
    touch(slot,action,x,y){host.input({type:'touch',slot,action,x,y})},
    image:()=>image}
}
function run(a,b){
  const d=device(true)
  const hash=createHash('sha256')
  function sample(n){for(let j=0;j<n;j++){d.tick(1);hash.update(d.image())}}
  sample(6)
  d.touch(b,1,221,355);d.touch(b,3,221,355);sample(5)
  d.touch(b,1,440,28);d.touch(b,3,440,28);sample(3)
  d.touch(a,1,150,420);sample(3)
  for(let k=0;k<3;k++){
    d.touch(b,1,411,408);sample(2)
    d.touch(b,3,411,408);sample(4)
  }
  d.touch(a,2,51,425);sample(2)
  d.touch(b,1,241,428);sample(3)
  d.touch(b,3,241,428);d.touch(a,3,51,425);sample(4)
  assert(d.sounds.includes(63800)&&d.sounds.includes(66800),'no hit or dodge on slots '+a+b)
  assert.equal(d.files().length,2,'intro and arena checkpoints')
  assert(!d.host.diagnostics().trap)
  d.host.stop()
  return hash.digest('hex')
}
const ref=run(0,1)
for(const [a,b] of [[0,3],[4,2],[3,4]])assert.equal(run(a,b),ref)
console.log('Identical 44-frame move / combo / dash traces for slots 01, 03, 42 and 34',ref)
const demo=device()
demo.tick(380)
demo.touch(4,1,220,220);demo.touch(4,3,220,220);demo.tick(6)
assert.equal(demo.files().length,0)
demo.touch(2,1,240,340);demo.touch(2,3,240,340);demo.tick(6)
assert.equal(demo.files().length,1)
demo.host.stop()
const idle=device()
idle.tick(940)
const windows=idle.log.filter(x=>x.startsWith('impact mode='))
for(let m of [1,2])assert(windows.filter(x=>x.includes('mode='+m)).length>=2)
assert(windows.every(x=>x.includes('fail=0')&&x.endsWith('/0')))
assert(idle.log.some(x=>x.includes('stride bank ready')))
assert(!idle.log.some(x=>x.includes('stride data unavailable')))
assert(idle.log.some(x=>x.startsWith('stride poses=')&&Number(x.split('=')[1])>10))
assert.equal(idle.files().length,0)
assert(!idle.host.diagnostics().trap)
console.log('Idle and skip left the profile untouched. Simulated clock windows:',windows)
idle.host.stop()
