// Reproduce the same training inputs on two game builds, without save hacks.
// node tests/silhouettes.cjs --baseline
// node tests/silhouettes.cjs [--video] [--pkg path/to/new.ast]
'use strict'
const assert = require('node:assert/strict')
const { createHash } = require('node:crypto')
const { once } = require('node:events')
const { execFileSync, spawn } = require('node:child_process')
const fs = require('node:fs'), path = require('node:path')
const { Host } = require('../tools/sim-root.cjs')('host')
const { MemoryFS } = require('../tools/sim-root.cjs')('memory-fs')
const { loadPackage } = require('../tools/sim-root.cjs')('package')
const { createCanvas } = require('../tools/sim-root.cjs')('graphics')
const { PNG } = require('../../../aster-sim/node_modules/pngjs')
const args=process.argv.slice(2)
const file=args.includes('--pkg') ? path.resolve(args[args.indexOf('--pkg')+1]) : null
process.chdir(path.resolve(__dirname,'..'))
const baseline=args.includes('--baseline')
const pkg=loadPackage(file || (baseline ? 'dist/ChromaImpact-1.2.0.ast' :
  'dist/ChromaImpact-1.2.1.ast'))
const version=pkg.manifest.version
assert.equal(pkg.manifest.id,'aster.chromaimpact')
assert(/^1\.2\.\d+$/.test(version))
const out='build/silhouettes/'+version+'/'
fs.mkdirSync(out,{recursive:true})
const ff=process.env.FFMPEG||(process.platform==='win32'?'../../aster-sim/.tools/desktop/ffmpeg.exe':'ffmpeg')
const video=args.includes('--video')
const hash=b=>createHash('sha256').update(b).digest('hex')
const report={version,wasm:hash(pkg.wasm),fps:30,shots:{},audio:[],stats:[],frames:0}
const palette={shion:'#bf91ff',hina:'#ffe235'}
const labels={shion:'紫苑   SHION',hina:'比奈   HINA'}
const casts=[['shion',3],['hina',4]]
const bank=new Map(),assets=new Map()
for(const name of fs.readdirSync('res/audio').filter(s=>s.endsWith('.wav')))
  bank.set(hash(fs.readFileSync('res/audio/'+name)),name)
for(const [name,b] of pkg.assets)if(/\.(mp3|wav)$/.test(name))bank.set(hash(b),path.basename(name))
const grid=[
 ['choose','角色选择'],['idle','待机'],['run-left','向左跑'],['run-right','向右跑'],
 ['j1-0','起手  +0'],['j1-1','起手  +1'],['j1-2','起手  +2'],['j1-3','起手  +3'],
 ['j2','连击二段'],['j3','连击三段'],['j4','连击四段'],['back','反向普攻'],
 ['hold','蓄力'],['power','重击'],['jump','跳起'],['aerial','空中攻击'],
 ['skill','原地专属技'],['rush','移动专属技'],['air-skill','空中专属技'],['ult','爆彩']
]

