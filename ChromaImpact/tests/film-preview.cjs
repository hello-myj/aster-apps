// Record actual Chronicle playback at 30 Hz. Boot each chapter from a private
// in-memory checkpoint and keep the original title instrumental across edits.
// No debug exports, device connections, real save paths or artwork replacements.
'use strict'
const assert=require('node:assert/strict')
const fs=require('node:fs')
const {createHash}=require('node:crypto')
const {crc32}=require('node:zlib')
const {once}=require('node:events')
const {spawn,execFileSync}=require('node:child_process')
const sim=require('../tools/sim-root.cjs')
const {Host}=sim('host'),{MemoryFS}=sim('memory-fs')
const {loadPackage}=sim('package')
process.chdir(require('node:path').resolve(__dirname,'..'))
const ff=process.env.FFMPEG||(process.platform==='win32'?'../../aster-sim/.tools/desktop/ffmpeg.exe':'ffmpeg')
const ast='dist/riscv/osptek-p4/aster.chromaimpact.ast',file='dist/Chronicle.mp4'
const pkg=loadPackage(ast)
assert.match(pkg.manifest.version,/^1\.4\.\d+$/)
const rate=30, hash=b=>createHash('sha256').update(b).digest('hex')
const music='res/audio/title.mp3'
assert(pkg.assets.get(music).equals(fs.readFileSync(music)))
const names=new Map(['rush','crush','snap'].map(k=>[hash(fs.readFileSync('res/audio/'+k+'.wav')),k]))
const cuts=[[0,100,121],[1,100,122],[1,103,116],[2,100,115],[2,103,116],[3,100,128],[4,100,122]]
const events=[]
let frame=0
function session(profile){
  const memoryStorage=new MemoryFS(),voices=new Map()
  let now=0,recording=false
  function send(m){
    if(m.type!=='audio')return
    if(m.op==='effect-load')voices.set(m.handle,names.get(hash(m.data)))
    if(m.op==='effect-unload')voices.delete(m.handle)
    if(m.op==='effect'&&recording){
      const name=voices.get(m.handle)
      assert(name,'unidentified reel cue')
      events.push({name,...m.desc,frame})
    }
  }
  const host=new Host(pkg,{memoryStorage,width:480,height:480,clock:()=>now,catalog:[pkg],
    deviceProfile:{board:'osptek-p4-st7102'},send})
  if(profile)memoryStorage.writeFileSync(require('node:path').join(host.root,'data','night-b.sav'),profile)
  host.screen.toBuffer=()=>null
  host.start()
  for(let i=0;i<7;i++){now=Math.round(i*1000/rate);host.tick()}
  for(const action of [1,3])host.input({type:'touch',action,x:245,y:345,slot:0})
  recording=true
  return {host,tick(i){now=200+Math.round((i+1)*1000/rate);host.tick()}}
}
function fresh(){
  const {host}=session()
  const profile=Buffer.from([...host.storageFs.nodes].find(([k])=>k.endsWith('.sav'))[1].data)
  host.stop()
  assert.equal(profile.length,352)
  assert.equal(profile.readUInt32LE(),0x43520107)
  assert.equal(profile.readInt32LE(73*4),100)
  return profile
}
function checkpoint(seed,d,phase){
  const profile=Buffer.from(seed)
  profile.writeInt32LE(d,33*4)
  profile.writeInt32LE(phase===103?2:0,34*4)
  profile.writeInt32LE(phase===103?5:0,68*4)
  profile.writeInt32LE(phase,73*4)
  profile.writeUInt32LE(crc32(profile.subarray(0,-4)),profile.length-4)
  return profile
}
async function record(){
  const seed=fresh()
  const video=spawn(ff,['-v','error','-f','rawvideo','-pix_fmt','rgba','-s','480x480',
    '-r',String(rate),'-i','pipe:0','-an','-vf','fade=out:st=27.65:d=0.35',
    '-c:v','libx264','-preset','veryfast','-crf','15','-threads','3','-pix_fmt','yuv420p',
    '-f','mp4','-movflags','+empty_moov+frag_keyframe','pipe:1'],
    {windowsHide:true,stdio:['pipe','pipe','inherit']})
  const parts=[],done=once(video,'close')
  video.stdout.on('data',b=>parts.push(b))
  try{
    for(const [d,phase,n] of cuts){
      const {host,tick}=session(checkpoint(seed,d,phase))
      const start=events.length,seen=new Set()
      for(let j=0;j<n;j++){
        tick(j)
        const image=Buffer.from(host.screen.data())
        assert.equal(image.length,480*480*4)
        if(j%10===0)seen.add(hash(image))
        if(!video.stdin.write(image))await once(video.stdin,'drain')
        frame++
      }
      assert.equal(host.diagnostics().trap,null)
      host.stop()
      assert(seen.size>=10,'frozen reel')
      assert.deepEqual(events.slice(start).map(e=>e.name),['rush',phase===103?'crush':'snap'])
      console.log('Chapter',d+1,phase===103?'boss':'opening',n,'frames')
    }
  }finally{video.stdin.end()}
  assert.equal((await done)[0],0)
  return Buffer.concat(parts)
}
function mix(video){
  const duration=frame/rate
  const args=['-v','error','-y','-i','pipe:0','-i',music]
  const filters=['[1:a]aresample=48000,volume=0.61,apad,atrim=duration='+duration+'[bed]']
  const stems=['[bed]']
  for(const [i,e] of events.entries()){
    const start=Math.round(e.frame*48000/rate)
    const frequency=Math.round(e.pitch*22050/65536)
    const label='[s'+i+']'
    args.push('-i','res/audio/'+e.name+'.wav')
    filters.push('['+(i+2)+':a]asetrate='+frequency+',aresample=48000,volume='+(e.gain/65536)+
      ',adelay='+start+'S:all=1'+label)
    stems.push(label)
  }
  filters.push(stems.join('')+'amix=inputs='+stems.length+
    ':normalize=0:duration=first,alimiter=limit=0.89:level=false:latency=true[out]')
  execFileSync(ff,[...args,'-filter_complex',filters.join(';'),'-map','0:v:0','-map','[out]',
    '-c:v','copy','-c:a','aac','-b:a','160k','-movflags','+faststart',file],
    {input:video,windowsHide:true})
  execFileSync(ff,['-v','error','-xerror','-i',file,'-f','null','-'],{windowsHide:true})
  console.log('Chronicle',sim('sdk-compat.json').abi,frame,'frames',duration,'seconds',
    events.length,'in-game effects',fs.statSync(file).size,'bytes',hash(fs.readFileSync(ast)))
}
record().then(mix).catch(err=>{console.error(err);process.exitCode=1})
