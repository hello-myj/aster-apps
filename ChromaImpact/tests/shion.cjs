// Side-by-side simulator capture. Both versions receive the same time stamps,
// training inputs and resets. Only the exported video holds selected frames.
// node tests/shion.cjs              build sheets and dist/Shion-Compare.mp4
// node tests/shion.cjs --sheets     capture 1.2.2 sheets only
// node tests/shion.cjs --baseline   capture 1.2.1 sheets only
'use strict'
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict')
const { execFileSync, spawn } = require('node:child_process')
const { once } = require('node:events')
const { createHash } = require('node:crypto')
const { Host } = require('../tools/sim-root.cjs')('host')
const { MemoryFS } = require('../tools/sim-root.cjs')('memory-fs')
const { loadPackage } = require('../tools/sim-root.cjs')('package')
const { createCanvas } = require('../tools/sim-root.cjs')('graphics')
process.chdir(path.resolve(__dirname,'..'))

const oldOnly=process.argv.includes('--baseline'),movie=!oldOnly&&!process.argv.includes('--sheets')
const root='build/shion/'
const oldFile='dist/ChromaImpact-1.2.1.ast', liveFile='dist/ChromaImpact-1.2.2.ast'
const ffmpeg=process.env.FFMPEG || (process.platform==='win32'?'../../aster-sim/.tools/desktop/ffmpeg.exe':'ffmpeg')
const digest=b=>createHash('sha256').update(b).digest('hex')
const fps=30, step=Math.round
const data={fps,frames:0,sections:[],apps:[],audio:[]}
const sounds=new Map(),names=new Map()
for(const file of fs.readdirSync('res/audio').filter(f=>f.endsWith('.wav')))
  names.set(digest(fs.readFileSync('res/audio/'+file)),file)
const J=36,UP=57,D=32,U=22,L=38
const inputs=[
  {id:'solo',label:'远距试斩',keys:'J   J',move:-16,len:46,
    input:{8:[J],23:[J]},slow:[[7,16],[22,31]],
    sample:[6,7,8,9,10,11,12,13,14,15,21,22,23,24,25,26,27,28,29,31]},
  {id:'chain',label:'地面四连',keys:'J   J   J   J',move:0,len:59,
    input:{5:[J],12:[J],19:[J],28:[J]},slow:[],
    sample:[4,5,6,8,10,12,14,16,17,19,21,23,25,28,30,32,34,36,39,42]},
  {id:'heavy',label:'蓄力重斩',keys:'按住 J  ·  松开',move:-10,len:52,
    input:{4:['+36'],27:['-36']},slow:[[26,37]],
    sample:[4,7,11,16,22,25,26,27,28,29,30,31,32,33,34,35,36,37,39,43]},
  {id:'air',label:'空中追击',keys:'空格   J   J',move:-4,len:44,
    input:{5:[UP],10:[J],18:[J]},slow:[[9,15]],
    sample:[5,7,8,9,10,11,12,13,14,15,17,18,19,20,21,22,23,24,26,29]},
  {id:'shift',label:'瞬切',keys:'D  +  U',move:-7,len:40,
    input:{5:['+32',U],7:['-32']},slow:[[7,16]],
    sample:[4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,24]},
  {id:'ult',label:'月蚀十字',keys:'L',move:-4,len:65,
    input:{5:[L]},slow:[],
    sample:[4,8,14,15,16,17,18,19,20,21,23,24,25,26,28,31,33,35,37,40]}
]