function player(hero,index) {
  let frame=0,recording=false,song
  const memoryStorage=new MemoryFS(),handles=new Map(),effects=[]
  const host=new Host(pkg,{width:480,height:480,maxTouchPoints:5,catalog:[pkg],memoryStorage,
    deviceProfile:{board:'osptek-p4-st7102'},clock:()=>Math.round(frame*1000/30),
    send:m=>{
      if (m.type!=='audio')return
      const name=m.data?bank.get(hash(m.data)):handles.get(m.handle)
      if (m.data&&name) assets.set(name,Buffer.from(m.data))
      if (m.op==='start')song=name
      if (m.op==='effect-load')handles.set(m.handle,name)
      if (m.op==='effect'||m.op==='effect-unload'){
        assert(name,'unknown audio clip')
        const event={hero,frame:report.frames,handle:m.handle,op:m.op,name,
          gain:m.desc?.gain??65536,pitch:m.desc?.pitch??65536}
        if(m.op==='effect')effects.push({...event,frame})
        if(recording)report.audio.push(event)
        if(m.op==='effect-unload')handles.delete(m.handle)
      }
    }})
  // Preserve the actual host presentation and skip unused PNG serialization.
  const png=host.screen.toBuffer.bind(host.screen)
  host.screen.toBuffer=()=>null
  host.start()
  const tick=(n=1)=>{for(let j=0;j<n;j++){host.tick();frame++}}
  const tap=(x,y,n=6)=>{for(const action of [1,3])host.input({type:'touch',action,x,y});tick(n)}
  const key=(code,pressed)=>host.input({type:'key',code,pressed})
  const pulse=code=>{key(code,true);key(code,false)}
  function shot(tag) {
    const name=hero+'-'+tag
    const raw=png('image/png')
    fs.writeFileSync(out+name+'.png',raw)
    report.shots[name]={frame:frame-1,sha256:hash(raw)}
  }
  function choose() {
    tick(7);tap(91,267);tap(48+index*96,181)
    shot('choose')
    tap(241,431)
    const latest=[...memoryStorage.nodes].find(([n])=>n.endsWith('.sav'))?.[1]?.data
    assert(latest && latest.readInt32LE(latest.length-24)===index,'wrong selection '+hero)
    tap(174,435,29)
    assert.equal(song,'district1.mp3')
    shot('idle')
  }
  function reset(offset=0) {
    recording=false
    tap(448,24);tap(240,348,29)
    if(offset){
      const side=offset<0?30:32
      key(side,true);tick(Math.abs(offset));key(side,false)
      tick(11)
    }
  }
  function finish(){
    const d=host.diagnostics()
    assert(!d.trap)
    assert(d.guestPeakBytes<=pkg.manifest.memory.initial)
    const ultName=hero==='shion'?'mooncut.wav':'starlight.wav'
    assert(effects.some(e=>e.name==='burst.wav'||e.name===ultName),'missing ultimate')
    assert(effects.filter(e=>e.name==='rush.wav'&&e.pitch===(index===3?75400:108000)).length>=3,'specials')
    assert.equal(new Set(grid.map(([tag])=>report.shots[hero+'-'+tag].sha256)).size>=15,true)
    report.stats.push({hero,frames:d.frame,presents:d.presents,peak:d.guestPeakBytes,song,effects})
    recording=false;host.stop()
  }
  return {hero,index,screen:host.screen,tick,key,pulse,shot,choose,reset,finish,record:r=>{recording=r}}
}
function readPng(name) {
  const {width,height,data}=PNG.sync.read(fs.readFileSync(name))
  const c=createCanvas(width,height),g=c.getContext('2d')
  const image=g.createImageData(width,height)
  image.data.set(data);g.putImageData(image,0,0)
  return c
}
function sheet(hero) {
  const w=416,h=260,gap=12,step=h+34+gap
  const c=createCanvas(4*(w+gap)+gap,5*step+66)
  const g=c.getContext('2d')
  g.fillStyle='#10101d';g.fillRect(0,0,c.width,c.height)
  g.fillStyle=palette[hero];g.font='bold 25px "Microsoft YaHei"'
  g.fillText(labels[hero],18,38)
  g.font='17px "Microsoft YaHei"';g.fillStyle='#d3d3de'
  g.fillText('CHROMA IMPACT    /    v'+version+'    /    30 FPS     ·     模拟器训练场局部',317,36)
  for(let i=0;i<grid.length;i++){
    const [id,label]=grid[i],x=gap+(i%4)*(w+gap),y=62+Math.floor(i/4)*step
    const img=readPng(out+hero+'-'+id+'.png')
    g.fillStyle='#252438';g.fillRect(x,y,w,34)
    g.fillStyle=palette[hero];g.fillRect(x,y,5,34)
    g.font='bold 17px "Microsoft YaHei"';g.fillText(label,x+15,y+23)
    g.font='15px Consolas';g.fillStyle='#b5b4ca'
    g.fillText('F '+String(report.shots[hero+'-'+id].frame).padStart(4,'0'),x+w-72,y+22)
    if(id==='choose')g.drawImage(img,0,53,480,300,x,y+34,w,h)
    else g.drawImage(img,32,78,w,h,x,y+34,w,h)
  }
  fs.writeFileSync(out+hero+'.png',c.toBuffer('image/png'))
}
// Side-by-side capture. Keep the shared training music continuous, pan each
// fighter's actual audio cues toward that fighter, and preserve event pitch.
function startVideo() {
  encoder=spawn(ff,['-v','error','-y','-f','rawvideo','-s','960x480','-pix_fmt','rgba','-r','30',
    '-i','pipe:0','-an','-c:v','libx264','-preset','fast','-crf','15','-pix_fmt','yuv420p',
    out+'duo-picture.mp4'],{stdio:['pipe','ignore','inherit'],windowsHide:true})
  completion=once(encoder,'close')
}
async function finishVideo() {
  encoder.stdin.end()
  const [result]=await completion
  assert.equal(result,0)
  const hz=48000,decoded=new Map()
  const pcm=name=>{
    if(!decoded.has(name)){
      const bytes=execFileSync(ff,['-v','error','-i','pipe:0','-ac','2','-ar',String(hz),'-f','f32le',
        'pipe:1'],{input:assets.get(name),maxBuffer:50e6,windowsHide:true})
      decoded.set(name,new Float32Array(bytes.buffer,bytes.byteOffset,bytes.length/4))
    }
    return decoded.get(name)
  }
  const n=report.frames*hz/30
  const mix=new Float32Array(2*n),music=pcm('district1.mp3')
  for(let i=0;i<mix.length;i++)mix[i]=music[(i+29*2*hz/30)%music.length]*.72
  const voices=new Map(),cues=[]
  for(const a of report.audio){
    const id=a.hero+'/'+a.handle
    if(voices.has(id)){voices.get(id).end=a.frame;voices.delete(id)}
    if(a.op!=='effect')continue
    const track={...a,end:report.frames}
    voices.set(id,track);cues.push(track)
  }
  for(const a of cues){
    const data=pcm(a.name),base=a.frame*hz/30,pitch=a.pitch/65536
    const duration=Math.min((a.end-a.frame)*hz/30,Math.floor((data.length/2-1)/pitch))
    const left=a.hero==='shion'
    for(let f=0;f<duration;f++){
      const t=f*pitch,k=Math.floor(t),frac=t-k,amp=a.gain/65536*Math.min(1,(duration-f)/75)
      for(let c=0;c<2;c++){
        const offset=k*2+c
        mix[2*(base+f)+c]+=amp*((1-frac)*data[offset]+frac*data[offset+2])*(left===(c===0)?.65:.23)
      }
    }
  }
  let peak=0
  for(let i=0;i<mix.length;i++){
    mix[i]*=Math.min(1,i/(hz*.08),(mix.length-i)/(hz*.47))
    peak=Math.max(peak,Math.abs(mix[i]))
  }
  assert(peak>.01)
  for(let i=0;i<mix.length;i++)mix[i]*=.90/peak
  const mp4=out+'Shion-Hina.mp4'
  execFileSync(ff,['-v','error','-y','-i',out+'duo-picture.mp4','-f','f32le','-ar',String(hz),'-ac','2',
    '-i','pipe:0','-c:v','copy','-c:a','aac','-b:a','192k','-movflags','+faststart',mp4],
    {input:Buffer.from(mix.buffer),windowsHide:true})
  console.log(mp4,report.frames+' frames, '+cues.length+' effect cues')
}

