// Feed the recorded contacts through the *shipping* package and simulator.
const fs=require('node:fs'),assert=require('node:assert/strict')
const {Replay}=require('../../../aster-sim/src/replay')
const {Host}=require('../../../aster-sim/src/host')
const {loadPackage}=require('../../../aster-sim/src/package')
const {MemoryFS}=require('../../../aster-sim/src/memory-fs')
process.chdir(require('node:path').resolve(__dirname,'..'))
const pkg=loadPackage('dist/riscv/osptek-p4/aster.chromarush.ast')
const replay=new Replay(JSON.parse(fs.readFileSync('build/tour.json')))
const marks=JSON.parse(fs.readFileSync('build/marks.json'))
const storage=new MemoryFS()
let img,boosts=0,shots=0,first=true,stage=0,completed=0
function send(m){
  if(m.type==='frame')img=m.data
  if(m.type==='audio'&&m.op==='effect'&&m.desc?.pitch===92000)boosts++
}
const host=new Host(pkg,{width:480,height:480,memoryStorage:storage,clock:()=>replay.ms,
  catalog:[pkg],send,deviceProfile:{board:'osptek-p4-st7102'}})
const snapshot=name=>fs.writeFileSync('build/'+name+'.png',img)
host.start()
let peak=0
while(replay.frame<replay.config.frames){
  const j=replay.frame
  replay.step(host)
  peak=Math.max(peak,host.memory.buffer.byteLength)
  const m=marks[j]
  if(!m)continue
  snapshot((first?'':'hard-')+m);shots++
  if(m.startsWith('stage-'))stage++
  if(m.startsWith('result-')){
    const d=Number(m.slice(-1))
    const slots=[...storage.nodes].filter(([p])=>p.endsWith('.sav')).map(([,x])=>x.data)
      .sort((a,b)=>b.readUInt32LE(4)-a.readUInt32LE(4))
    const file=slots[0],idx=3+6*(first?0:1)+d
    console.log(m,first?'std':'hard',j,file.readInt32LE(8),file.readInt32LE(4*idx))
    assert.equal(file.readInt32LE(32*4),0)
    assert(file.readInt32LE(idx*4)>0)
    if(d===5)first=false
    completed++
  }
}
const d=host.diagnostics()
assert(!d.trap);assert(completed===6||completed===12);assert.equal(stage,5*completed)
assert(peak<=2097152);assert(boosts>0)
const report={completed,stage,shots,boosts,peak,heapBase:host.instance.exports.__heap_base.value,diagnostics:d}
fs.writeFileSync('build/tour-report.json',JSON.stringify(report,null,2))
console.log('OK',completed,stage,shots,boosts,peak,d.frame,d.presents)
host.stop()
