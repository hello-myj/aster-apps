// Keep the published measurements small and independent of the local paths.
'use strict'
const fs=require('node:fs'),assert=require('node:assert/strict')
const {createHash}=require('node:crypto')
const {PNG,app,out,pkg,packageFile}=require('./sim.cjs')
const load=f=>JSON.parse(fs.readFileSync(f,'utf8'))
const read=n=>load(out+'/'+n+'.json')
const digest=buffer=>createHash('sha256').update(buffer).digest('hex')
function stats(file){
  const b=fs.readFileSync(file)
  return {bytes:b.length,sha256:digest(b)}
}
function strip(name,files){
  const shots=files.map(file=>PNG.sync.read(fs.readFileSync('build/'+file+'.png')))
  const dest=new PNG({width:480*shots.length,height:480})
  shots.forEach((im,i)=>{
    assert(im.width===480&&im.height===480)
    PNG.bitblt(im,dest,0,0,480,480,480*i,0)
  })
  fs.writeFileSync('docs/'+name+'.png',PNG.sync.write(dest))
}
const packageData=fs.readFileSync(packageFile)
const aot=packageData.subarray(packageData.readUInt32LE(28),packageData.readUInt32LE(28)+packageData.readUInt32LE(32))
assert.equal(digest(aot),pkg.manifest.aot_sha256)
assert.equal(digest(pkg.wasm),pkg.manifest.wasm_sha256)
assert(pkg.hasAot)
for(const [k,bytes] of pkg.assets)assert(fs.readFileSync(k).equals(bytes),k)
assert.equal(pkg.assets.size,34)
assert(pkg.assets.has('res/snd/24.mp3'))
const a=app(),heapBase=a.host.instance.exports.__heap_base.value,memory=a.stop().guestPeakBytes
const native=['desktop-smoke','desktop-gallery'].map(k=>{
  const t=load('build/'+k+'/trace.json')
  assert.equal(t.version,pkg.manifest.version)
  assert.equal(t.abi,pkg.manifest.abi.target)
  assert.equal(t.id,pkg.manifest.id)
  assert(t.paused||t.running&&t.exited)
  const performance=t.messages.filter(m=>m.startsWith('drift scene=')).map(row=>{
    const stat=Object.fromEntries(row.split(' ').slice(1).map(pair=>pair.split('=')))
    return {ms:+stat.ms,submitted:+stat.frames,failed:+stat.fail,drawMs:stat.draw10/10,presentMs:stat.present10/10,effects:stat.sfx}
  })
  return {mode:k,version:t.version,abi:t.abi,images:t.images,elapsed:t.elapsed,pcmFrames:t.pcm_frames,
    peak:t.peak,mediaPositions:t.music_ms,performance}
})
const report=read('tour'),replay=read('replays'),town=read('town'),city=read('collection'),
   input=read('inputs'),relay=read('relay'),controls=read('controls'),balance=read('balance'),duels=read('duels')
const full=fs.readFileSync(out+'/complete.sav')
const table=Array.from({length:54},(_,i)=>full.readUInt32LE(96+i*4))
const courseText=fs.readFileSync('src/routes.c','utf8').replace(/\s+/g,' ')
const courses=[...courseText.matchAll(/\{"([^"]+)", "([0-9lrLRctfb.|]+)", (\w+), (\d+), (\d+), (\d+)\}/g)]
assert.equal(courses.length,54)
const results=courses.map(([_,title,path],id)=>{
  assert.equal(table[id],3)
  const best=full.readUInt32LE(312+id*4)
  assert.equal(best,replay[id].centis)
  assert(path.split('|').every(s=>/^([1-9][lrLRctfb.])+$/.test(s)))
  assert.equal(path.split('|').length,courses[id][3]==='VS'?4:3)
  return {title,sectors:path.split('|').length,metres:path.match(/[0-9]/g).reduce((s,w)=>s+24*Number(w),0),
    attempts:report.filter(row=>row.id===id).length,bestCentiseconds:best,input:input.traces[id].touch?'touch':'keyboard'}
})
const routeStars=table.reduce((x,y)=>x+y,0)
const shots=read('inputs').traces
assert.equal(routeStars,162)
assert.equal(duels.length,49)
assert(duels.every(x=>x.duel.bump===0))
assert.equal(full.readInt32LE(552),3)
const quests=Array.from({length:6},(_,d)=>full.readUInt32LE(528+d*4))
assert(quests.every(x=>x===3))
const data={
  version:pkg.manifest.version,abi:pkg.manifest.abi,
  package:{...stats(packageFile),assets:pkg.assets.size,wasm:pkg.wasm.length,aot:aot.length,heapBase,memory},
  campaign:{frames:input.frames,inputs:input.events.length,deliveries:shots.length,attempts:report.length,
    routeStars,recordingsChecked:replay.length,results},
  towns:{frames:town.frames,inputs:town.events.length,quests,endings:2,
    timeTrialFrames:city.frames,timeTrialInputs:city.events.length},
  relay:{legs:relay.result.length,distance:relay.distance},balance:balance.summaries,
  headToHead:{tests:duels.length,groundOverlaps:duels.reduce((z,x)=>z+x.duel.bump,0),finish35:duels.filter(x=>x.id===35&&x.won).length},
  controls,native,occlusion:load('build/depth-lab/qa/layers.json'),upgrade:read('update'),
  archive:stats('examples/roadbook.zip'),theme:stats('res/snd/24.mp3')
}
if(process.argv.includes('--media')){
  data.videos={highlights:stats('dist/PostalDrift.mp4'),firstDelivery:stats('dist/FirstRun.mp4')}
  data.album=stats('dist/PostalDrift-OST-24.zip')
  strip('road',['desktop-smoke/title','video/PostalDrift/grove','qa/burst4'])
  strip('post',['qa/car3','qa/city0','qa/chorus'])
  strip('story',['video/PostalDrift/letter','qa/page4-3','qa/page3-13'])
  strip('race',['video/PostalDrift/coast','video/PostalDrift/tunnel','video/PostalDrift/summit'])
  strip('town-depth',['depth-lab/qa/tree-after','depth-lab/qa/roof-after','depth-lab/qa/observatory'])
  strip('views',['qa/chase-164','qa/driver-164'])
}
const themeTrace=load('build/desktop-theme/trace.json')
assert.equal(themeTrace.version,pkg.manifest.version)
assert.equal(themeTrace.abi,pkg.manifest.abi.target)
assert(themeTrace.music_peak>50&&themeTrace.theme_length_ms>209000)
data.vocals={length:themeTrace.theme_length_ms,decodedFrames:themeTrace.music_frames,
  peak:themeTrace.music_peak,actualPositions:themeTrace.music_ms}
fs.writeFileSync('docs/verification.json',JSON.stringify(data,null,2)+'\n')
console.log(data.package,routeStars,data.headToHead)