// The input sequence is identical across releases. Leave room between the
// fighters to see each projectile before it contacts the practice dummy.
let encoder,completion
async function run(){
  const pair=casts.map(([hero,id])=>player(hero,id))
  const both=fn=>pair.forEach(fn)
  const canvas=createCanvas(960,480),g=canvas.getContext('2d')
  async function sequence(length,inputs,snapshots){
    both(p=>p.record(true))
    for(let j=0;j<length;j++){
      both(p=>{inputs(j,p);p.tick();if(snapshots[j])p.shot(snapshots[j])})
      if(video){
        g.drawImage(pair[0].screen,0,0);g.drawImage(pair[1].screen,480,0)
        if(!encoder.stdin.write(Buffer.from(canvas.data())))await once(encoder.stdin,'drain')
      }
      report.frames++
    }
    both(p=>p.record(false))
  }
  both(p=>p.choose())
  await sequence(42,(j,p)=>{
    if(j===3)p.key(30,true)
    if(j===19){p.key(30,false);p.key(32,true)}
    if(j===33)p.key(32,false)
  },{10:'run-left',15:'run-left-b',25:'run-right',31:'run-right-b'})
  both(p=>p.reset(-13))
  await sequence(42,(j,p)=>{
    if([0,6,12,19].includes(j))p.pulse(36)
  },{0:'j1-0',1:'j1-1',2:'j1-2',3:'j1-3',4:'j1-4',6:'j2-0',7:'j2',9:'j2-2',13:'j3',15:'j3-2',21:'j4',24:'j4-2'})
  both(p=>p.reset(25))
  await sequence(21,(j,p)=>{
    if(j===0||j===7)p.pulse(36)
  },{1:'back',2:'back-b',4:'back-c',9:'back-d'})
  // Use exactly the same K -> J timing at the same distance. Shion dashes
  // toward the target, while Hina retreats and returns fire facing forward.
  both(p=>p.reset(-8))
  await sequence(41,(j,p)=>{
    if(j===7)p.pulse(37)
    if(j===11||j===21)p.pulse(36)
  },{6:'step-start',9:'step',11:'step-stop',12:'step-hit',15:'step-hit-b',22:'step-hit-c'})
  both(p=>p.reset(-10))
  await sequence(45,(j,p)=>{
    if(!j)p.key(36,true)
    if(j===23)p.key(36,false)
  },{17:'hold',25:'power',26:'power-b',28:'power-c'})
  both(p=>p.reset(-9))
  await sequence(28,(j,p)=>{
    if(!j)p.pulse(57)
    if(j===5)p.pulse(36)
  },{4:'jump',6:'aerial',7:'aerial-b',9:'aerial-c'})
  both(p=>p.reset(-5))
  await sequence(27,(j,p)=>{if(!j)p.pulse(22)}, {1:'skill-a',5:'skill',9:'skill-b',12:'skill-c'})
  both(p=>p.reset(-8))
  await sequence(29,(j,p)=>{
    const dir=p.hero==='hina'?30:32
    if(!j){p.key(dir,true);p.pulse(22)}
    if(j===2)p.key(dir,false)
  },{1:'rush-a',4:'rush',7:'rush-b'})
  both(p=>p.reset(-6))
  await sequence(33,(j,p)=>{
    if(!j)p.pulse(57)
    if(j===5)p.pulse(22)
  },{6:'air-skill-a',8:'air-skill',12:'air-skill-b',15:'air-skill-c'})
  both(p=>p.reset(-5))
  await sequence(66,(j,p)=>{if(j===3)p.pulse(38)}, {8:'portrait',20:'ult-a',25:'ult-b',31:'ult',35:'ult-c',41:'ult-d'})
  both(p=>{p.finish();sheet(p.hero)})
  fs.writeFileSync(out+'report.json',JSON.stringify(report,null,2))
  console.log('Captured',version,Object.keys(report.shots).length,'frames in',out)
}

async function main(){
  if(args.includes('--sheets')){
    const saved=JSON.parse(fs.readFileSync(out+'report.json','utf8'))
    assert.equal(saved.wasm,report.wasm,'capture belongs to another build')
    report.shots=saved.shots
    for(const [hero] of casts)sheet(hero)
    return
  }
  if(video)startVideo()
  await run()
  if(video)await finishVideo()
}
main().catch(e=>{if(encoder)encoder.stdin.end();console.error(e);process.exitCode=1})
