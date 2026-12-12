// Observe full rival casts and the punish afterwards. This harness only sends
// ordinary key masks. It never fills either meter or changes either HP pool.
'use strict'
const assert=require('node:assert/strict')
const {controller,play,choose,moves,tiers,signalCount}=require('./counter.cjs')
const roster=['RYO','SAKU','SHION','HINA']
const [J,K,JUMP,L,U]=[4,8,16,32,64]
const TELL=1,SWING=2,RECOVER=3
const expected=[['rush','rush'],['leap','leap'],['ram','ram'],['pulse','hail']]
const near=dx=>Math.abs(dx)<49?0:dx<0?1:2

// Let the rival spend 100 in the first phase, then keep enough life on the
// field for a 300-point answer. After both attacks use the regular win policy.
function patient(){
  const shown=new Set()
  let lastPaid=-1
  return (s,a,frame,level,style)=>{
    const act=a[0],tier=a[9],gap=s[34],go=near(gap)
    if(tier>=2&&act===SWING){shown.add(tier);lastPaid=s[17]}
    const combat=choose(s,a,frame,level,style)
    if(!s[2]||s[18]||s[19]||s[20]||s[3]===12||s[3]===13)return 0
    if((act===TELL||act===SWING)&&tier>=2){
      // For the capture route let every active frame play, even if an
      // early counter could already have stopped the opponent's move.
      if(act===SWING&&a[3]===10&&a[1]<=40){
        const side=a[5]<155?1:a[5]>710?-1:s[0]>=a[5]?1:-1
        return near(a[5]+side*147-s[0])
      }
      if(act===SWING&&a[3]!==3&&a[3]!==6)return combat&~J
      return combat
    }
    if(lastPaid>=0&&s[17]-lastPaid<23&&act===RECOVER){
      if(s[6]&&Math.abs(gap)<232)return go|(frame%2?J:0)
      if(!s[7]&&Math.abs(gap)<185)return go|U
      return go|(frame%3?0:J)
    }
    if(shown.has(2)&&shown.has(3))return combat
    if(act===TELL||act===SWING){
      if(combat&(K|JUMP))return combat
      return go
    }
    const keep=shown.has(2)?30+4*(style%3):72+4*(style%3)
    if(s[38]*100>keep*s[39])return combat&~L
    if(act===0&&frame%8===0&&Math.abs(gap)<96)return go|J
    return go
  }
}

function analyze(area,rows,dt=16){
  const paid=[],movesSeen=tiers.map(()=>new Set())
  let chain=0
  for(let i=1;i<rows.length;i++){
    const r=rows[i],p=rows[i-1]
    if(r.act===SWING&&p.act!==SWING){
      movesSeen[r.tier].add(r.move)
      if(!r.tier&&r.stage)chain++
    }
    if(r.tier<2||r.act!==TELL||p.act===TELL)continue
    const name=tiers[r.tier],cost=r.tier===2?100:300
    const event={name,move:r.move,frame:i,atMs:r.ms,meterBefore:p.energy,meterAfter:r.energy}
    paid.push(event)
    assert.equal(r.move,expected[area][r.tier-2],name+' wrong move')
    assert.equal(r.stage,0,name+' should start at stage zero')
    if(dt===16)assert.equal(p.energy-r.energy,cost,name+' unexpected energy debit '+JSON.stringify(event))
    let j=i
    while(j<rows.length&&rows[j].act===TELL)j++
    if(rows[j]?.act!==SWING)continue // interrupted, no release credit
    const release=rows[j]
    event.releaseMs=release.ms
    event.releaseFrame=j
    event.warnTicks=release.tick-r.tick
    while(j<rows.length&&rows[j].act===SWING)j++
    if(j===rows.length)continue
    for(let n=i;n<j;n++){
      assert.equal(rows[n].energy,r.energy,name+' meter changed mid-cast')
      assert.equal(rows[n].tier,r.tier,name+' changed tier mid-cast')
    }
    const finish=rows[j]
    // A projectile can still land in the opening after its caster stops.
    let end=j
    while(end<rows.length&&rows[end].tick-finish.tick<46&&rows[end].act!==TELL)end++
    const cast=rows.slice(i,Math.max(end,j+1))
    event.damaged=r.hp-cast.at(-1).hp
    event.perfect=finish.perfect>r.perfect
    event.evaded=!event.damaged&&rows.slice(i,j).every(f=>f.player!==12)&&
      cast.some(f=>f.mask&(K|JUMP|U)||Math.abs(f.x-r.x)>40)
    event.recovered=finish.act===RECOVER
    event.endFrame=j
    // Check real HP loss after the attack has fired. A whiffed button
    // press, a new windup or a player's invulnerable L cannot pass.
    const contact=rows.slice(release.frame,end).find(f=>f.enemy<release.enemy&&f.player!==12)
    event.returnDamage=contact?release.enemy-contact.enemy:0
    if(contact)event.returnMs=contact.ms-release.ms
  }
  return {moves:movesSeen.map(set=>[...set]),chain,paid}
}