function player(file,version,recordAudio){
  const pkg=loadPackage(file)
  assert.equal(pkg.manifest.id,'aster.chromaimpact')
  assert.equal(pkg.manifest.version,version,'wrong package '+file)
  const dir=root+version+'/'
  fs.mkdirSync(dir,{recursive:true})
  for(const [name,bytes] of pkg.assets)if(/\.(mp3|wav)$/i.test(name))names.set(digest(bytes),path.basename(name))
  const store=new MemoryFS(),handles=new Map()
  const log={version,wasm:digest(pkg.wasm),scenes:{},inputs:[]}
  let at=0,current,frame,song
  const host=new Host(pkg,{width:480,height:480,maxTouchPoints:5,clock:()=>step(at*1000/fps),
    catalog:[pkg],deviceProfile:{board:'osptek-p4-st7102'},memoryStorage:store,
    send:m=>{
      if(m.type!=='audio')return
      let name=handles.get(m.handle)
      if(m.data){
        const sha=digest(m.data)
        name=names.get(sha)||sha.slice(0,12)+'.wav'
        if(recordAudio)sounds.set(name,Buffer.from(m.data))
      }
      if(m.op==='start')song=name
      if(m.op==='effect-load')handles.set(m.handle,name)
      if(current&&(m.op==='effect'||m.op==='effect-unload')){
        const cue={at:data.frames,frame,section:current.id,op:m.op,handle:m.handle,name,
          pitch:m.desc?.pitch??65536,gain:m.desc?.gain??65536}
        if(m.op==='effect')log.scenes[current.id].cues.push(cue)
        if(recordAudio)data.audio.push(cue)
      }
      if(m.op==='effect-unload')handles.delete(m.handle)
    }})
  // Save the actual simulator canvas. Only individual keyframes need PNGs.
  const png=host.screen.toBuffer.bind(host.screen)
  host.screen.toBuffer=()=>null
  host.start()
  const tick=(n=1)=>{for(let i=0;i<n;i++){host.tick();at++}}
  function key(code,pressed){log.inputs.push([at,code,pressed]);host.input({type:'key',code,pressed})}
  function tap(x,y,n=6){
    log.inputs.push([at,x,y])
    for(const action of [1,3])host.input({type:'touch',x,y,action})
    tick(n)
  }
  tick(8);tap(92,265);tap(336,173);tap(240,421)
  const saved=[...store.nodes].find(([k])=>k.endsWith('.sav'))?.[1].data
  assert(saved&&saved.readInt32LE(saved.length-24)===3,'Shion not selected')
  tap(164,427,33)
  assert.equal(song,'district1.mp3')
  function begin(action){
    current=null
    tap(444,24);tap(242,346,32)
    if(action.move){
      const k=action.move<0?30:32
      key(k,true);tick(Math.abs(action.move));key(k,false)
      tick(11)
    }
    log.scenes[action.id]={cues:[],screens:[]}
    current=action
  }
  function advance(n){
    frame=n
    for (const k of current.input[n]||[]){
      if(typeof k==='number'){key(k,true);key(k,false)}
      else key(+k.slice(1),k[0]==='+')
    }
    tick()
  }
  function snapshot(id){
    const name=dir+current.id+'-'+String(id).padStart(2,'0')+'.png'
    fs.writeFileSync(name,png('image/png'))
    log.scenes[current.id].screens.push(name)
  }
  function finish(){
    current=null
    const d=host.diagnostics()
    assert(!d.trap);assert(d.handles.effect<=4)
    for(const [name,scene] of Object.entries(log.scenes))
      assert(scene.cues.length,name+' had no sound effects')
    Object.assign(log,{simFrames:d.frame,presents:d.presents,peak:d.guestPeakBytes,trap:d.trap})
    host.stop()
    data.apps.push(log)
    console.log('v'+version,d.frame+' simulator frames',Object.entries(log.scenes).map(([id,s])=>id+'='+s.cues.length).join(' '))
  }
  return {screen:host.screen,dir,begin,advance,finish,snapshot,version,log}
}

