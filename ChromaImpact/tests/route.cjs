// Compile the real fixed-tick model without graphics. Only ordinary inputs
// are recorded, so a fresh aster-sim instance can reproduce the whole trip.
'use strict'
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path')
const {solver}=require('./quests.cjs')
process.chdir(path.resolve(__dirname,'..'))
fs.mkdirSync('build',{recursive:true})
const sdk=process.env.ASTER_WASI_SDK||'../../aster-sdk/build/windows-downloads/wasi-sdk-app'
const cc=path.join(sdk,'bin',process.platform==='win32'?'clang.exe':'clang')
const sources=['city','fight','game','duel','campaign','script','mission','blade','trials','film']
const wasm=require('node:child_process').execFileSync(cc,[
  '--target=wasm32-unknown-unknown','-DIMPACT_LOGIC_ONLY','-mbulk-memory','-O3','-ffreestanding',
  '-nostdlib','-Wl,--no-entry','-Wl,--allow-undefined','-Wl,--export-all',
  '-I../../aster-sdk/include','-I../../aster-sdk/lib/aster','tests/driver.c',
  ...sources.map(name=>'src/'+name+'.c'),'-o','-'
])
const d=new WebAssembly.Instance(new WebAssembly.Module(wasm),{env:{aster_app_exit(){throw Error('exit')}}}).exports
const now=()=>new Int32Array(d.memory.buffer,d.inspect(),176).slice()
const checkpoint=()=>new Int32Array(d.memory.buffer,d.checkpointAddress(),d.checkpointBytes()/4).slice()
let frame=0,events=[],marks={},hold=new Set(),rate=34
const TITLE=0,ARENA=3,DRAFT=7,VICTORY=8,LOST=9,ENDING=10,FORK=15,SHOP=16,CHRONICLE=17,CHALLENGE=21
const LEFT=30,RIGHT=32,JUMP=57,HIT=36,DODGE=37,SPECIAL=38,TECH=22,ZENITH=23
function press(code,pressed){
  if(pressed===hold.has(code))return
  if(pressed)hold.add(code);else hold.delete(code)
  events.push({type:'key',code,pressed,frame})
  d.input(code,pressed?1:0)
}
function tap(x,y){
  d.tap(x,y)
  for(const action of [1,3])events.push({type:'touch',action,x,y,frame})
}
function tick(){d.update(frame?rate:0);frame++}
function mark(id){if(!(id in marks))marks[id]=frame-1}
function setup(){frame=0;events=[];marks={};hold.clear();d.init()}
function release(){for(const key of hold)press(key,false)}
function pulse(code){press(code,true);press(code,false)}
function steer(dx,tolerance){
  press(LEFT,dx< -tolerance)
  press(RIGHT,dx>tolerance)
  return Math.abs(dx)<=tolerance
}
function tagOf(s){return s[2]+'-'+(s[3]===3?'road':s[58])}

