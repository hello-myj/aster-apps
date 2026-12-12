// Branch off the real story replay. Enter the optional arcade, play all
// eight cues, restart the application and inspect the persisted reward.
const assert=require('node:assert/strict'),fs=require('node:fs')
const s=require('./sim.cjs')
const replay=JSON.parse(fs.readFileSync('build/story.json'))
const marks=JSON.parse(fs.readFileSync('build/marks.json'))
const slot=()=>[...s.host.storageFs.nodes].filter(([name])=>name.endsWith('.sav'))
  .map(([,f])=>f.data).sort((a,b)=>b.readUInt32LE(4)-a.readUInt32LE(4))[0]
const pulse=key=>{s.key(key,true);s.key(key,false)}
const runField=i=>s.assertRecord(slot()).readInt32LE((s.save13.run+i)*4)
assert(Number.isInteger(marks['cabinet-0']),'generate a 1.3 story with tests/route.cjs first')
assert.equal(replay.step_ms,34)
assert(marks['film-0-0-400']<marks['cabinet-0'],'expected 1.3 opening film')
s.boot()
let j=0
// Render all frames but only serialize shots around the cabinet.
const encode=s.host.screen.toBuffer.bind(s.host.screen)
s.host.screen.toBuffer=()=>null
for(let f=0;f<=marks['cabinet-0'];f++){
  while(replay.events[j]?.frame===f)s.host.input(replay.events[j++])
  s.tick(1)
}
s.key(32,false);s.key(30,false);s.tick(5)
assert.equal(runField(35),2,'expected stop two')
assert.equal(runField(20),0,'reward already taken')
const score=runField(9),before=runField(5)
const snap=name=>fs.writeFileSync('build/'+name+'.png',encode('image/png'))
snap('machine')
pulse(36)
const phrase=[36,36,37,57,36,37,57,36]
for(let i=0;i<325;i++){
  for(let k=0;k<8;k++)if(i===Math.round((k+2)*120000/136/34))pulse(phrase[k])
  s.tick(1)
  if(i===70)snap('beat')
  if(i===265)snap('beat-result')
}
assert.equal(runField(20),1,'cabinet reward')
assert.equal(runField(5),Math.min(300,before+100),'cabinet grants one 100-point burst, capped at 300')
assert.equal(runField(9),score+1200,'eight correct notes')
assert.equal(slot().readInt32LE(s.save13.album*4),1,'district photograph')
assert.equal(slot().readInt32LE(s.save13.trials*4),0,'cabinet must not unlock fighters')
s.host.stop();s.boot();s.tick(7);s.tap(233,350);s.shot('street-resumed')
assert.equal(runField(20),1,'reward survived restart')
s.tap(455,30);s.tap(235,422);s.tap(294,265);s.shot('album-open')
s.tap(76,155);s.shot('postcard')
assert(s.audio.filter(m=>m.op==='start').at(-1).data.equals(fs.readFileSync('res/audio/arrival.mp3')))
assert(!s.host.diagnostics().trap)
console.log('Street cabinet, all eight notes, restored save, album and memory OK')
s.host.stop()
