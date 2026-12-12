// node tests/impact-meter.cjs [--baseline|--current] [--check]
// The adapter supplies one button edge, then calls the actual fight_update
// once per 16ms including cinematic, freeze, slow-motion and projectile ticks.
'use strict'
const cp=require('node:child_process'),fs=require('node:fs'),path=require('node:path')
const assert=require('node:assert/strict'),{createHash}=require('node:crypto')
const root=path.resolve(__dirname,'..'),dir=path.join(root,'build/impact-meter')
fs.mkdirSync(dir,{recursive:true})
const sdk=process.env.ASTER_WASI_SDK||'../../aster-sdk/build/windows-downloads/wasi-sdk-app'
const names=['Rei','Ryo','Saku','Shion','Hina']
const targets=['dummy','tank','guard','break','incoming','wave','relay']
function driver(folder){
  const files=['fight','mission','blade','trials'].map(n=>path.join(folder,'src',n+'.c'))
  const cc=path.join(sdk,'bin',process.platform==='win32'?'clang.exe':'clang')
  const hasCut=fs.existsSync(path.resolve(root,folder,'src/limit.h'))
  const wasm=cp.execFileSync(cc,[
    '--target=wasm32-unknown-unknown','-DIMPACT_LOGIC_ONLY','-mbulk-memory','-O3','-nostdlib',
    ...(hasCut?['-DMEASURE_CUT']:[]),
    '-ffreestanding','-Wl,--no-entry','-Wl,--allow-undefined','-Wl,--export-all',
    '-I../../aster-sdk/include','-I../../aster-sdk/lib/aster','-I'+path.join(folder,'src'),
    'tests/impact-meter.c',...files,'-o','-'],{cwd:root})
  const mod=new WebAssembly.Module(wasm)
  assert.deepEqual(WebAssembly.Module.imports(mod),[])
  return {api:new WebAssembly.Instance(mod,{}).exports,sha256:createHash('sha256').update(wasm).digest('hex')}
}
function cast(api,hero,target,d,dist,dir,wall,high){
  api.prepare_cast(hero,target,d,dist,dir,wall,+high)
  const read=()=>new Int32Array(api.memory.buffer,api.snapshot(),35).slice()
  const base=read(),expected=high?0:200
  let last=base,first=-1,end=0,actualHP=0,peak=0,nHits=0,peakStop=0,shake=0,freeze=0,tail=0
  let gain=0,spawn=false,overlap=false,lastHit=0,rays=0
  let spawnTime=0,gainTime=0,maxLaunch=0,hitstop=0
  const hits=[]
  for(let k=1;k<=660;k++){
    api.step_cast()
    const cur=read()
    if(cur[0]&&first<0){
      first=k
      assert.equal(cur[1],+high,'wrong move')
      assert.equal(cur[5],expected,'wrong activation cost')
    }
    if(first<0){last=cur;continue}
    const active=cur[0]||cur[16]||cur[2]
    if(active&&cur[5]>expected){
      gain=Math.max(gain,cur[5]-expected)
      if(!gainTime)gainTime=k-first+1
    }
    if(cur[13]>last[13]){
      if(!spawnTime)spawnTime=k-first+1
      if(active)spawn=true
    }
    if(cur[18])overlap=true
    if(cur[16])rays++
    if(cur[3])freeze++
    if(cur[3]&&cur[6])hitstop++
    maxLaunch=Math.max(maxLaunch,cur[23])
    if(cur[6]>last[6]){
      const n=cur[6]-last[6],delta=cur[7]-last[7]
      hits.push({tick:k-first+1,moveTime:cur[26],damage:delta,n,x:cur[22],z:cur[23],hp:cur[8],broken:cur[11],energy:cur[5],stop:cur[3]})
      peak=Math.max(peak,delta);nHits+=n;lastHit=k
    }
    if(cur[8]<last[8])actualHP+=last[8]-cur[8]
    else if(target<=1&&cur[8]>last[8])actualHP+=last[8]
    shake=Math.max(shake,cur[4]);peakStop=Math.max(peakStop,cur[3])
    last=cur
    if(cur[29]){end=k;break}
    if(!active){if(!end)end=k;if(++tail>=(target>=4?128:1))break}
    else{tail=0;end=0}
  }
  assert(first>0&&end>0,'unfinished cast')
  const impact=last[33]?last[33]-first+1:0
  const finale=hits.filter(h=>h.tick>=impact)
  const finisherPeak=impact?Math.max(0,...finale.map(h=>h.damage)):0
  return {hero:names[hero],target:targets[target],d,dist,dir,wall,high,
    damage:target<4?actualHP:hits.reduce((s,h)=>s+h.damage,0),raw:hits.reduce((s,h)=>s+h.damage,0),
    hitCount:nHits,peak,peakStop,shake,freeze,rays,startHP:base[8],endHP:last[8],
    time:(end-first+1)*16,lastHit:(lastHit-first+1)*16,firstHit:hits[0]?.tick*16||0,
    spent:300-expected,gain,gainTime,spawn,spawnTime,overlap,finalFoeIndex:last[13],
    impact,finisherPeak,charge:last[34],maxLaunch,hitstop,hits}
}
function three(api,hero,dist){
  api.prepare_cast(hero,0,0,dist,1,0,0)
  const read=()=>new Int32Array(api.memory.buffer,api.snapshot(),35).slice()
  const out=[]
  for(let i=0;i<3;i++){
    if(i)api.repeat_ordinary()
    const before=read()
    for(let j=0;j<500;j++){
      api.step_cast()
      const now=read()
      if(!j)assert(now[0]&&!now[1],'ordinary chain not started')
      if(!now[0]&&!now[16]&&!now[3]){
        assert.equal(now[5],200-i*100)
        out.push({damage:before[8]-now[8],ms:now[24]-before[24],x:now[22],hits:now[6]-before[6]})
        break
      }
    }
  }
  assert.equal(out.length,3)
  return out
}
function sweep(folder,label){
  const {api,sha256}=driver(folder),list=[]
  for(let hero=0;hero<5;hero++)for(let dist of [80,230])for(let dir of [1,-1])
    for(let wall of [0,1,2])for(let target=0;target<7;target++){
      for(let d=0;d<([2,3].includes(target)?6:1);d++)for(let high of [false,true]){
        list.push(cast(api,hero,target,target===6?5:d,dist,dir,wall,high))
      }
    }
  const sample=(n,t,h)=>list.filter(r=>r.hero===n&&r.target===t&&r.high===h&&!r.wall&&r.dir===1)
  const table=[]
  for(const n of names){
    const row={hero:n}
    for(const t of targets.slice(0,4)){
      const columns=[]
      for(const h of [false,true]){
        const pairs=[]
        for(const dist of [80,230]){
          const a=sample(n,t,h).filter(r=>r.dist===dist)
          const avg=a.reduce((s,r)=>s+r.damage,0)/a.length
          pairs.push(Math.round(avg*10)/10)
        }
        columns.push(pairs.join('/'))
      }
      row[t]=columns.join(' -> ')
    }
    table.push(row)
  }
  const real=list.filter(r=>!['incoming','wave','relay'].includes(r.target))
  const equalBudget=names.flatMap((hero,index)=>[80,230].map(dist=>{
    const moves=three(api,index,dist)
    const strong=sample(hero,'dummy',true).find(r=>r.dist===dist)
    return {hero,dist,moves,triple:moves.reduce((sum,r)=>sum+r.damage,0),zenith:strong.damage,
      msTriple:moves.reduce((sum,r)=>sum+r.ms,0),msZenith:strong.time,finisherPeak:strong.finisherPeak}
  }))
  const gateChecks=names.map((hero,i)=>({hero,
    probes:['empty','knockedOut','delayed','charge299','charge200','stunned','secondLiving','firstLiving'].map(
      (kind,mode)=>({kind,mask:api.gate_probe(i,mode),expected:mode<6?0:7}))}))
  const gateFailures=gateChecks.flatMap(c=>c.probes.filter(p=>p.mask!==p.expected))
  const summary={label,sha256,count:list.length,table,equalBudget,gateChecks,gateFailures}
  for(const high of [false,true]){
    const damage=real.filter(r=>r.high===high)
    const waves=list.filter(r=>r.high===high&&['incoming','wave','relay'].includes(r.target))
    const missed=damage.filter(r=>!r.damage)
    const missedFinisher=damage.filter(r=>r.high&&r.endHP>0&&(!r.impact||r.finisherPeak<100))
    const meter=damage.filter(r=>r.gain>0)
    const spawn=waves.filter(r=>r.spawn),overlap=waves.filter(r=>r.overlap)
    summary[high?'high':'low']={targets:damage.length,missed:missed.length,meterGains:meter.length,
      maxGain:Math.max(...damage.map(r=>r.gain)),waves:waves.length,spawnsDuringCast:spawn.length,
      reinforcementsHurt:overlap.length,spawningGain:waves.filter(r=>r.gain).length,
      resumedAfterCast:waves.filter(r=>r.spawnTime*16>r.time).length,
      weakOrMissedFinale:missedFinisher.length}
  }
  fs.writeFileSync(path.join(dir,label+'.json'),JSON.stringify({summary,list},null,2))
  console.log(label,'80/230 px, facing right midstage; 100 -> 300 (boss averages over six districts)')
  console.table(table);console.log(summary.low,summary.high)
  return {summary,list}
}
if(require.main===module){
  const base=process.env.ASTER_IMPACT_BASE||'build/base-130'
  const baseline=!process.argv.includes('--current')&&
    (fs.existsSync(path.resolve(root,base,'src'))||process.argv.includes('--baseline'))&&sweep(base,'base-130')
  if(!process.argv.includes('--baseline')){
    const live=sweep('.','current')
    if(baseline){
      const changes=live.summary.equalBudget.map((r,i)=>{
        const ref=baseline.summary.equalBudget[i]
        return {hero:r.hero,dist:r.dist,base100x3:ref.triple,base300:ref.zenith,now100x3:r.triple,
          now300:r.zenith,oldPeak:ref.finisherPeak,newPeak:r.finisherPeak}
      })
      fs.writeFileSync(path.join(dir,'compare.json'),JSON.stringify({base:baseline.summary,current:live.summary,changes},null,2))
      console.table(changes)
    }
    if(process.argv.includes('--check')){
      if(baseline){
        for(let i=0;i<live.list.length;i++){
          const r=live.list[i],ref=baseline.list[i]
          if(!r.high)for(const key of ['damage','hitCount','peak','time','firstHit','lastHit','gain'])
            assert.equal(r[key],ref[key],r.hero+' '+r.target+' normal attack changed: '+key)
        }
      }
      assert.deepEqual(live.summary.gateFailures,[],'UI and cast eligibility failed')
      assert(!live.summary.high.missed,'full-charge cast missed')
      assert(!live.summary.high.meterGains,'meter returned during cast')
      assert(!live.summary.high.weakOrMissedFinale,'no 100+ point closing strike while target still alive')
      assert(!live.summary.high.spawnsDuringCast,'new guard spawned before the 300 cast cleared')
      assert.equal(live.summary.high.resumedAfterCast,live.summary.high.waves,'reinforcements never resumed')
      assert(!live.summary.high.spawningGain,'meter gained mid-finisher while replacing a guard')
      assert(!live.summary.high.reinforcementsHurt,'a new guard was hit by an earlier cast')
      for(const r of live.summary.equalBudget)
        assert(r.zenith>r.triple,r.hero+' 300 is no stronger than three ordinary attacks at '+r.dist+' px')
    }
  }
}
module.exports={sweep,cast,driver}
