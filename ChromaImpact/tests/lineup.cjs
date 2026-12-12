// The logic-only fixture grants the roster, never HP, gear, trial badges, chapter
// progress or upgrades. Every character is then picked through the real menu.
'use strict'
const fs=require('node:fs')
const assert=require('node:assert/strict')
const {setup,tick,tap,drive,now,d,checkpoint}=require('./route.cjs')
const report=[]
function wait(){for(let i=0;i<8;i++)tick()}
function choose(x,y){tap(x,y);wait()}
for(const pace of [70,85,100]){
  for(let hero=0;hero<5;hero++)for(let flipRoute=0;flipRoute<2;flipRoute++){
    setup();wait()
    assert.deepEqual([...now().slice(162,165)],[0,0,0])
    assert.equal(now()[172],0)
    d.lineupRecruitments()
    assert.deepEqual([now()[172],now()[162]],[15,0])
    if(pace!==70){
      choose(431,32)
      choose(355,353)
      if(pace===100)choose(355,353)
      choose(240,410)
    }
    assert.equal(now()[166],pace)
    choose(90,268);choose(48+96*hero,151)
    assert.equal(now()[165],hero)
    choose(248,420)
    assert.equal(now()[164],hero)
    const result=drive(1,{flipRoute,skipFilms:true})
    const {won,area,room,totals,objectives,paths,allies,items,doors}=result
    const row={hero,pace,flipRoute,won,area,room,objectives,doors,items,allies,paths,
      trials:result.trials,encore:result.encore,skipped:result.skipped,supers:result.supers,
      roster:result.roster,challenges:result.challenges,
      bossSeconds:Math.round(totals.filter(([name])=>name.endsWith('-5')).reduce((s,x)=>s+x[1],0)/1000),
      count:totals.length,battleSeconds:Math.round(totals.reduce((s,x)=>s+x[1],0)/1000)}
    console.log(hero,pace,flipRoute,won,area,room,row.count,row.battleSeconds)
    assert.equal(now()[57],hero)
    report.push(row)
  }
}
if(!process.argv.includes('--no-report'))fs.writeFileSync('build/lineup.json',JSON.stringify(report,null,2))
for(const r of report){
  assert(r.won&&r.count===36&&r.items===18&&r.objectives===7&&r.doors===42&&r.allies===63,JSON.stringify(r))
  assert.equal(r.trials,0)
  assert.equal(r.roster,15)
  assert.deepEqual(r.challenges,[])
  assert.equal(r.encore,63)
  assert.equal(r.skipped,13)
  assert.equal(r.paths,r.flipRoute?0x666:0x999)
}
console.log('Verified',report.length,'runs,',report.length*36,'encounters.')

// Reach a real hard-mode checkpoint in an already visited district. Only the
// roster is granted, so the route, shop purchase and records all come from
// ordinary gameplay. This catches a switch accidentally resetting district 0.
setup();wait();d.lineupRecruitments()
assert(drive(1,{stopAt:1,skipFilms:true}).won)
choose(44,428) // results -> title
choose(49,433) // district board
choose(125,352);choose(73,422);choose(314,429)
assert.equal(now()[32],1)
const partial=drive(1,{skipFilms:true,suspendAt:s=>s[0]===3&&s[58]===2&&!s[38]})
assert(partial.suspended)
choose(452,24);choose(240,419)
assert.equal(now()[0],0)
const before=checkpoint()
assert.deepEqual([before[0],before[1],before[3],before[14],before[35]],[1,1,1,0,2])
const permanent=state=>[state[31],state[46],state[65],state[66],state[67],state[162],state[163],state[172]]
const progress=permanent(now())
function select(hero){choose(66,266);choose(48+96*hero,158)}
select(0);choose(289,430)
assert.equal(now()[0],0)
assert.deepEqual(checkpoint(),before,'same fighter reset a live district')
select(3);choose(78,431)
assert.deepEqual([now()[0],now()[57],now()[118]],[3,3,2])
choose(449,25);choose(235,419)
assert.deepEqual(checkpoint(),before,'a temporary tryout replaced the story')
select(1);choose(265,421)
assert.equal(now()[0],22)
assert.deepEqual(checkpoint(),before,'selection must await confirmation')
choose(78,411)
assert.deepEqual([now()[0],now()[165],now()[164]],[12,0,0])
assert.deepEqual(checkpoint(),before,'cancel lost story checkpoint')
choose(144,158);choose(265,420)
assert.equal(now()[0],22)
choose(310,427)
const after=checkpoint()
assert.deepEqual([now()[0],now()[171],now()[164]],[0,1,1])
assert.deepEqual([after[0],after[1],after[2],after[3],after[4],after[5],after[14]],[1,0,0,1,120,25,1])
assert.deepEqual([after[35],after[36],after[39]],[0,2,0])
for(let j=6;j<after.length;j++)if(![14,36,43].includes(j))
  assert.equal(after[j],0,'stale district field '+j)
assert.deepEqual(permanent(now()),progress,'switch removed permanent progress')
choose(240,345)
assert.deepEqual([now()[0],now()[2],now()[3],now()[32],now()[57],now()[58],now()[63]],
  [3,1,0,1,1,0,0],'continue after switch should enter first encounter')
console.log('Same fighter, preview, cancel and selected-district restart verified.')