// Native pixels in the sheets; frame numbers are source ticks, before slowdown.
function sheet(action,p) {
  const w=400,h=260,gap=9
  const c=createCanvas(5*(w+gap)+gap,4*(h+gap+27)+68),g=c.getContext('2d')
  g.fillStyle='#0d0b1b';g.fillRect(0,0,c.width,c.height)
  g.fillStyle='#d9c1ff';g.font='bold 24px "Microsoft YaHei"'
  g.fillText('紫苑    /    '+action.label+'    ·    '+action.keys,15,39)
  g.textAlign='right';g.font='17px Consolas';g.fillStyle='#eee9d4'
  g.fillText('SHION     '+p.version+'     /     30 FPS',c.width-18,37)
  g.textAlign='left'
  return {
    put(n){
      const i=action.sample.indexOf(n)
      if(i<0)return
      const x=gap+(i%5)*(gap+w),y=64+Math.floor(i/5)*(h+gap+27)
      g.fillStyle='#201934';g.fillRect(x,y,w,27)
      g.fillStyle='#ecdfff';g.font='bold 16px Consolas'
      g.fillText('F '+String(n).padStart(2,'0'),x+9,y+19)
      g.fillStyle='#89dbe7';g.font='15px Consolas'
      g.fillText('+'+step(1000*n/fps)+' ms',x+80,y+19)
      if(action.input[n]){
        g.fillStyle='#ffdf50';g.font='bold 14px "Microsoft YaHei"'
        g.fillText(action.input[n].map(k=>({36:'J',57:'空格',22:'U',38:'L','+32':'D','-32':'松开 D',
          '+36':'按住 J','-36':'松开 J'})[k]).join(' + '),x+265,y+19)
      }
      g.drawImage(p.screen,28,78,w,h,x,y+27,w,h)
    },
    save(){fs.writeFileSync(p.dir+action.id+'.png',c.toBuffer('image/png'))}
  }
}

let encoder,ready
function start() {
  encoder=spawn(ffmpeg,['-v','error','-y','-f','rawvideo','-s','960x520','-pix_fmt','rgba','-r',String(fps),
    '-i','pipe:0','-an','-c:v','libx264','-preset','fast','-crf','14','-pix_fmt','yuv420p',root+'compare.mp4'],
    {stdio:['pipe','ignore','inherit'],windowsHide:true})
  ready=once(encoder,'close')
}
const screen=createCanvas(960,520)
function layout(pair,action,frame,slow){
  const g=screen.getContext('2d')
  g.fillStyle='#100c20';g.fillRect(0,0,960,40)
  for(let i=0;i<2;i++){
    const x=i*480,accent=i?'#d9baff':'#bcb7d2'
    g.fillStyle=accent;g.fillRect(x+13,10,4,18)
    g.fillStyle='#fff9e6';g.font='bold 19px Consolas';g.fillText(pair[i].version,x+27,26)
    g.font='bold 16px "Microsoft YaHei"';g.fillStyle=accent;g.fillText('紫苑',x+96,25)
    g.fillStyle='#fff9e6';g.fillText(action.label,x+173,25)
    g.font='15px "Microsoft YaHei"';g.fillStyle='#b8b5d0';g.fillText(action.keys,x+262,25)
    g.fillStyle=slow?'#ffe45d':'#28233e';g.fillRect(x+397,7,68,24)
    g.font='bold 16px Consolas';g.fillStyle=slow?'#160c21':'#dad9e7'
    g.fillText(slow?'0.5x':'1.0x',x+413,25)
    g.fillStyle=i?'#bb8fff':'#847c9b';g.fillRect(x,38,Math.ceil(480*(frame+1)/action.len),2)
    g.drawImage(pair[i].screen,x,40)
  }
}

