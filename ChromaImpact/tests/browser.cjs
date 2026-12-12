// Run the HTML host against a real package using a deterministic, in-memory DOM.
'use strict'
const assert = require('node:assert/strict')
const vm = require('node:vm')
const { pack } = require('../tools/browser.cjs')
const page = pack(process.argv[2])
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
    getBoundingClientRect: () => ({left:0,top:0,width:480,height:480})
  })
  return dom.get(id)
}
get('package').textContent = page.split('id="package">')[1].split('</script>')[0]
const listen = (k, fn) => { listeners[k] = fn }
const context = vm.createContext({
  AudioContext, window: {addEventListener: listen, AudioContext},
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
async function test() {
  await evaluate(source)
  assert.equal(get('note').textContent, '')
  tick(10)
  assert(presents > 0 && data.length === 480*480*4)
  assert(new Set(new Uint32Array(data.buffer)).size >= 8, 'blank title')
  evaluate('const calls = [], dispatch = send; send = (...args) => { calls.push(args); dispatch(...args) }')
  key('keydown','Enter'); key('keyup','Enter')
  tick(10)
  assert(evaluate('calls.some(([type,key,val])=>type===4&&key===28&&val===1)'))
  if (evaluate('namespace.includes("chromaimpact")')) assert(store.size > 0, 'Enter starts a campaign')
  if (evaluate('assets.has("/assets/res/paths.bin")||assets.has("/assets/res/encore.bin")')) {
    touch('down',1,440,28); touch('up',1,440,28); tick(5)
    assert.equal(store.size,2,'story and combat checkpoints')
  }
  touch('down',1,54,421); touch('down',2,413,410)
  assert.equal(evaluate('slots[0].x + "/" + slots[1].x'), '54/413')
  touch('up',2,413,410); touch('up',1,54,421)
  key('keydown','KeyA'); key('keydown','KeyJ'); key('keydown','Space'); tick(4)
  assert.equal(evaluate('calls.filter(e=>e[0]===4).slice(-3).map(e=>e[1]).join(",")'), '30,36,57')
  key('keydown','ArrowLeft'); key('keyup','KeyA')
  assert.equal(evaluate('calls.filter(e=>e[0]===4&&e[1]===30).length'),1)
  await new Promise(resolve => setImmediate(resolve))
  assert(audioStarts.includes(1),'music')
  touch('down',3,150,411)
  listeners.blur()
  assert(evaluate('paused && !held.size && !slots[0] && !slots[1] && ac.state==="suspended"'))
  const old = presents
  tick(10)
  assert.equal(presents,old)
  listeners.focus()
  tick(12)
  assert(!evaluate('paused'))
  // Host I/O smoke test independent of the app's menu order.
  evaluate(`saveFile({name:'/data/offline-test', data:new Uint8Array([0, 45, 255])}); saves.clear()`)
  assert.equal(evaluate("readSave('/data/offline-test').join(',')"), '0,45,255')
  console.log('Offline package OK', {presents, htmlBytes:Buffer.byteLength(page)})
}
test().catch(e => { console.error(e); process.exitCode=1 })
