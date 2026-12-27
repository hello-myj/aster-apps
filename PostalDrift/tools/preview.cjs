// Capture real aster-sim RGB565 and PCM events. The highlight reel cuts on
// the Mandarin chorus. The other output is the continuous, uncut first run.
'use strict'
const assert=require('node:assert/strict')
const fs=require('node:fs'),path=require('node:path'),{execFileSync}=require('node:child_process')
const {app,cartridge,out,rgb,PNG}=require('../tests/sim.cjs')
const {observe}=require('../tests/observe.cjs')
const {plan,control}=require('../tests/pilot.cjs')
const {render}=require('./mix.cjs')
const exe=process.platform==='win32'?'.exe':''
const ffmpeg=process.env.FFMPEG||(fs.existsSync('../../aster-sim/.tools/desktop/ffmpeg'+exe)?
  path.resolve('../../aster-sim/.tools/desktop/ffmpeg'+exe):'ffmpeg')
const uncut=process.argv.includes('--first')
const name=uncut?'FirstRun':'PostalDrift'
const tmp=path.join('build','video',name)
fs.mkdirSync(tmp,{recursive:true})
fs.mkdirSync('dist',{recursive:true})
const video=path.join(tmp,'clip.rgb565'),audio=path.join(tmp,'mix.f32')
const fd=fs.openSync(video,'w'),sd=fs.openSync(audio,'w')
let total=0,session,shots=[],capture=false
const fps=60, from=39.60
const markers={1:41.86,2:43.50,3:46.69,4:48.78,6:52.05,8:55.30,10:58.28,12:61.11,
               13:63.35,15:65.45,16:67.53,18:70.57,19:72.18,20:73.34,22:76.42,24:79.48,
               25:82.44,27:85.64,29:89.36,30:91.32,31:93.57,32:97.05}
