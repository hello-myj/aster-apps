// Test the shipped HTML directly. Browser harness adapted from ChromaImpact.
'use strict'
const assert = require('node:assert/strict')
const vm = require('node:vm')
const page = require('node:fs').readFileSync(require('node:path').join(__dirname,'../dist/Play.html'),'utf8')
const source = page.split('<script>')[1].split('</script>')[0]
const dom = new Map()
const listeners = {}, audioStarts = []
class AudioContext {
  constructor() { this.state = 'running'; this.currentTime = 0 }
  async decodeAudioData(data) { assert(data.byteLength>100); return {duration:1} }
  async suspend() { this.state='suspended' }
  async resume() { this.state='running' }
  createBufferSource() {
    return {playbackRate:{},connect(){},disconnect(){},stop(){},
      start(){audioStarts.push(this.playbackRate.value)}}
  }
  createGain() { return {connect(){},disconnect(){},gain:{setTargetAtTime(){}}} }
}
let now = 0, callback, presents = 0, data
const store = new Map()
const surface = {
  createImageData: (w,h) => ({data: new Uint8ClampedArray(w*h*4)}),
  putImageData: bitmap => { presents++; data = bitmap.data }
}
const get = id => {
  if (!dom.has(id)) dom.set(id, {
    textContent: '', classList: {remove(){}, toggle(){}},
    setAttribute(){}, remove(){}, focus(){}, setPointerCapture(){},
    getContext: () => surface,
    getBoundingClientRect: () => ({left:0,top:0,width:460,height:460})
  })
  return dom.get(id)
}
get('package').textContent = page.split('id="package">')[1].split('</script>')[0]
const listen = (k, fn) => { listeners[k] = fn }
const context = vm.createContext({
  AudioContext, window: {addEventListener: listen, AudioContext,
    location: {hash:process.argv.includes('--compat')?'#compat':''}},
  document: {getElementById: get, addEventListener: listen, fullscreenEnabled:false},
  localStorage: {getItem: k => store.get(k) ?? null, setItem:(k,v)=>store.set(k,v)},
  console, TextDecoder, btoa, atob,
  performance: {now: () => now}, requestAnimationFrame: fn => {callback=fn}
})
const evaluate = s => vm.runInContext(s, context)
const tick = n => { for (let i=0;i<n;i++) callback(now+=34) }
const key = (type,code) => listeners[type]({type,code,preventDefault(){}})
const touch = (type,pointerId,clientX,clientY) =>
  get('screen')['onpointer'+type]({type:'pointer'+type,button:0,pointerId,clientX,clientY})

const tap=(x,y)=>{touch('down',1,x,y);tick(1);touch('up',1,x,y);tick(4)}
const settle=()=>new Promise(resolve=>setImmediate(resolve))
async function test(){
  await evaluate(source)
  assert.equal(get('note').textContent,'')
  const mode=evaluate('typeof WebAssembly !== "undefined" && app.memory instanceof WebAssembly.Memory')?'WebAssembly':'JavaScript'
  if(process.argv.includes('--compat'))assert.equal(mode,'JavaScript')
  if(process.argv.includes('--tour')){
    const replay=require('../build/replay460.json')
    let j=0
    for(let i=0;i<replay.frames;i++){
      while(replay.events[j]?.frame===i){
        const e=replay.events[j++]
        touch(['','down','move','up'][e.action],1,e.x,e.y)
      }
      tick(1)
    }
    const latest=[...store.values()].map(x=>Buffer.from(x,'base64'))
      .sort((a,b)=>b.readUInt32LE(4)-a.readUInt32LE(4))[0]
    assert.deepEqual([...latest.subarray(12,30)],Array(18).fill(3))
    assert.equal(get('note').textContent,'')
    console.log(mode,'18 levels, 54 stars,',j,'events, save SHA256',require('node:crypto').createHash('sha256').update(latest).digest('hex'))
    return
  }
  tick(10)
  assert(presents>0 && data.length===460*460*4)
  assert(new Set(new Uint32Array(data.buffer)).size>300)
  tap(390,410);await settle()
  assert(evaluate('music.file.endsWith("0.mp3")'))
  tap(104,402);assert(evaluate('music.held'))
  tap(104,402);await settle()
  assert(evaluate('music.node'))
  tap(267,403);tick(6)
  assert.equal(store.size,0)
  tap(425,35);tap(34,35)
  key('keydown','Enter');tick(6);await settle()
  assert(evaluate('music.file.endsWith("1.mp3")'))
  assert.equal(store.size,1)
  touch('down',1,146,106);touch('down',2,305,106)
  assert.equal(evaluate('pointer'),1)
  touch('move',1,202,106);tick(2);touch('up',1,258,106);tick(17)
  assert.equal(store.size,2)
  await settle()
  assert(audioStarts.some(p=>p!==1))
  const last=Buffer.from(store.get('aster.tidalrecords:/data/tide0.sav'),'base64')
  assert.equal(last.readUInt32LE(48),1)
  touch('down',1,146,106);listeners.blur()
  assert(evaluate('paused && pointer===null && ac.state==="suspended"'))
  const n=presents;tick(9);assert.equal(presents,n)
  listeners.focus();tick(10)
  assert(evaluate('!paused'))
  tap(230,225)
  tap(427,35);tap(209,408)
  tap(390,409);tap(396,400);tap(115,125);tap(229,415);tick(20)
  await settle()
  assert.equal(get('note').textContent,'')
  console.log('Offline',mode,'verified',presents,audioStarts.length,store.size)
}
test().catch(err=>{console.error(err);process.exitCode=1})
