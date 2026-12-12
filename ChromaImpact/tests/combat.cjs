// Timing, input and progression checks. No graphics or debug hooks in the app.
const assert=require('node:assert/strict')
const {setup,d,now,tap,tick,press,drive}=require('./route.cjs')
const wait=n=>{for(let i=0;i<n;i++)tick()}
const pulse=k=>{press(k,true);press(k,false);tick()}
function start(x=240,y=340){
  setup();wait(7);tap(x,y)
  if(y===340){
    assert.equal(now()[63],100,'opening chapter')
    wait(5);tap(440,28)
  }
  tick();assert.equal(now()[0],3)
}
// A fresh save can try Shion in the lab. Choosing a locked fighter before
// her story clear stays in the roster rather than opening a regular trial.
setup();wait(7);tap(73,269);wait(5);tap(336,170);wait(5)
assert.equal(now()[165],3);assert.equal(now()[164],0)
tap(265,420);wait(6)
assert.equal(now()[0],12);assert.equal(now()[164],0);assert.equal(now()[162],0)
assert.equal(now()[172],0,'crew selection bypassed the duel')
setup();wait(7);tap(73,269);wait(5);tap(336,170);wait(5);tap(82,425);wait(5)
assert.equal(now()[0],3);assert.equal(now()[57],3);assert.equal(now()[118],2)
assert.equal(now()[164],0);assert.equal(now()[162],0);assert.equal(now()[172],0)
// Ordinary film tap leads into dialogue, not straight into combat.
setup();wait(7);tap(241,347);wait(7);assert.equal(now()[160],1)
tap(200,200);assert.equal(now()[160],0);assert.equal(now()[0],17)
assert.equal(now()[64],0)
wait(6);tap(436,25);assert.equal(now()[0],3)
start()
press(36,true);wait(18)
assert.equal(now()[7],9,'should be charging')
press(36,false);wait(3)
assert.equal(now()[7],10,'release heavy')
assert(now()[28]>=2)
start()
press(36,true);wait(18);pulse(1);assert.equal(now()[0],4)
press(36,false);wait(6);pulse(1);assert.equal(now()[0],3)
assert.equal(now()[7],0,'resume should not release a phantom charge')
start()
while(!(now()[23]===1&&now()[25]-now()[24]<=7)&&now()[16]<3000)tick()
pulse(37);assert.equal(now()[14],1,'perfect dodge')
pulse(36);wait(9);assert.equal(now()[7],11,'buffered counter')
start(170,430)
assert.equal(now()[11],300)
pulse(57);pulse(38);let height=0
assert.equal(now()[11],200);assert.equal(now()[167],0)
for(let i=0;i<70;i++){height=Math.max(now()[6],height);tick()}
assert(height>0&&height<140,'air special must remain on screen')
assert.equal(now()[6],0)
start(170,430)
pulse(57);wait(1);pulse(36);wait(1)
assert.equal(now()[7],5,'flying kick')
wait(5);pulse(36);wait(3)
assert([6,14].includes(now()[7]),'dive or landing')
for(let fighter=0;fighter<5;fighter++){
  setup();d.runTest(fighter,0);wait(2)
  pulse(22)
  assert(now()[87]>0,'technique cooldown '+fighter)
  assert(now()[7]>=15||now()[90]>0,'signature move '+fighter)
  setup();d.runTest(fighter,0);wait(2)
  assert.equal(now()[11],300)
  pulse(23)
  assert.equal(now()[7],12);assert.equal(now()[167],1)
  assert.equal(now()[11],0);assert(now()[21]>30,'missing super cut-in')
  for(let n=0;n<160&&now()[167];n++)tick()
  assert.equal(now()[167],0);assert(now()[28]>0,'super did not hit '+fighter)
  pulse(23);assert.equal(now()[167],0,'300 meter required')
}
start()
wait(1600)
assert.equal(now()[0],9,'unattended fight ends in KO')
tap(350,431);wait(4);assert.equal(now()[4],120)
start(299,435)
assert.equal(now()[3],0)
for(let i=0;i<200&&now()[3]===0;i++){if(i%6===0)pulse(36);else tick()}
assert.equal(now()[3],1,'endless progresses through waves')
for(let i=0;i<6;i++){
  setup();d.beginTest(i,1)
  // The full replay alternates rescue/raid. Hard mode takes the other
  // branch in each district, covering the entire twelve-route matrix.
  const r=drive(1,{stopAt:i,flipRoute:1,skipFilms:true})
  assert(r.won&&r.totals[5][0]===i+'-5','hard boss clear in '+i)
  assert.equal(r.album,1<<i,'hard photo '+i)
  assert.equal(r.allies,1<<i,'hard ally '+i)
  assert.equal(r.doors,7,'manual exits')
  assert.equal(r.residents,1,'complete conversation')
  assert.equal(r.items,3,'all quest stages')
  assert.equal(r.shops,2,'both shops')
  assert.equal(r.trials,0,'story cannot grant trial badges')
  assert.equal(r.roster,0,'deferred duel unlocked a fighter')
  assert.deepEqual(r.challenges,i<4?[i]:[])
  assert.equal(r.active,0)
  assert.equal(r.encore,1<<i)
  assert.equal(r.skipped,2,'skipped intro and boss film')
  assert.equal(r.paths,1<<(2*i+1-i%2),'other route')
}
console.log('OK: crew gates, previews, film skip, charge, pause, dodge, air, retry, five techniques and supers, endless, six hard chapters, four deferred duels, streets, album, shops')
