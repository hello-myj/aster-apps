// Exercise real hit detection, enemy AI, movement and objectives with
// button inputs in a standalone WASM controller. No savedata or package I/O.
'use strict'
const assert=require('node:assert/strict')
const path=require('node:path'),cp=require('node:child_process')
const root=path.resolve(__dirname,'..')
const sdk=process.env.ASTER_WASI_SDK||'../../aster-sdk/build/windows-downloads/wasi-sdk-app'
function controller(){
  const cc=path.join(sdk,'bin',process.platform==='win32'?'clang.exe':'clang')
  const bytes=cp.execFileSync(cc,['--target=wasm32-unknown-unknown','-DIMPACT_LOGIC_ONLY','-mbulk-memory','-O3',
    '-ffreestanding','-nostdlib','-Wl,--no-entry','-Wl,--allow-undefined','-Wl,--export-all',
    '-I../../aster-sdk/include','-I../../aster-sdk/lib/aster','tests/trial-driver.c',
    'src/fight.c','src/mission.c','src/duel.c','src/blade.c','-o','-'],{cwd:root})
  return new WebAssembly.Instance(new WebAssembly.Module(bytes),{env:{}}).exports
}
const LEFT=1,RIGHT=2,J=4,DASH=8,JUMP=16,SPECIAL=32,TECH=64
const walk=(dx,eps)=>Math.abs(dx)<=eps?0:dx<0?LEFT:RIGHT
function choose(s,frame,attempt=0){
  const [x,z,hp,act,time,cd,ready,cool,meter,task,n,total,next,seal,kills,foes]=s
  if(!hp||s[18]||s[19]||s[20])return 0
  const locked=act===12||act===13
  const strike=frame%(attempt%2?5:6)===0?J:0
  const dx=seal-x
  if(kills>=foes&&n<total){
    if(task===7){
      const offset=(x-s[25])*s[27]
      if(s[28])return walk(420-x,15)
      if(next===2)return offset<102&&!z?JUMP:0
      return offset<71&&!cd?DASH:0
    }
    if(task===1)return strike
    const move=walk(dx,task===0?14:25)
    if(move)return move
    if(next===2)return !z?JUMP:0
    if(next===3)return cd?0:DASH
    if(next===4)return z>28?strike:!z?JUMP:0
    if(next===5&&!cool)return TECH
    return next?strike:0
  }
  const gap=s[34],danger=s[35],near=s[36]
  if(near>9000)return 0
  const move=walk(gap,93-attempt*6)
  if(locked)return 0
  if(danger&&!cd&&!ready)return move|DASH
  if(ready>13)return move|(frame%2?J:0)
  if(meter>=100&&near<184)return move|SPECIAL
  if(near<165&&!cool&&frame%3===0)return move|TECH
  return move|strike
}
function run(d,area,leg,hero,pace=0,attempt=0,rate=34,onframe){
  d.trial_test(area,leg,hero,pace)
  const state=()=>new Int32Array(d.memory.buffer,d.observe(),41).slice()
  let previous=0,roster=new Set()
  for(let frame=0;frame<4900;frame++){
    const s=state()
    assert.equal(s[9],3*area+leg,'missing TRIAL dispatch')
    assert(s[0]>=0&&s[0]<=864&&s[1]>=0&&s[1]<330,'invalid travel')
    if(leg===2){assert.equal(s[40],1);roster.add(s[31])}
    assert(s[10]>=previous&&s[10]<=s[11])
    previous=s[10]
    if(s[37]){
      if(s[37]===1){
        assert.equal(s[10],s[11]);assert.equal(s[14],s[15])
        if(leg===2)assert.equal(roster.size,area===5?5:1)
      }
      return {won:s[37]>0,area,leg,hero,pace,attempt,frame,ms:s[16],hp:s[2],peak:s[22],perfect:s[23],hits:s[24]}
    }
    const button=choose(s,frame,attempt)
    if(onframe)onframe(s,frame,button)
    d.tick(button,rate)
  }
  throw Error('trial stalled '+JSON.stringify({area,leg,hero,pace,attempt,state:[...state()]}))
}
function suite(){
  const d=controller(),all=process.argv.includes('--all')
  let passes=0,failed=[],retries=0
  for(const pace of all?[0,2]:[0]){
    for(let hero=0;hero<(all?5:1);hero++){
      for(let a=0;a<6;a++)for(let j=0;j<3;j++){
        let r
        for(let k=0;k<6;k++){r=run(d,a,j,hero,pace,k);if(r.won)break}
        if(r.won){passes++;retries+=r.attempt}else failed.push(r)
        if(!all||process.argv.includes('--verbose'))console.log('d'+a+'-'+j,'hero',hero,'pace',pace,'hp',r.hp,'time',r.ms,'retries',r.attempt)
      }
    }
  }
  console.log('trials passed',passes,'failed',failed.length,'retries',retries)
  assert.deepEqual(failed,[])
}
if(require.main===module)suite()
module.exports={controller,run,choose}
