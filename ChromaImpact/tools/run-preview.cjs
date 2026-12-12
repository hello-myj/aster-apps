// Matched playback of the two released WASM binaries. Only real
// menu contacts and A/D key events are sent. No memory reads, scene shortcuts,
// sprite transforms, frame interpolation or writes to the player's profile.
'use strict'
const assert = require('node:assert/strict')
const fs = require('node:fs')
const path = require('node:path')
const { spawn } = require('node:child_process')
const { once } = require('node:events')
const { createCanvas, GlobalFonts } = require('../../../aster-sim/node_modules/@napi-rs/canvas')
const { Host } = require('../../../aster-sim/src/host')
const { MemoryFS } = require('../../../aster-sim/src/memory-fs')
const { loadPackage } = require('../../../aster-sim/src/package')

process.chdir(path.resolve(__dirname, '..'))
const dir = 'build/run-preview'
const baselineVersion = process.argv.includes('--previous')?'1.1.1':'1.1.0'
const baseline = 'dist/ChromaImpact-'+baselineVersion+'.ast'
const current = 'dist/riscv/osptek-p4/aster.chromaimpact.ast'
const dry = process.argv.includes('--baseline-only')
const dest = dry ? dir + '/baseline.mp4' : baselineVersion==='1.1.1'?'dist/RunStyle.mp4':'dist/RunCompare.mp4'
const ffmpeg = process.env.FFMPEG ||
  (process.platform === 'win32' ? '../../aster-sim/.tools/desktop/ffmpeg.exe' : 'ffmpeg')
const packages = [loadPackage(baseline), loadPackage(dry ? baseline : current)]
assert.equal(packages[0].manifest.version, baselineVersion)
assert.equal(packages[1].manifest.version, dry ? baselineVersion : '1.1.2')
fs.mkdirSync(dir, {recursive: true})

const chinese = fs.existsSync('C:/Windows/Fonts/msyhbd.ttc') &&
  GlobalFonts.registerFromPath('C:/Windows/Fonts/msyhbd.ttc', 'ChromaTitles')
const fighters = ['REI', 'RYO', 'SAKU']
const names = ['零', '燎', '朔夜']
const cyan = '#0aebff', pink = '#ff2480', gold = '#ffe023', paper = '#fff9e0'
const colors = [cyan, pink, gold]
const width=960,height=1280
const output = createCanvas(width,height)
const c = output.getContext('2d')
c.imageSmoothingEnabled = false
c.textBaseline = 'middle'
const crop = c.createImageData(304*3,180*3)
const expanded = new Uint32Array(crop.data.buffer)
function panel(image,y){
  // Each game pixel covers an exact 3x3 block. Keep both views fixed so
  // movement, the ground plane and the camera response can be compared.
  const data = new Uint32Array(image.data.buffer)
  for(let v=0,p=0;v<180;v++){
    const start=p
    for(let x=0;x<304;x++){
      const color=data[v*304+x]
      expanded[p++]=color;expanded[p++]=color;expanded[p++]=color
    }
    expanded.copyWithin(p,start,p)
    expanded.copyWithin(p+912,start,p)
    p+=1824
  }
  c.putImageData(crop,24,y)
}
function box(x, y, w, h, color) {
  c.fillStyle = color
  c.fillRect(x, y, w, h)
}
function label(text, x, y, size, ink=paper) {
  c.fillStyle = ink
  c.font = 'bold ' + size + 'px ' + (chinese ? 'ChromaTitles, ' : '') + 'Arial, sans-serif'
  c.fillText(text, x, y)
}

