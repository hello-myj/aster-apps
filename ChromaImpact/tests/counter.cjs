// Compile to stdout. No packages, generated files or persistent profile.
'use strict'
const assert=require('node:assert/strict')
const path=require('node:path'),cp=require('node:child_process')
const root=path.resolve(__dirname,'..')
const sdk=process.env.ASTER_WASI_SDK||'../../aster-sdk/build/windows-downloads/wasi-sdk-app'
function controller(){
  const cc=path.join(sdk,'bin',process.platform==='win32'?'clang.exe':'clang')
  const bytes=cp.execFileSync(cc,['--target=wasm32-unknown-unknown','-DIMPACT_LOGIC_ONLY','-mbulk-memory','-O3',
    '-ffreestanding','-nostdlib','-Wl,--no-entry','-Wl,--allow-undefined','-Wl,--export-all',
    '-I../../aster-sdk/include','-I../../aster-sdk/lib/aster','tests/counter.c',
    'src/fight.c','src/mission.c','src/duel.c','src/blade.c','-o','-'],{cwd:root})
  return new WebAssembly.Instance(new WebAssembly.Module(bytes),{env:{}}).exports
}
const J=4,K=8,JUMP=16,L=32,U=64
const tiers=['normal','tech','burst','zenith']
const moves=['hook','stomp','fly','pulse','rush','mark','hail','sweep','crash','slide','leap','spell','ram']
const signalCount=25
const walk=(x,r)=>Math.abs(x)<=r?0:x<0?1:2
// Answer the paid attacks with movement rather than overriding the rival
// with L. Hold the return attack until the opposing swing has actually begun.
function defend(s,a,frame,style){
  const [act,t,duration,move,,mark]=a
  const dx=s[34],go=walk(dx,47),left=duration-t
  if(move===6){
    const side=mark<112?1:mark>752?-1:mark<a[6]?1:-1
    return walk(mark+side*63-s[0],7)
  }
  if(move===3){
    if(act===1&&left<=5&&!s[7]&&!s[1])return U
    if(act===2&&s[3]!==15&&a[20]&&Math.abs(a[21])<82&&!s[5])return go|K
    return go
  }
  if(act===1){
    if(left<=4+style%3&&!s[5])return go|K
    if(move===10||move===12)return 0
    return go
  }
  if(t>=10&&s[6]&&Math.abs(dx)<173)return go|(frame%2?J:0)
  if(!a[12]&&!s[5]&&Math.abs(dx)<131)return go|K
  return go
}
// With two gunners, rushing forward points Hina's retreating U away from
// the target. Stay in normal shot range and use stationary U after a volley.
function shootout(s,a,frame,tap){
  const [act,t,duration,move,,mark]=a
  const dx=s[34],dist=Math.abs(dx),go=walk(dx,229),left=duration-t
  if(s[6]>8&&dist<350)return frame%2?J:0
  if(s[8]>=100&&dist<330)return L
  if(act===1){
    if(move===6&&left>8){
      const off=s[0]-mark
      if(Math.abs(off)<40)return off>0?2:1
      if(Math.abs(off)<90)return 0
    }
    if((move===9||move===7||move===3)&&left<=8&&!s[1])return go|JUMP
    if(left<=6&&!s[5]&&dist<255)return go|K
    return go
  }
  if(s[35]&&!s[5])return go|K
  if(act===2)return go
  if(!s[7]&&dist<300)return U
  return go|tap
}
function choose(s,a,frame,level,style=0){
  if(!s[2]||s[18]||s[19]||s[20]||s[3]===12||s[3]===13)return 0
  const [act,t,duration,move,dir,mark]=a
  const dx=s[34],dist=Math.abs(dx),go=walk(dx,61)
  const tap=frame%(4+style)===0?J:0
  if(!level)return go|tap
  if(a[24]===4&&s[31]===4&&!(a[9]===3&&(act===1||act===2)))return shootout(s,a,frame,tap)
  if(a[9]>=2&&(act===1||act===2))return defend(s,a,frame,style)
  const left=duration-t,low=[1,7,9].includes(move)
  if(s[6]>10&&dist<230)return go|(frame%2?J:0)
  if(act===1){
    if(move===6&&left>9){
      const off=s[0]-mark
      if(Math.abs(off)<40)return walk(off>0?1:-1,0)
      if(Math.abs(off)<90)return 0
    }
    if((low||move===3)&&!s[1]&&left<=9&&left>=5)return go|JUMP
    if(left<=7&&!s[5]&&dist<270)return go|K
    return go
  }
  if(s[8]>=100&&dist<206&&act!==2)return go|L
  if((act===3||act===4)&&dist<175&&!s[7])return go|U
  if(s[35]&&!s[5])return go|K
  return go|tap
}
function play(d,area,hero,level,pace=0,style=0,hard=0,onframe,policy=choose,dt=34){
  d.invite(area,hero,pace,hard)
  let signatures=0,phase=0,last='',acts=0,chains=0
  const tells=[0,0,0,0],releases=[0,0,0,0]
  let highest=0,basicLinks=0,previousTime=0
  for(let frame=0;frame*dt<102000;frame++){
    const s=new Int32Array(d.memory.buffer,d.observe(),41)
    const a=new Int32Array(d.memory.buffer,d.signals(),signalCount)
    if(!frame)assert.deepEqual([s[2],s[8],s[31]],[120,0,area+1])
    assert(s[0]>=0&&s[0]<=864&&a[6]>=0&&a[6]<=864)
    assert(s[1]>=0&&a[7]>=0&&s[1]<320&&a[7]<320)
    assert(s[2]>=0&&s[2]<=120&&s[38]>=0&&s[38]<=s[39])
    assert(s[8]>=0&&s[8]<=300&&a[8]>=0&&a[8]<=300,'invalid energy')
    assert(a[0]>=0&&a[0]<=5&&tiers[a[9]]&&moves[a[3]],'invalid rival state: '+a.join(','))
    assert.equal(s[40],1)
    highest=Math.max(highest,a[8])
    const desc=[a[0],a[3],a[9],a[10]].join(',')
    if(desc!==last||a[1]<previousTime){
      if(a[0]===1&&a[9]&&!a[10])signatures++
      if(a[0]===1&&a[10])chains++
      if(a[0]===1)tells[a[9]]++
      if(a[0]===2){
        releases[a[9]]++
        if(a[10]&&!a[9])basicLinks++
      }
      last=desc
      if(process.env.TRACE)console.log(frame,s[2],s[38],s[34],s[8],s[23],s[3],desc,a[8],tiers[a[9]],moves[a[3]],a[2])
    }
    previousTime=a[1]
    phase=Math.max(phase,s[32])
    if(s[37])return {won:s[37]===1,area,hero,level,pace,style,hard,seconds:s[16]/1000,
      hp:s[2],remaining:s[38],perfect:s[23],hits:s[24],signatures,phase,chains,acts,
      tells,releases,highest,basicLinks}
    const input=policy(s,a,frame,level,style)
    assert(Number.isInteger(input)&&input>=0&&input<=255,'invalid key mask')
    if(onframe)onframe(s.slice(),frame,input,a.slice())
    acts|=input
    d.tick(input,dt)
  }
  throw Error('Stalled invitation '+JSON.stringify({area,hero,level,style}))
}
function suite(){
  const d=controller(),all=process.argv.includes('--all')
  let cleared=0,total=0,won=0
  for(const area of [0,1,2,3]){
    const basic=play(d,area,0,0),skilled=play(d,area,0,1)
    const coverage=tiers.map(()=>0)
    let fights=0
    console.log('rival',area,'walk + J left',basic.remaining,'HP, REI win',skilled.seconds,
      's, perfect dodges',skilled.perfect,'signature strings',skilled.signatures)
    assert(skilled.won&&skilled.phase&&skilled.signatures&&skilled.perfect)
    assert((skilled.acts&(J|K|U|L))===(J|K|U|L),'missing skill inputs')
    for(const hero of all?[0,1,2,3,4]:[0])for(const pace of all?[0,1,2]:[0])
    for(const hard of all?[0,1]:[0]){
      let wins=0
      for(let style=0;style<4;style++){
        const basic=play(d,area,hero,0,pace,style,hard)
        assert(!basic.won&&basic.hp===0,JSON.stringify(basic))
        const skilled=play(d,area,hero,1,pace,style,hard)
        if(skilled.won){++wins;++won}
        skilled.releases.forEach((count,i)=>{if(count)coverage[i]++})
        ++fights
        ++total
      }
      assert(wins,JSON.stringify({area,hero,pace,hard}))
      ++cleared
    }
    console.log('rival',area,'fights with each released move type',
      tiers.map((name,i)=>name+'='+coverage[i]+'/'+fights).join(' '))
  }
  console.log('Cleared',cleared,'matchups. Walk + J wins 0/'+total+', mixed inputs '+won+'/'+total)
}
module.exports={controller,play,choose,tiers,moves,signalCount}
if(require.main===module)suite()