function walk(tag,a){
  release()
  const solve=solver()
  let dialogue=0,seenMachine=false
  for(let i=0;i<3600;i++){
    const s=now()
    const area=s[2],room=s[3],x=s[5],leg=s[58]
    const [free,notes,spoken,crate,talk,gate,local,age,album]=s.slice(38,47)
    if(s[0]!==ARENA||!free||tag!==tagOf(s)){
      release()
      assert(a.doors.has(tag),'door was skipped '+tag)
      return
    }
    if(i===5)mark('street-'+tag)
    if(gate){
      release()
      if(gate>=12)mark('passing-'+tag)
    }else if(talk){
      release()
      mark('dialogue-'+area+'-'+s[109]+'-'+talk)
      if(++dialogue>=9){dialogue=0;pulse(HIT)}
    }else if(room===3&&s[96]){
      const q=s.slice(96,110),state=solve(area,q)
      if(q[1]>=20)mark('quest-'+area+'-'+q[0])
      if(q[1]>=100)mark('quest-live-'+area+'-'+q[0])
      press(LEFT,state.left);press(RIGHT,state.right);press(JUMP,state.jump)
      for(const key of state.pulse)pulse(key)
    }else if(room===3&&!s[61]){
      const index=notes===0?0:notes===1?1:2
      const npc=!spoken||notes===7
      const target=!spoken?170:notes===7?1188:440+306*index
      if(steer(target-x,12)){
        assert.equal(local,npc?2:4+index,'wrong interaction '+s)
        mark(npc?(spoken?'turn-in-':'resident-')+area:'item-'+area+'-'+index)
        pulse(HIT)
      }
    }else if(room===1&&leg===2&&area===0&&!seenMachine){
      // Stable branch point for the separate eight-note cabinet replay.
      if(steer(266-x,10)){
        assert.equal(local,7)
        seenMachine=true
        mark('cabinet-0')
      }
    }else if(room!==2&&room!==3&&!crate){
      if(steer(s[68]-x,18)){
        assert.equal(local,1,'supply chest '+tag)
        mark('supply-'+tag);pulse(HIT)
      }
    }else{
      if(room===3)assert(spoken&&notes===7&&s[61]&&(album&1<<area),'incomplete task '+area)
      if(steer((room===3?1350:776)-x,15)&&local===3&&age>12){
        mark('exit-'+tag)
        a.doors.add(tag)
        pulse(HIT)
      }
    }
    tick()
    if(!crate&&now()[41]&&room!==3)a.supplies.add(tag)
    if(room===3){
      const t=now()
      if(!spoken&&t[40])a.spoken.add(area)
      if(t[39]!==notes){
        const index=notes===0?0:notes===1?1:2
        a.items.add(area+'-'+index)
        mark('collected-'+area+'-'+index)
      }
      if(t[46]!==album)mark('album-'+area)
    }
  }
  throw Error('street timeout '+tag+' '+now())
}

// Each purchase is selected from the three offers actually shown, respecting
// the budget. A healing item may be purchased twice; gear is never duplicated.
function shop(s){
  const prices=[0,1,2].map(i=>d.price(i))
  const ranking=[8,7,4,6,3,5,s[34]<72?16:1,15,9,10,13,12]
  let pick=-1,value=0
  for(let i=0;i<3;i++){
    const n=ranking[d.stock(i)]
    if(n>value&&prices[i]<=s[59]){pick=i;value=n}
  }
  tap(240,pick<0?430:142+93*pick)
  assert.equal(now()[0],ARENA,'shop did not advance')
  if(pick>=0)assert.equal(now()[59],s[59]-prices[pick])
  return pick>=0
}

