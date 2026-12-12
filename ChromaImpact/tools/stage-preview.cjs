// Run the same stage renderer in standalone WASM; exercise pitch and shake bounds.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict')
const {execFileSync}=require('node:child_process')
const {PNG}=require('../../../aster-sim/node_modules/pngjs')
process.chdir(path.resolve(__dirname,'..'))
fs.mkdirSync('build',{recursive:true})
const sdk=process.env.ASTER_WASI_SDK||'../../aster-sdk/build/windows-downloads/wasi-sdk-app'
const cc=path.join(sdk,'bin',process.platform==='win32'?'clang.exe':'clang')
execFileSync(cc,['--target=wasm32-unknown-unknown','-O3','-Wall','-Wextra','-Werror',
  '-mbulk-memory','-ffreestanding','-nostdlib','-Wl,--no-entry','-Wl,--allow-undefined',
  '-Wl,--export=stage_init','-Wl,--export=stage_draw','-Wl,--export=__heap_base',
  '-I../../aster-sdk/include','-I../../aster-sdk/lib/aster','src/stage.c','-o','build/preview-stage.wasm'])
const code=new WebAssembly.Module(fs.readFileSync('build/preview-stage.wasm'))
const api=new WebAssembly.Instance(code,{env:{memcpy(a,b,n){mem.copyWithin(a,b,b+n);return a}}}).exports
const base=api.__heap_base.value,pitch=488
api.memory.grow(16)
const mem=new Uint8Array(api.memory.buffer)
const packed=fs.readFileSync('res/city.bin')
const city=new Uint16Array(mem.buffer,base,480*480)
const fb=new Uint16Array(mem.buffer,base+city.byteLength,pitch*480)
const roads=fs.existsSync('res/roads.bin')?fs.readFileSync('res/roads.bin'):null
if(roads)assert.equal(roads.length,6*(512+480*480))
const skyline=384+480*480*3/4,cg=384+480*320*3/4
function place(d,room){
  const a=room===1&&roads?roads:packed
  const size=room===2?320*480:480*480
  const table=a===roads?512:384
  const start=a===roads?d*(512+480*480):room===2?9*skyline+(2*d+1)*cg:skyline*(d+2)
  for(let p=0;p<size;p++){
    const idx=a===roads?a[start+table+p]:(a.readUIntLE(start+table+3*(p>>2),3)>>(6*(p&3)))&63
    city[p]=a.readUInt16LE(start+idx*2)
  }
  city.fill(0xf800,size)
  api.stage_init(d,room,city.byteOffset)
}
function view(cam,dx=0,dy=0,t=814){
  // Choose two different fill values; no dependence on a reserved ink color.
  fb.fill(0xf800)
  api.stage_draw(fb.byteOffset,pitch,cam,t,dx,dy)
  const first=fb.slice()
  fb.fill(0x07e0)
  api.stage_draw(fb.byteOffset,pitch,cam,t,dx,dy)
  for(let i=0;i<fb.length;i++){
    let y=Math.floor(i/pitch)
    if(y<45||y>=375||i%pitch>=480){
      assert.equal(fb[i],0x07e0)
      assert.equal(first[i],0xf800)
    }else assert.equal(fb[i],first[i])
  }
}
function picture(file,target=0){
  for(let y=0;y<330;y++)for(let x=0;x<480;x++){
    let c=fb[(45+y)*pitch+x],o=4*(x+target+y*file.width)
    file.data[o]=Math.round((c>>11)*255/31)
    file.data[o+1]=Math.round((c>>5&63)*255/63)
    file.data[o+2]=Math.round((c&31)*255/31)
    file.data[o+3]=255
  }
}
for(let d=0;d<6;d++){
  for(let room=0;room<4;room++){
    place(d,room)
    const end=room===3?960:384
    for(let [cam,dx,dy] of [[0,-7,-7],[end,7,7],[0,7,-7],[end,-7,7]])view(cam,dx,dy,cam*1051+111)
    // The deck directly underfoot must move one whole pixel for each camera
    // pixel, including past the old 384-px boundary on the long route.
    for(const cam of room===3?[0,383,384,589,753,959]:[0,111,230,383]){
      const o=324*pitch
      api.stage_draw(fb.byteOffset,pitch,cam,0,0,0)
      const before=fb.slice(o+1,o+480)
      api.stage_draw(fb.byteOffset,pitch,cam+1,0,0,0)
      assert.deepEqual(before,fb.slice(o,o+479))
    }
    const strip=new PNG({width:1440,height:330})
    for(let i=0;i<3;i++){
      view(i*end/2,0,0,[443,1200,3560][i])
      picture(strip,i*480)
      if(i===1&&room===0){
        const file=new PNG({width:480,height:330})
        picture(file)
        fs.writeFileSync('build/preview-stage'+d+'.png',PNG.sync.write(file))
      }
    }
    fs.writeFileSync('build/preview-stage'+d+'-'+room+'.png',PNG.sync.write(strip))
  }
}
console.log('Stage bounds OK, 24 scenes, 7 cameras each, 108 foot-plane checks. Interior art:',roads?'roads.bin':'city.bin placeholder')
console.log('Test module heap base',base)