// Replay the identical approach, then stop pressing buttons exactly when
// the warning appears. Damage here distinguishes a successful dodge from
// a threat that could never have reached the player in the first place.
function unguarded(d,area,rows,event,dt){
  d.invite(area,0,0,0)
  for(let i=0;i<event.frame;i++)d.tick(rows[i].mask,dt)
  const initial=rows[event.frame]
  const before=new Int32Array(d.memory.buffer,d.observe(),41)
  assert.deepEqual([before[0],before[2],before[17],before[38]],
    [initial.x,initial.hp,initial.tick,initial.enemy],'inconsistent comparison replay')
  let released=false
  for(let i=0;i<400;i++){
    d.tick(0,dt)
    const s=new Int32Array(d.memory.buffer,d.observe(),41)
    const a=new Int32Array(d.memory.buffer,d.signals(),signalCount)
    if(released&&a[0]===TELL)break
    if(a[0]===SWING&&a[9]===initial.tier)released=true
    if(s[2]<initial.hp)return released?initial.hp-s[2]:0
  }
  return 0
}

function observe(d,area,style,dt=16,masks){
  const rows=[]
  function collect(s,frame,mask,a){
    if(masks)masks.push(mask)
    rows.push({frame,mask,hp:s[2],x:s[0],player:s[3],ms:s[16],tick:s[17],perfect:s[23],
      enemy:s[38],act:a[0],move:moves[a[3]],energy:a[8],tier:a[9],stage:a[10]})
  }
  const result=play(d,area,0,1,0,style,0,collect,patient(),dt)
  const analysis=analyze(area,rows,dt)
  for(const e of analysis.paid)if(e.evaded&&e.returnDamage>0)
    e.unguardedDamage=unguarded(d,area,rows,e,dt)
  return {...result,...analysis}
}

// Same mask/step protocol as recruit.cjs. Return one uninterrupted win;
// no artificial enemy meter, no imported save, and no scene transitions.
function record(d,area){
  for(let style=0;style<6;style++){
    const masks=[],result=observe(d,area,style,34,masks)
    const full=t=>{
      const e=result.paid.find(cast=>cast.name===t)
      return e?.recovered&&e.evaded&&e.returnDamage>0&&e.unguardedDamage>0
    }
    if(result.won&&full('burst')&&full('zenith'))return {masks,result}
  }
  throw Error('No full 34 ms replay for '+roster[area])
}

function suite(){
  const d=controller(),report=[]
  for(let area=0;area<4;area++){
    const basic=play(d,area,0,0),seen=tiers.map(()=>new Set()),proof={}
    assert(!basic.won&&basic.hp===0,'basic J defeated '+roster[area])
    let maxChain=basic.basicLinks
    for(let style=0;style<6;style++){
      const run=observe(d,area,style)
      if(process.env.TRACE)console.log(JSON.stringify(run))
      maxChain=Math.max(maxChain,run.chain)
      run.moves.forEach((names,i)=>names.forEach(n=>seen[i].add(n)))
      if(run.won)for(const e of run.paid){
        if(e.evaded&&e.returnDamage>0&&e.unguardedDamage>0&&!proof[e.name])
          proof[e.name]={...e,style,wonSeconds:run.seconds,hp:run.hp}
      }
      if(proof.burst&&proof.zenith&&seen.every(set=>set.size)&&maxChain)break
    }
    const {masks,result}=record(d,area)
    const replay={dt:34,frames:masks.length,style:result.style,remainingHp:result.hp,
      attacks:result.paid.filter(e=>e.recovered).map(e=>[e.name,e.frame,e.releaseFrame,e.endFrame])}
    const summary={rival:roster[area],normalLinks:maxChain,moves:seen.map(set=>[...set]),proof,replay}
    report.push(summary)
    if(!process.argv.includes('--json'))console.log(JSON.stringify(summary))
    assert(seen.every(set=>set.size)&&maxChain&&proof.burst&&proof.zenith,JSON.stringify(summary))
  }
  if(process.argv.includes('--json'))console.log(JSON.stringify(report,null,2))
}
module.exports={observe,analyze,patient,record}
if(require.main===module)suite()
