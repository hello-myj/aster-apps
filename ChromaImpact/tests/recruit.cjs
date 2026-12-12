// Integration test for the release package. Only initial story checkpoints
// are seeded; every duel result, button action and later save is from the
// actual .ast. The combat drivers produce key masks, never host state.
'use strict'
const assert=require('node:assert/strict')
const fs=require('node:fs'),path=require('node:path')
const {createHash}=require('node:crypto')
const {crc32}=require('node:zlib')
const sim=require('../tools/sim-root.cjs')
const {Host}=sim('host'),{MemoryFS}=sim('memory-fs'),{loadPackage}=sim('package')
const counter=require('./counter.cjs'),trials=require('./trial-fights.cjs')
process.chdir(path.resolve(__dirname,'..'))
const pkg=loadPackage(process.argv.slice(2).find(arg=>!arg.startsWith('--'))||'dist/riscv/osptek-p4/aster.chromaimpact.ast')
assert.equal(pkg.manifest.id,'aster.chromaimpact')
assert.match(pkg.manifest.version,/^1\.4\.\d+$/)
const version=pkg.manifest.version.replaceAll('.','')
const out='build/recruit-'+version+'/'
fs.mkdirSync(out,{recursive:true})
const hash=data=>createHash('sha256').update(data).digest('hex')
const report={version:pkg.manifest.version,abi:sim('sdk-compat.json').abi,
  wasm:hash(pkg.wasm),duels:[],sessions:[],captures:{},switches:[]}
const dt=34,keys=[30,32,36,37,57,38,22,23]
const driver=process.argv.includes('--preview')?null:counter.controller()

// 1.4's little-endian profile puts roster after Run; options and the CRC
// retain their offsets from the end of the record.
const fields={magic:0,serial:1,cleared:2,high:3,rank:15,active:32,d:33,room:34,mode:35,
  hard:36,hp:37,meter:38,mod:39,total:40,best:41,score:42,perfect:43,seconds:44,hurt:46,
  fighter:47,freewalk:48,where:49,favor:54,
  path:55,leg:68,coins:69,kit:70,goods:71,phase:73,side:74,stash:75,roster:77,
  pace:78,album:79,choice:80,allies:82,paths:83,clear120:84,trials:85,encore:86,crc:87}