function fight(s,spin,retries,skill) {
  const [, ,area,room,hp,x,z,act,time,cd,counter,meter,,,,,,dx,danger,end,stop,cut]=s
  const objective=s[72],seal=s[76],noGuards=s[95]>=s[82]
  if(!hp||end){release();return}
  if(noGuards&&seal>0){
    press(TECH,false);press(DODGE,false);press(SPECIAL,false);press(ZENITH,false);press(JUMP,false)
    const close=steer(seal-x,23)
    press(HIT,!!(close&&(objective===3||objective===6)&&spin%5===0))
    if(close)mark('target-'+tagOf(s))
    return
  }
  if(!skill){press(HIT,spin%6===0);return}
  if(stop||cut){release();return}
  const gap=Math.abs(dx),safe=act!==12&&act!==13
  const train=room===2&&area===2&&s[23]===1&&s[25]-s[24]<=14
  const signalDash=train&&s[48]&&((s[49]+s[62])&1)
  const jump=train&&!signalDash&&z===0&&safe
  const rush=!!(safe&&!cd&&!counter&&!jump&&(danger||signalDash))
  // Keep a full stock for the first major fight in a district. Otherwise
  // spend one bar at a time. The replay contains only normal keyboard events.
  const saveCharge=room!==2&&s[58]<2&&hp>=65&&meter<300
  const fire=!!(safe&&!rush&&!jump&&!saveCharge&&meter>=100&&gap<=240)
  const tech=!!(safe&&!counter&&!s[87]&&!jump&&!rush&&!fire&&gap<=180&&spin%3===0)
  steer(dx,100-retries*5)
  press(DODGE,rush);press(SPECIAL,fire&&meter<300);press(ZENITH,fire&&meter===300)
  press(TECH,tech);press(JUMP,jump)
  press(HIT,!jump&&!rush&&!fire&&!tech&&(spin%(retries%2?5:6)===0||counter>15&&spin%2===0))
}
function drive(skill=1,{stopAt=-1,verbose=false,flipRoute=0,skipFilms=false,suspendAt}={}){
  const totals=[]
  const challenges=new Set(),roster=now()[172],choice=now()[164]
  let last='',wait=0,spin=0,retries=0,bought=0,peak=0,dodges=0
  const a={doors:new Set(),spoken:new Set(),items:new Set(),shops:new Set(),routes:new Set(),
    supplies:new Set(),objectives:new Set(),films:new Set(),skipped:new Set(),supers:new Set()}
  for(let i=0;i<120000;i++){
    const s=now(),tag=tagOf(s)
    const [sc,age,area,room,hp,x,y,act,time,cd,counter,meter,combo,best,perfect,hurt,ms,dx,danger,end,stop,cut,life,ea,et,span,broken,slow,total,step,score,cleared]=s
    if(suspendAt&&suspendAt(s)){release();return {suspended:true}}
    assert.equal(s[172],roster,'ordinary progression must not recruit anyone')
    assert.equal(s[164],choice,'story changed the selected hero')
    assert(x>=0&&x<=1440&&y>=0&&y<360,'world coordinates '+s)
    assert(meter>=0&&meter<=300,'meter '+meter)
    peak=Math.max(peak,best);dodges=Math.max(dodges,perfect)
    if(sc===ARENA){
      assert.equal(s[57],choice,'fighter changed during campaign')
      if(s[38]){walk(tag,a);continue}
      if(last!==tag){
        if(last)totals.push([last,wait])
        last=tag;wait=0;spin=0;retries=0;mark('stage-'+tag)
        if(room!==2)a.objectives.add(s[72])
        if(verbose)console.log('leg',tag,'hp',hp,'objective',s[72],'enemies',s[82],'frame',frame)
      }
      wait=ms
      if(ms>200&&ms<360)mark('battle-'+tag)
      if(s[85]&&s[84]<24&&s[84]>0)mark('hazard-'+area+'-'+s[72])
      if(s[72]&&s[76]&&Math.abs(s[76]-x)<142)mark('objective-'+tag)
      if(room===2){
        const phase=s[48]+1,move=s[47]
        if(phase===2)mark('phase-2-'+area)
        if(ea===1&&et>span/2)mark('windup-'+area+'-p'+phase+'-'+move)
        if(ea===2&&et>=4)mark('swing-'+area+'-p'+phase+'-'+move)
        if(broken>30)mark('break-'+area)
      }
      if(cut>5)mark('burst-'+area)
      if(s[167]){
        a.supers.add(tag+'-'+s[115])
        if(cut>0&&cut<=54)mark('zenith-intro-'+area)
        if(!cut&&time>=12)mark('zenith-'+area)
      }
      if(act>=15&&time>=4)mark('skill-'+area+'-'+act)
      if(combo>=7)mark('combo-'+area)
      if(counter>0)mark('evade-'+area)
      if(act===5)mark('air-'+area)
      if(end)mark('ko-'+tag)
      if(spin>=3600)throw Error('Stuck in fight '+tag+' state '+s)
      fight(s,spin++,retries,skill)
    }else{
      release()
      if(sc===CHRONICLE&&s[160]){
        const id=s[63]-100,key=area+'-'+id
        assert([0,3,5].includes(id),'unexpected cinematic '+key)
        if(skipFilms){
          if(age>=175){
            tap(440,28)
            assert.notEqual(now()[0],CHRONICLE,'skip did not advance '+key)
            a.skipped.add(key)
          }
        }else{
          for(const ms of [400,1800,3100])if(s[161]>=ms)mark('film-'+key+'-'+ms)
          a.films.add(key)
        }
      }else if(age>=175){
        if(sc===TITLE){mark('opening');tap(239,349)}
        else if(sc===CHRONICLE){
          const id=s[63]-100
          if([0,3,5].includes(id)){
            assert(a.films.has(area+'-'+id))
            assert(s[161]>=d.film_length(),'cutscene ended prematurely')
          }
          mark('story-'+area+'-'+id+'-'+s[64])
          if(id===5||area===0||s[64]===0)tap(240,388)
          else tap(440,28)
        }else if(sc===FORK){
          mark('fork-'+area)
          const selected=(area%2)^flipRoute
          tap(240,selected?370:248)
          assert.equal(now()[62],selected,'route')
          a.routes.add(area)
        }else if(sc===SHOP){
          const stop=area+'-'+s[58]
          mark('shop-'+stop)
          if(shop(s))bought++
          a.shops.add(stop)
        }else if(sc===DRAFT){
          mark('draft-'+area)
          const options=[0,1,2].map(i=>1+(area+i)%5)
          const take=(hp<76?[4,5,2,1,3]:[5,2,4,1,3]).find(id=>options.includes(id))
          tap(225,148+112*options.indexOf(take))
        }else if(sc===CHALLENGE){
          assert(area<4&&!(roster&(1<<area)),'unexpected offer in district '+area)
          assert(!challenges.has(area),'duplicate offer for district '+area)
          challenges.add(area)
          mark('challenge-'+area)
          tap(80,428)
          const next=now()
          assert.equal(next[0],VICTORY,'deferring the duel should return to results')
          assert.equal(next[171],0,'a completed district must not retain its checkpoint')
          assert.equal(next[172],roster,'deferred duel unlocked a fighter')
        }else if(sc===VICTORY&&area!==stopAt){
          assert.equal(s[171],0)
          mark('result-'+area)
          tap(301,419)
        }else if(sc===LOST&&skill&&retries<3){
          mark('retry-'+tag)
          retries++;spin=0;tap(350,430)
          if(verbose)console.log('retry',tag,retries)
        }else if(sc===LOST||sc===ENDING||sc===VICTORY){
          mark(sc===ENDING?'end':sc===VICTORY?'result-'+area:'loss')
          totals.push([last,wait])
          return {won:sc!==LOST,area,room,hp,total,combo,peak,perfect:dodges,score,totals,cleared,
            album:s[46],allies:s[65],paths:s[66],finished:s[67],shops:a.shops.size,
            purchases:bought,routes:a.routes.size,doors:a.doors.size,residents:a.spoken.size,items:a.items.size,
            supplies:a.supplies.size,objectives:a.objectives.size,films:a.films.size,
            skipped:a.skipped.size,supers:a.supers.size,trials:s[162],encore:s[163],pace:s[166],
            challenges:[...challenges],roster:s[172],active:s[171]}
        }else throw Error('Unexpected scene '+s)
      }
    }
    tick()
  }
  throw Error('timeout '+now())
}
if(require.main===module){
  setup()
  assert.deepEqual([...now().slice(162,165)],[0,0,0],'fresh REI route only')
  const result=drive(1,{verbose:process.argv.includes('--verbose')})
  console.log(result)
  assert(result.won&&result.cleared===6&&result.perfect>0)
  assert.equal(result.totals.length,36)
  assert.deepEqual([result.album,result.allies,result.finished],[63,63,63])
  assert.deepEqual([result.doors,result.residents,result.items],[42,6,18])
  assert.deepEqual([result.routes,result.paths,result.shops],[6,0x999,12])
  assert.deepEqual([result.supplies,result.objectives],[30,7])
  assert.deepEqual([result.films,result.skipped,result.trials,result.encore,result.pace],[13,0,0,63,70])
  assert.deepEqual(result.challenges,[0,1,2,3])
  assert.deepEqual([result.roster,result.active],[0,0])
  assert.equal(Object.keys(marks).filter(k=>k.startsWith('challenge-')).length,4)
  assert.equal(Object.keys(marks).filter(k=>k.startsWith('film-')).length,39)
  assert(result.supers>0,'never spent a full 300 energy')
  assert(result.purchases>0)
  fs.writeFileSync('build/story.json',JSON.stringify({version:1,frames:frame,events,step_ms:rate,seed:1}))
  fs.writeFileSync('build/marks.json',JSON.stringify(marks))
  console.log(frame,'frames',events.length,'events',Object.keys(marks).length,'marks')
}
module.exports={now,d,press,tap,tick,setup,drive,pulse,release,mark,checkpoint}