function begin(pkg, fighter) {
  let ms = 0
  const host = new Host(pkg, {memoryStorage:new MemoryFS(), clock:()=>ms,
    catalog:[pkg], width:480, height:480, deviceProfile:{board:'osptek-p4-st7102'}})
  function tick(count=1) {
    for(let i=0;i<count;i++) {
      host.tick()
      ms += 34
    }
  }
  function tap(x, y) {
    for(const action of [1,3])host.input({type:'touch',x,y,action})
    tick(6)
  }
  function key(code, pressed) { host.input({type:'key',code,pressed}) }
  host.start()
  tick(7)
  tap(99, 267)                 // 角色
  tap(80+160*fighter, 204)
  tap(249, 426)
  tap(174, 427)                // 练习 (the sparring partner remains stationary)
  tick(22)                     // let the arrival banner expire
  return {host, tick, key}
}
function capture(pkg, fighter) {
  const {host, tick, key} = begin(pkg, fighter)
  const ctx = host.screen.getContext('2d')
  const frames = []
  try {
    // Ryo's lower top speed takes a few extra frames to cover the same route.
    // Stop short of both the left world boundary and the practice dummy.
    const leg = fighter === 1 ? 23 : 18
    // Move clear of the training dummy before filming. Neither version is
    // forced to a pose or teleported; the 304px crop omits the dummy and HUD.
    key(30,true)
    tick(fighter===1 ? 11 : 9)
    for(const code of [30,32]) {
      if(code===32)key(code,true)
      for(let i=0;i<leg;i++) {
        tick()
        frames.push(ctx.getImageData(0, 158, 304, 180))
      }
      key(code, false)
    }
    const d = host.diagnostics()
    assert(!d.trap && d.handles.surface === 1 && d.presents >= frames.length)
    return frames
  } finally {
    host.stop()
  }
}
function compose(pair, fighter, index, slow) {
  const accent = colors[fighter]
  box(0,0,width,height,'#0c0a1c')
  box(24,25,9,44,accent)
  label('CHROMA IMPACT',51,46,30)
  label(chinese?'跑步对比':'RUN CYCLE',343,46,25,'#bbb7d7')
  label((chinese ? names[fighter] + '  /  ' : '') + fighters[fighter],566,46,27,accent)
  box(822,21,111,49,accent)
  label(slow?'0.5 ×':'1.0 ×',845,46,25,'#100c20')
  for(let row=0;row<2;row++){
    const y = 88 + 594*row
    box(24,y,912,43,'#241c42')
    box(24,y,9,43,row ? cyan : pink)
    label('v' + packages[row].manifest.version,49,y+21,22)
    const titles = chinese ? ['原动作','新动作'] : ['ORIGINAL','REVISED']
    label(titles[dry ? 0 : row],160,y+21,20,row ? cyan : pink)
    const left = index<pair[row].length/2
    label(left ? 'A   <' : '>   D',865,y+21,22)
    panel(pair[row][index],y+43)
  }
  box(24,1270,Math.round((index+1)/pair[0].length*912),4,accent)
  return Buffer.from(c.getImageData(0,0,width,height).data.buffer)
}

async function main(){
  const temp = dir+'/export.mp4'
  const processVideo = spawn(ffmpeg, ['-hide_banner','-loglevel','error','-y',
    '-f','rawvideo','-pixel_format','rgba','-video_size',width+'x'+height,
    '-framerate','500/17','-i','pipe:0','-an','-c:v','libx264','-preset','veryfast',
    '-crf','14','-pix_fmt','yuv420p','-movflags','+faststart',temp],
    {windowsHide:true,stdio:['pipe','ignore','inherit']})
  const finish = once(processVideo,'close')
  let frames = 0
  for(let fighter=0;fighter<3;fighter++){
    const pair = packages.map(pkg=>capture(pkg,fighter))
    const changed = pair[0].filter((im,i)=>!Buffer.from(im.data.buffer).equals(
      Buffer.from(pair[1][i].data.buffer))).length
    console.log(fighters[fighter],pair[0].length,'frames / version,',changed,'different')
    assert(dry ? changed===0 : changed>0)
    // Half speed duplicates the same frame exactly once. Both rows use the
    // same source index, and no game steps are resimulated for slow-motion.
    for(const slow of [false,true])for(let i=0;i<pair[0].length;i++){
      const pixels=compose(pair,fighter,i,slow)
      if(!slow && [0,11,pair[0].length/2-1,pair[0].length-1].includes(i))
        fs.writeFileSync(dir+'/'+fighters[fighter]+'-'+i+'.png',output.toBuffer('image/png'))
      for(let j=0;j<(slow?2:1);j++){
        if(!processVideo.stdin.write(pixels))await once(processVideo.stdin,'drain')
        frames++
      }
    }
  }
  processVideo.stdin.end()
  const [code] = await finish
  assert.equal(code,0)
  fs.copyFileSync(temp,dest)
  console.log(dest,frames,'frames',frames*34,'ms',fs.statSync(dest).size,'bytes')
}
main().catch(e=>{console.error(e);process.exit(1)})