function write(data,updates){
  for(const [name,n] of Object.entries(updates)){
    assert(name in fields,name)
    data.writeUInt32LE(n,fields[name]*4)
  }
  data.writeUInt32LE(crc32(data.subarray(0,-4)),data.length-4)
  return data
}
function read(data){
  assert(data,'missing save')
  assert.equal(data.length,352)
  const s={}
  for(const [name,index] of Object.entries(fields))s[name]=data.readUInt32LE(index*4)
  assert.equal(s.magic,0x43520107)
  assert.equal(s.crc,crc32(data.subarray(0,-4)),'bad CRC')
  return s
}
function expect(data,values){
  const got=read(data)
  for(const [key,value] of Object.entries(values))assert.equal(got[key],value,key+' in save '+got.serial)
  return got
}
function permanent(data){
  // Keep every record and preference except the selected fighter.
  return Buffer.concat([data.subarray(8,32*4),data.subarray(77*4,80*4),data.subarray(81*4,-4)])
}
function runBytes(data){return data.subarray(33*4,77*4)}
let host,memory,clock,encode,held,seed,effects,replay
function slots(){
  return [...memory.nodes].filter(([name,node])=>name.endsWith('.sav')&&node.data.length>=8)
    .map(([,node])=>Buffer.from(node.data))
    .sort((a,b)=>b.readUInt32LE(4)-a.readUInt32LE(4))
}
function save(){const file=slots()[0];read(file);return file}
function tick(n=1){for(let i=0;i<n;i++){host.tick();if(replay)replay.frame(encode);clock+=dt}}
function tap(x,y,n=6){
  for(const action of [1,3])host.input({type:'touch',slot:0,action,x,y})
  tick(n)
}
function buttons(mask){
  for(let i=0;i<keys.length;i++)if((mask^held)&(1<<i))
    host.input({type:'key',code:keys[i],pressed:!!(mask&(1<<i))})
  held=mask
}
function snap(name){
  const data=encode('image/png')
  fs.writeFileSync(out+name+'.png',data)
  return report.captures[name]=hash(data)
}
function crop(x,y,w,h){
  return Buffer.from(host.screen.getContext('2d').getImageData(x,y,w,h).data)
}
function status(){return hash(crop(198,0,65,44))}
function boot(profile){
  if(profile!==undefined)memory=new MemoryFS()
  clock=held=0
  effects=[]
  const loaded=new Map()
  host=new Host(pkg,{memoryStorage:memory,width:480,height:480,clock:()=>clock,catalog:[pkg],
    maxTouchPoints:5,deviceProfile:{board:'osptek-p4-st7102'},send:m=>{
      if(m.type!=='audio')return
      if(replay)replay.sound(m)
      if(m.op==='effect-load'){
        for(const k of ['sfx_defeat','sfx_victory'])if(pkg.assets.get('res/audio/'+k+'.wav')?.equals(m.data))
          loaded.set(m.handle,k)
      }
      if(m.op==='effect-unload')loaded.delete(m.handle)
      if(m.op==='effect')effects.push(loaded.get(m.handle))
    }})
  if(profile){
    const entry=read(profile)
    const name=entry.serial%2?'night-b.sav':'night-a.sav'
    memory.writeFileSync(path.join(host.root,'data',name),profile)
  }
  encode=host.screen.toBuffer.bind(host.screen)
  host.screen.toBuffer=()=>null // Preserve rendering. Serialize selected frames only.
  host.start();tick(7)
  if(profile)assert.deepEqual(save(),profile,'boot altered the checkpoint')
}
function stop(){
  const d=host.diagnostics()
  assert(!d.trap);assert((d.handles.effect||0)<=4)
  report.sessions.push({frames:d.frame,presents:d.presents,peak:d.guestPeakBytes,trap:d.trap})
  host.stop();host=null
}
function reboot(){stop();boot()}
function profile(updates){return write(Buffer.from(seed),updates)}
function crew(k){tap(65,265);tap(48+96*k,172)}
function opening(){
  boot(null)
  assert.equal(slots().length,0)
  tap(241,345)
  seed=save()
  expect(seed,{active:1,d:0,mode:0,fighter:0,roster:0,trials:0,phase:100})
  stop()
}
function clearProfile(d){
  const done=(2<<d)-1
  // Deliberately carry low life, a nearly full meter and gear. The duel
  // must start from its own unmodified baseline, including on a retry.
  const data=profile({cleared:d+1,d,room:2,leg:5,mod:3,hp:38,meter:287,
    kit:0x3ff,total:124,best:16,score:16834,perfect:5,seconds:211,hurt:82,
    phase:104,clear120:done,encore:done,album:done,
    roster:(1<<d)-1,trials:0})
  data.writeUInt32LE(16834,(fields.high+d)*4)
  data.writeUInt32LE(2,(fields.rank+d)*4)
  return write(data,{})
}
function verifyStartHud(meter=0){
  // These bars come from the desktop's real canvas, not the controller.
  const hp=crop(11,22,170,1)
  for(let x=0;x<170;x++){
    if(x%34<2&&x>=34)continue
    assert(hp[4*x+1]>200&&hp[4*x+2]>200,'expected 120 HP')
  }
  for(let cell=0;cell<3;cell++){
    const segment=crop(11+58*cell,35,54,1)
    let lit=0
    for(let i=0;i<54;i++)if(Math.max(...segment.subarray(i*4,i*4+3))>160)lit++
    assert.equal(lit,Math.floor(54*Math.min(1,Math.max(0,meter/100-cell))),'unexpected inherited energy/gear')
  }
}
function plan(area,ordinary=false){
  for(let style=0;style<6;style++){
    const masks=[],capture=(s,frame,mask)=>{
      if(!frame)assert.deepEqual([s[2],s[8],s[40]],[120,ordinary?35:0,1])
      masks.push(mask)
    }
    const result=ordinary?trials.run(driver,area,2,0,0,style,dt,capture)
                         :counter.play(driver,area,0,1,0,style,0,capture)
    if(result.won)return {masks,result}
  }
  throw Error('No winning key sequence for district '+area)
}
function play(name,{masks,result},ordinary=false){
  assert(masks.length>0)
  for(let i=0;i<masks.length;i++){
    buttons(masks[i]);tick()
    if(!i)verifyStartHud(ordinary?35:0)
    if(i===0||i===Math.floor(masks.length/2))snap(name+'-combat-'+i)
  }
  buttons(0);tick(7)
  snap(name+'-prize')
  console.log(name,masks.length,'key frames, simulated',masks.length*dt,'ms')
  return {...result,frames:masks.length}
}
// Finish only the last ordinary trial to prove that the third badge no
// longer recruits a fighter. The two existing badges are fixture data.
function badgesOnly(){
  const staged=profile({trials:3,phase:0})
  boot(staged)
  tap(175,264);tap(230,354);snap('normal-board')
  tap(245,430);snap('normal-brief')
  tap(244,425,0)
  const route=plan(0,true)
  play('normal',route,true)
  const granted=save()
  expect(granted,{trials:7,roster:0,active:1,choice:0,fighter:0})
  assert.deepEqual(runBytes(granted),runBytes(staged),'badge replaced campaign')
  report.trial=route.result
  tap(320,417)
  assert.deepEqual(save(),granted,'ordinary prize equipped a recruit')
  reboot()
  crew(1)
  snap('badges-only')
  tap(300,426);tap(342,420)
  assert.deepEqual(save(),granted,'badges bypassed the district gate')
  stop()
}