const bar=n=>Math.round((markers[n]-from)*fps)
function begin(fresh=false){
  if(session)session.stop()
  const a=app({hz:fps,storage:fresh?undefined:cartridge(fs.readFileSync(out+'/complete.sav')),watch:(i,raw)=>{
    if(capture){fs.writeSync(fd,raw);total++}
  }})
  const o=observe(a),v=o.view
  Object.assign(a,{o,v})
  session=a;return a
}
function frame(a,file){
  fs.writeFileSync(path.join(tmp,file+'.png'),PNG.sync.write(rgb(a.raw)))
}
function cut(a,label,end,play=()=>{}){
  let start=a.frame,first=total,count=bar(end)-total
  assert(count>0)
  capture=true
  for(let i=0;i<count;i++){
    play(i,a)
    a.tick()
    if(i===count>>1)frame(a,label)
  }
  capture=false
  assert.equal(a.frame-start,count)
  fs.writeSync(sd,render(a.audio,start,count,null,fps))
  shots.push({label,start:first,frames:count})
}
function startCar(a,car){
  a.tap(419,439)
  for(let i=0;i<car;i++)a.tap(444,148)
  a.tap(357,437)
  assert.equal(a.v.scene,0)
}
function race(id,car){
  const a=begin()
  if(car)startCar(a,car)
  a.tap(47,442);a.tap(75,332)
  let d=id/6|0
  for(let n=0;a.v.region!==d&&n<6;n++)a.tap(445,148)
  a.tap(48+(id%6)*76,246)
  a.press(28)
  assert.equal(a.v.scene,5)
  return driver(a,a.o.race(id))
}
function driver(a,r){
  const send=control(a,true)
  let next=0
  function run(){if(a.v.scene===5&&a.frame>=next){send(plan(r,{hunt:true}));next=a.frame+2}}
  function until(test){
    let fuel=18500
    while(!test(r)&&--fuel>0&&a.v.scene===5){run();a.tick()}
    if(fuel<=0||!test(r))throw Error('missed shot '+[r.id,r.z,r.ready,r.frames])
  }
  return {a,r,run,until}
}
function spread(id){
  const a=begin()
  a.tap(50,435);a.tap(228,381)
  let d=(id-1)>>1
  a.tap(49+(d%3)*155,110+(d/3|0)*117)
  assert.equal(a.v.scene,13)
  if(id%2===0)a.tap(453,237)
  assert.equal(a.v.photo,id)
  a.tap(255,181)
  return a
}
function travel(){
  let a=begin(true)
  cut(a,'title',1)
  a.press(28)
  cut(a,'letter',2)
  for(let j=0;j<3;j++)a.press(28)
  cut(a,'flyby',3)
  a.tap(431,34)
  let first=driver(a,a.o.first())
  first.until(r=>r.ready<26)
  cut(a,'launch',4,first.run)
  first.until(r=>r.z>=122)
  cut(a,'coast',6,first.run)
  a=begin()
  a.tap(400,441)
  cut(a,'garage',8,i=>{
    if([39,101,161].includes(i))a.touch(1,452,161)
    if([40,102,162].includes(i))a.touch(3,452,161)
  })
  let k=race(7,2)
  k.until(r=>r.z>=126)
  cut(k.a,'grove',10,k.run)
  k=race(13,3)
  k.until(r=>r.z>=190)
  cut(k.a,'forest',12,k.run)
  cut(spread(7),'dj',13)
  k=race(19,4)
  k.until(r=>r.z>=124)
  cut(k.a,'night',15,k.run)
  k.until(r=>r.z>=245)
  k.a.press(46)
  cut(k.a,'tunnel',16,k.run)
  a=begin(true)
  a.tap(51,440);a.tap(404,334);a.tap(329,437)
  function hold(key,n){a.key(key,true);a.tick(n);a.key(key,false);a.tick(10)}
  hold(30,36);hold(17,156);a.key(32,true)
  cut(a,'town',18,i=>{
    if(i===120||i===150)a.key(15,true)
    if(i===121||i===151)a.key(15,false)
  })
  a.key(32,false);a.tick(5)
  a=begin();a.tap(46,446);a.tap(417,331);a.tap(447,157);a.tap(338,434)
  a.press(57);assert.equal(a.v.scene,18)
  cut(a,'light',19,i=>{
    let z=(a.v.age*2/3|0)&1023,w=z&511,x=240+((w*(512-w)+32)>>6)*(z&512?-165:165)/1024
    if(Math.abs(x-132)<12&&!a.fired){a.touch(1,264,382);a.fired=i}
    if(a.fired&&a.fired+1===i)a.touch(3,264,382)
  })
  a=begin();a.tap(377,373)
  a.host.input({type:'audio-feedback',event:'started',session:a.host.audio.session,
                positionMs:Math.floor(1000*markers[19])-510,durationMs:209600})
  a.tick(31);cut(a,'album',20)
  k=race(25,5);k.until(r=>r.z>=106);cut(k.a,'snow',22,k.run)
  k=race(30,6);k.until(r=>r.z>=r.stage_end[0]-124);cut(k.a,'summit',24,k.run)
  cut(spread(2),'rivals',25)
  k=race(5,0)
  k.until(r=>r.ready<37)
  cut(k.a,'duel',27,k.run)
  k.until(r=>r.z>=r.end-105)
  cut(k.a,'home',29,k.run)
  assert(k.r.won)
  cut(k.a,'receipt',30,k.run)
  a=begin();a.tap(58,437);a.tap(238,391);cut(a,'letters',31)
  cut(begin(true),'last',32)
}
function firstDelivery(){
  let a=begin(true),start=a.frame
  capture=true;a.tick(110);a.press(28);a.tick(162)
  for(let i=0;i<3;i++){a.press(28);a.tick(138)}
  a.press(28)
  assert.equal(a.v.scene,5)
  let k=driver(a,a.o.first())
  let last=0
  while(a.v.scene===5){
    if(k.r.sector!==last){
      a.key(46,true);a.key(46,false);last=k.r.sector
    }
    k.run();a.tick()
  }
  assert(k.r.won)
  a.tick(238)
  capture=false
  assert.equal(a.v.scene,7)
  assert.equal(total,a.frame-start)
  frame(a,'complete')
  fs.writeSync(sd,render(a.audio,start,total,ffmpeg,fps))
  shots.push({label:'first delivery',frames:total,stars:k.r.stars})
}
try{if(uncut)firstDelivery();else travel()}finally{
  if(session)session.stop()
  fs.closeSync(fd);fs.closeSync(sd)
}
const size=fs.statSync(video).size
assert.equal(size,total*480*480*2);assert.equal(fs.statSync(audio).size,total*(48000/fps)*8)
fs.writeFileSync(path.join(tmp,'cuts.json'),JSON.stringify(shots,null,2))
const args=['-v','error','-y','-f','rawvideo','-pixel_format','rgb565le','-video_size','480x480',
  '-framerate',String(fps),'-i',video,'-f','f32le','-ar','48000','-ac','2','-i',audio]
let audioMix='[1:a]'
if(!uncut){
  args.push('-ss',String(from),'-i','res/snd/24.mp3')
  audioMix='[2:a]aresample=48000,afade=t=in:d=0.08,volume=0.86[score];[score][1:a]amix=inputs=2:normalize=0:duration=longest,'
}
args.push('-filter_complex',audioMix+'alimiter=limit=0.94:level=0:latency=1,afade=t=out:st='+
          (total/fps-.48).toFixed(3)+':d=0.48[mix]','-map','0:v','-map','[mix]','-vf','scale=960:960:flags=neighbor',
          '-c:v','libx264','-threads','4','-crf','18','-preset','medium','-pix_fmt','yuv420p','-c:a','aac',
          '-b:a','192k','-movflags','+faststart','-t',(total/fps).toFixed(3),path.resolve('dist/'+name+'.mp4'))
execFileSync(ffmpeg,args,{windowsHide:true})
console.log(name,total,'frames',Math.round(total/fps*100)/100,'seconds')
fs.unlinkSync(video);fs.unlinkSync(audio)