async function run() {
  const actors=oldOnly?[player(oldFile,'1.2.1',true)]:
    movie?[player(oldFile,'1.2.1',false),player(liveFile,'1.2.2',true)]:[player(liveFile,'1.2.2',true)]
  if(movie)start()
  for(const action of inputs){
    const entry={name:action.id,first:data.frames,source:action.len,keys:action.input,halfSpeed:action.slow}
    const sheets=actors.map(p=>sheet(action,p))
    for(const p of actors)p.begin(action)
    for(let n=0;n<action.len;n++){
      const slow=action.slow.some(([a,b])=>n>=a&&n<=b),repeat=slow?2:1
      for(let i=0;i<actors.length;i++){
        actors[i].advance(n)
        sheets[i].put(n)
        if(action.sample.includes(n)&&action.sample.indexOf(n)%3===1)actors[i].snapshot(n)
      }
      if(movie){
        layout(actors,action,n,slow)
        const b=Buffer.from(screen.data())
        for(let j=0;j<repeat;j++)if(!encoder.stdin.write(b))await once(encoder.stdin,'drain')
      }
      data.frames+=repeat
    }
    for(const page of sheets)page.save()
    entry.last=data.frames-1;data.sections.push(entry)
    console.log(action.id,'screen frames',entry.first,'to',entry.last)
  }
  for(const p of actors)p.finish()
  if(movie) {
    assert.deepEqual(actors[0].log.inputs,actors[1].log.inputs)
    assert.notEqual(actors[0].log.wasm,actors[1].log.wasm)
    await mix()
  }
  fs.writeFileSync(root+(movie?'comparison':actors[0].version+'/report')+'.json',JSON.stringify(data,null,2))
}

// Render the new package's voices precisely at their displayed event frames.
// Keep native mix pitch on held frames and use one continuous training score.
async function mix(){
  encoder.stdin.end()
  const [rc]=await ready
  assert.equal(rc,0)
  const hz=48000,samples=hz/fps
  const cache=new Map()
  function pcm(name){
    if(!cache.has(name)){
      assert(sounds.has(name),'missing audio '+name)
      const b=execFileSync(ffmpeg,['-v','error','-i','pipe:0','-f','f32le','-ac','2','-ar',
        String(hz),'pipe:1'],{input:sounds.get(name),maxBuffer:60e6,windowsHide:true})
      cache.set(name,new Float32Array(b.buffer,b.byteOffset,b.byteLength/4))
    }
    return cache.get(name)
  }
  const mix=new Float32Array(data.frames*samples*2),music=pcm('district1.mp3')
  const base=Math.round(1.5*hz)
  for(let i=0;i<mix.length;i++)mix[i]=music[(i+2*base)%music.length]*.65
  const events=[],voices=new Map()
  for (const a of data.audio){
    if(voices.has(a.handle)){voices.get(a.handle).end=a.at;voices.delete(a.handle)}
    if(a.op!=='effect')continue
    const e={...a,end:data.sections.find(s=>s.name===a.section).last+1}
    events.push(e);voices.set(a.handle,e)
  }
  for (const e of events){
    const clip=pcm(e.name),pitch=e.pitch/65536,gain=e.gain/65536*.8,offset=e.at*samples
    const n=Math.min((e.end-e.at)*samples,Math.floor((clip.length/2-1)/pitch))
    for(let i=0;i<n;i++){
      const t=i*pitch,x=Math.floor(t),f=t-x
      for(let ch=0;ch<2;ch++){
        const index=2*x+ch
        mix[2*(offset+i)+ch]+=(clip[index]*(1-f)+clip[index+2]*f)*gain*Math.min(1,(n-i)/92)
      }
    }
  }
  let peak=0
  for(let j=0;j<mix.length;j++){
    mix[j]*=Math.min(1,j/(hz*.11),(mix.length-j)/(hz*.72))
    peak=Math.max(peak,Math.abs(mix[j]))
  }
  assert(peak>.01)
  for(let j=0;j<mix.length;j++)mix[j]*=.90/peak
  const dest='dist/Shion-Compare.mp4'
  execFileSync(ffmpeg,['-y','-v','error','-i',root+'compare.mp4','-f','f32le','-ar',String(hz),
    '-ac','2','-i','pipe:0','-map','0:v:0','-map','1:a:0','-c:v','copy','-c:a','aac','-b:a','192k',
    '-movflags','+faststart',dest],{input:Buffer.from(mix.buffer),windowsHide:true})
  console.log(dest,data.frames+' frames',events.length+' cue plays',fs.statSync(dest).size+' bytes')
}
run().catch(e=>{if(encoder)encoder.stdin.end();console.error(e);process.exitCode=1})