function duel(area){
  const initial=clearProfile(area), before=read(initial), name='duel-'+area
  const route=plan(area)
  boot(initial)
  tap(240,343);snap(name+'-chapter')
  tap(431,26)
  const offered=snap(name+'-invitation')
  const cleared=save()
  let districtStats
  expect(cleared,{phase:0,active:0,roster:before.roster,trials:0,choice:0})
  // Defer the first duel; its invitation remains accessible on results.
  if(!area){
    tap(80,426)
    snap('deferred')
    districtStats=crop(46,314,392,20)
    assert.deepEqual(save(),cleared)
    tap(165,418)
    assert.equal(snap('reopened'),offered,'wrong invitation after deferring')
  }
  tap(340,425,0)
  if(!area){
    tick();verifyStartHud()
    tap(448,21)
    const paused=snap('paused')
    tick(7)
    assert.equal(snap('pause-hold'),paused,'pause advanced the duel')
    assert.deepEqual(save(),cleared,'pause wrote a borrowed duel into story')
    tap(242,145,0)
    // No movement or damage dealt. Wait for a real defeat before retry.
    for(let f=0;f<2500&&!effects.includes('sfx_defeat');f++)tick()
    assert(effects.includes('sfx_defeat'),'idle fighter did not lose')
    tick(7);snap('defeat')
    const lost=save()
    expect(lost,{active:0,roster:0,choice:0,trials:0})
    assert.deepEqual(runBytes(lost),runBytes(cleared),'loss replaced story')
    tap(334,420,0)
  }
  const result=play(name,route)
  const earned=save(),roster=before.roster|(1<<area)
  expect(earned,{roster,trials:0,active:0,choice:0,clear120:before.clear120,encore:before.encore,
    album:before.album,high:before.high,rank:before.rank})
  assert.deepEqual(earned.subarray(8,27*4),cleared.subarray(8,27*4),'changed clear count, highs or medals')
  assert.deepEqual(runBytes(earned),runBytes(cleared),'victory replaced story')
  tap(330,420);snap(name+'-victory')
  if(!area)assert(districtStats.equals(crop(46,314,392,20)),'duel replaced district hit stats')
  assert.deepEqual(save(),earned)
  // VICTORY's left button must return to the title, not the trial board.
  tap(48,418);crew(area+1);snap(name+'-joined')
  tap(300,426)
  expect(save(),{choice:area+1,roster,active:0})
  reboot()
  tap(65,265);tap(300,426)
  expect(save(),{choice:area+1,roster,trials:0})
  report.duels.push({...result,roster,story:hash(runBytes(earned))})
  stop()
}

function ongoing(overrides={}){
  return profile({active:1,cleared:2,high:32456,rank:3,roster:1,trials:0x3ffff,album:3,choice:0,
    allies:3,paths:9,clear120:3,encore:3,d:2,room:1,leg:3,hard:1,mode:0,phase:0,
    hp:47,meter:213,coins:18,score:7124,kit:257,goods:9,stash:6,path:1,favor:1,...overrides})
}
function crewInvite(){
  const third=ongoing({roster:0})
  boot(third)
  crew(1)
  const selected=hash(crop(0,60,480,315))
  tap(300,426);snap('crew-invite')
  tap(80,426)
  assert.equal(hash(crop(0,60,480,315)),selected,'defer must restore selected rival')
  assert.deepEqual(save(),third)
  tap(300,426);tap(340,425,0)
  play('crew',plan(0))
  const joined=save()
  expect(joined,{choice:0,roster:1,active:1,leg:3,trials:0x3ffff})
  assert.deepEqual(runBytes(joined),runBytes(third),'duel wrote over paused story')
  tap(330,420);snap('crew-return')
  tap(300,426)
  const confirmation=snap('crew-return-selected')
  tap(90,420)
  assert.notEqual(snap('crew-return-cancelled'),confirmation)
  assert.deepEqual(save(),joined,'winning or cancelling switched fighter without confirmation')
  stop()
}

