// Record the device-sized frames emitted by aster-sim, then reconstruct the
// four voice timeline from the simulator's audio events. No private app hooks.
const fs=require('node:fs'),{execFileSync}=require('node:child_process')
const assert=require('node:assert/strict'),path=require('node:path')
const {createHash}=require('node:crypto')
const sim=require('../tests/sim.cjs'),choose=require('../tests/tour.cjs')
process.chdir(path.resolve(__dirname,'..'))
const ff=process.env.FFMPEG||'../../aster-sim/.tools/desktop/ffmpeg.exe'
const hash=data=>createHash('sha256').update(data).digest('hex')
const names=new Map(fs.readdirSync('res').filter(n=>/\.(mp3|wav)$/.test(n)).map(n=>[hash(fs.readFileSync('res/'+n)),'res/'+n]))
const dir='build/video'
fs.mkdirSync(dir,{recursive:true})
let last
const a=sim(460,undefined,(frame,png)=>{
  if(png)last=png
  fs.writeFileSync(dir+'/'+frame+'.png',last)
})
const {tick,tap,touch,save,host}=a
function draw(cells){
  const loc=i=>[90+i%6*56,106+56*Math.floor(i/6)]
  touch(1,...loc(cells[0]));tick(5)
  for(let j=1;j<cells.length;j++){
    const [x,y]=loc(cells[j-1]),[u,v]=loc(cells[j])
    for(let k=1;k<=5;k++){
      touch(2,Math.round(x+(u-x)*k/5),Math.round(y+(v-y)*k/5));tick()
    }
    tick(1)
  }
  tick(5);touch(3,...loc(cells.at(-1)));tick(22)
}
tick(49);tap(119,412,30)
draw([1,2,3])
for(let i=0;i<3;i++){
  if(i)tap(357,424,14)
  let n=0
  while(!save()[12+i]){
    assert(++n<10)
    const cells=choose(save(),i)
    draw(cells)
  }
  tick(i===2?46:32)
}
tap(226,173,42);tap(222,220,12)
tap(64,417,15);tap(399,405,55)
tap(268,398,20)
draw(choose(save(),3))
tap(425,35,16)
tap(388,400,26);tap(120,176,9);tap(314,221,8);tap(229,417,162)
assert(!host.diagnostics().trap)
const rate=44100,sec=a.frames*.034
const mix=new Float32Array(Math.ceil(rate*sec)*2),voices=new Map(),files=new Map(),tracks=[]
for(const m of a.audio){
  const id=m.handle??0
  if(m.op==='effect-load')files.set(id,names.get(hash(m.data)))
  if(['start','stop','effect','effect-unload'].includes(m.op)&&voices.has(id))voices.get(id).end=m.at
  if(m.op==='start'||m.op==='effect'){
    const t={at:m.at,end:sec*1000,file:m.data?names.get(hash(m.data)):files.get(id),pitch:(m.desc?.pitch??65536)/65536,gain:(m.desc?.gain??65536)/65536}
    assert(t.file)
    voices.set(id,t);tracks.push(t)
  }
}
host.stop()
const cache=new Map()
for(const t of tracks){
  if(!cache.has(t.file)){
    const raw=execFileSync(ff,['-v','error','-i',t.file,'-f','f32le','-ar',String(rate),'-ac','2','pipe:1'],{maxBuffer:50e6,windowsHide:true})
    cache.set(t.file,new Float32Array(raw.buffer,raw.byteOffset,raw.byteLength/4))
  }
  const pcm=cache.get(t.file),begin=Math.round(rate*t.at/1000)
  const n=Math.min(Math.round(rate*(t.end-t.at)/1000),Math.floor(pcm.length/2/t.pitch))
  for(let j=0;j<n;j++){
    const src=j*t.pitch,i=Math.floor(src)*2,p=src%1
    for(let k=0;k<2;k++)mix[2*(begin+j)+k]+=((1-p)*pcm[i+k]+p*(pcm[i+k+2]||0))*t.gain*Math.min(1,(n-j)/140)
  }
}
let peak=0
for(const value of mix)peak=Math.max(peak,Math.abs(value))
assert(peak>0)
for(let i=0;i<mix.length;i++)mix[i]*=.88/peak*Math.min(1,(mix.length-i)/(rate*.55))
fs.writeFileSync(dir+'/mix.raw',Buffer.from(mix.buffer))
execFileSync(ff,['-loglevel','error','-y','-framerate','1000/34','-i',dir+'/%d.png','-f','f32le','-ar',String(rate),'-ac','2','-i',dir+'/mix.raw','-frames:v',String(a.frames),'-c:v','libx264','-crf','15','-pix_fmt','yuv420p','-c:a','aac','-b:a','160k','-movflags','+faststart','dist/TidalRecords.mp4'],{windowsHide:true})
console.log('460x460',a.frames,sec,'seconds',tracks.length,'audio cues')