function switched(previous,pick,caption){
  const old=read(previous)
  const before=hash(crop(0,0,480,480))
  tap(300,426);snap(caption+'-confirmation')
  assert.deepEqual(save(),previous,'selection persisted before confirmation')
  assert.notEqual(hash(crop(0,0,480,480)),before)
  tap(342,420)
  const current=save()
  expect(current,{active:1,serial:old.serial+1,d:2,mode:0,room:0,leg:0,hard:1,phase:0,
    hp:120,meter:25,coins:2,kit:0,goods:0,stash:0,score:0,choice:pick,fighter:pick,
    mod:0,where:0,path:0,freewalk:0,favor:0,side:0})
  assert.deepEqual(permanent(current),permanent(previous),'records or unlocks reset')
  report.switches.push({pick,serial:old.serial+1,recordHash:hash(permanent(current))})
  return current
}
function switching(){
  const original=ongoing()
  boot(original)
  tap(242,348);const stage34=status()
  snap('before-swap-3-4')
  reboot()
  tap(65,265)
  const selection=hash(crop(0,60,480,315))
  tap(144,170);tap(300,426);snap('switch-ask')
  tap(90,420)
  assert.equal(hash(crop(0,60,480,315)),selection,'cancel must reselect Rei')
  assert.deepEqual(save(),original,'cancel destroyed the old checkpoint')
  // A full card must keep the last good slot intact. Restrict this
  // MemoryFS instance to exactly the bytes already used by the old file.
  memory.limit=memory.usedBytes()
  tap(144,170);tap(300,426);tap(342,420);snap('switch-storage-full')
  assert.deepEqual(save(),original,'failed write destroyed the old checkpoint')
  memory.limit=Infinity
  reboot();tap(242,348)
  assert.equal(status(),stage34,'cancelled or failed switch must resume 3-4')
  reboot()
  // Saku is challenge-eligible, Shion/Hina are not. All three have full
  // ordinary badges, which convey no right to switch.
  for(const k of [2,3,4]){
    crew(k);tap(300,426);snap('locked-'+k)
    if(k===2)tap(80,426)
    else tap(342,420)
    assert.deepEqual(save(),original,'locked selection modified active campaign')
    reboot()
  }
  crew(1)
  const ryo=switched(original,1,'ryo')
  reboot();tap(246,345)
  verifyStartHud(25)
  const stage31=status(),ryoName=hash(crop(11,4,57,13))
  assert.notEqual(stage31,stage34)
  assert.deepEqual(save(),ryo)
  snap('resumed-ryo-3-1')
  tap(450,23);tap(239,416)
  assert.deepEqual(save(),ryo)
  crew(0)
  const rei=switched(ryo,0,'back-to-rei')
  reboot();tap(246,345)
  verifyStartHud(25)
  assert.equal(status(),stage31,'switching back restored the old encounter')
  assert.notEqual(hash(crop(11,4,57,13)),ryoName,'wrong fighter after reload')
  assert.deepEqual(save(),rei)
  snap('resumed-rei-3-1')
  stop()
  console.log('Cancel retained 3-4. Confirm and switch back each resumed 3-1.')
}

// A single continuous take with a pre-existing 3-4 checkpoint. The player
// still has to beat Ryo with real inputs before they can select him.
function record(){
  const route=plan(0)
  replay=require('./duel-record.cjs')(dt,out,'dist/Challenge'+version+'.mp4')
  boot(ongoing({roster:0,trials:0}))
  tap(242,348,36)
  const original=status()
  function fromArena(k){
    tap(450,23,15);tap(239,416,18)
    tap(65,265,13);tap(48+96*k,172,31)
  }
  fromArena(1)
  tap(300,426,64);tap(340,425,0)
  play('recorded',route)
  expect(save(),{roster:1,fighter:0,leg:3})
  tick(44);tap(330,420,26)
  function confirm(pick){
    tap(300,426,68);tap(342,420,19)
    expect(save(),{active:1,d:2,leg:0,fighter:pick,choice:pick,hp:120,meter:25})
    tap(246,345,38)
    assert.notEqual(status(),original)
  }
  confirm(1)
  const restart=status()
  fromArena(0);confirm(0)
  assert.equal(status(),restart)
  stop();replay.finish()
}
function rematches(){
  const prior=ongoing({roster:15})
  boot(prior)
  tap(65,265)
  for(let area=0;area<4;area++){
    tap(144+96*area,168)
    snap('rematch-'+area+'-crew')
    tap(175,428)
    snap('rematch-'+area+'-invite')
    tap(340,425,0)
    play('rematch-'+area,plan(area))
    assert.deepEqual(save(),prior,'rematch changed the active run')
    if(!area){
      tap(100,424,0)
      play('rematch-again',plan(area))
      assert.deepEqual(save(),prior,'immediate retry changed the active run')
    }
    tap(332,420)
  }
  assert.deepEqual(save(),prior)
  stop()
}
// Record only selected frames. Every input from the first frame up to the
// win is still delivered, so the AI builds and spends its own energy.
function showcase(){
  const {record:route}=require('./ai-duels.cjs')
  const clips=[]
  let n=0
  const recorder=require('./duel-record.cjs')(dt,out,'dist/Rivals'+version+'.mp4')
  // Keep one uninterrupted take of the duel score over the eight cuts.
  recorder.sound({op:'start',data:pkg.assets.get('res/audio/trials.mp3')})
  for(let area=0;area<4;area++){
    const {masks,result}=route(driver,area)
    boot(clearProfile(area))
    tap(240,343);tap(431,26)
    const bursts=['burst','zenith'].map(name=>result.paid.find(e=>e.name===name&&e.unguardedDamage&&e.evaded&&e.returnDamage))
    assert(bursts.every(Boolean))
    const sections=bursts.map((e,i)=>({area,...e,first:e.frame-(i?15:32),last:e.endFrame+23}))
    let keep=false
    replay={
      frame(encode){if(keep){recorder.frame(encode);n++}},
      sound(m){if(keep||['effect-load','effect-unload','effect-stop'].includes(m.op))recorder.sound(m)}
    }
    tap(340,425,0)
    for(let f=0;f<masks.length;f++){
      const clip=sections.find(c=>f>=c.first&&f<c.last)
      keep=!!clip
      if(clip&&clip.first===f){clip.start=n;clips.push(clip)}
      buttons(masks[f]);tick()
      if(!clip)continue
      const j=f-clip.releaseFrame
      if(f===clip.frame+5||[-9,-3,1,5,10,16,23,31,37].includes(j))
        snap('power-'+area+'-'+clip.name+'-'+j)
      clip.end=n
    }
    keep=false;buttons(0);tick(7)
    expect(save(),{roster:(2<<area)-1,active:0})
    stop();replay=null
    console.log('actual package',area,masks.length,'combat frames',n,'reel frames so far')
  }
  recorder.finish()
  fs.writeFileSync(out+'reel.json',JSON.stringify({...report,dt,frames:n,clips},null,2))
}
try{
  opening()
  if(process.argv.includes('--preview')){
    // Only the dedicated preview directory is eligible. Never replace an
    // existing profile, including rematch progress from an earlier session.
    const dest='build/desktop-rivals-141/osptek-p4/aster.chromaimpact/data'
    fs.mkdirSync(dest,{recursive:true})
    if(!['a','b'].some(k=>fs.existsSync(dest+'/night-'+k+'.sav'))){
      const preview=profile({serial:1,active:0,d:0,leg:0,phase:0,cleared:4,clear120:15,encore:15,roster:0})
      fs.writeFileSync(dest+'/night-b.sav',preview,{flag:'wx'})
    }
    return
  }
  if(process.argv.includes('--rivals')){showcase();return}
  if(process.argv.includes('--video')){record();return}
  switching()
  for(let j=0;j<4;j++)duel(j)
  crewInvite()
  badgesOnly()
  if(version!=='140')rematches()
  fs.writeFileSync(out+'report.json',JSON.stringify(report,null,2))
  console.log('Recruitment and switch checks passed:',report.duels.length,'boss invites,',
    report.sessions.length,'isolated launches,',report.sessions.reduce((n,s)=>n+s.frames,0),'frames.')
}catch(err){
  if(host&&encode){snap('failure');host.stop()}
  throw err
}
