// Compile the original PNG sheets into RGB565 pages, a 565+A8 atlas and an ASTI icon.
const fs=require('node:fs'),{PNG}=require('../../../aster-sim/node_modules/pngjs')
process.chdir(require('node:path').resolve(__dirname,'..'))
const read=n=>PNG.sync.read(fs.readFileSync('art/'+n+'.png'))
const cover=read('cover'),album=read('album'),tokens=read('tokens'),cat=read('cat')
function compile(img,x,y,side,size,alpha=false) {
  const b=Buffer.alloc(size*size*(alpha?3:2))
  const k=Math.ceil(side/size)*2, unit=side/size/k
  for(let i=0;i<size*size;i++){
    let r=0,g=0,bl=0,a=0
    for(let v=0;v<k;v++) for(let u=0;u<k;u++){
      const j=4*(Math.floor(y+((i/size|0)*k+v+.5)*unit)*img.width+Math.floor(x+(i%size*k+u+.5)*unit))
      const w=img.data[j+3]
      a+=w;r+=w*img.data[j];g+=w*img.data[j+1];bl+=w*img.data[j+2]
    }
    const c=(r/a>>3)<<11|(g/a>>2)<<5|(bl/a>>3)
    b.writeUInt16LE(c,2*i)
    if(alpha) b[size*size*2+i]=a/(k*k)<30?0:Math.round(a/(k*k))
  }
  return b
}
const cell=(img,i,n,alpha=false,pad=0)=>compile(img,i%3*512+pad,(i/3|0)*512+pad,512-2*pad,n,alpha)
for(const sheet of [album,cat,tokens]) if(sheet.width!==1536||sheet.height!==1024)throw Error('Unexpected dimensions')
const six=fn=>Array.from({length:6},(_,i)=>fn(i))
fs.writeFileSync('res/pages.bin',Buffer.concat([compile(cover,0,0,cover.width,480),...six(i=>cell(album,i,480,false,3))]))
fs.writeFileSync('res/sprites.bin',Buffer.concat([
  ...six(i=>cell(tokens,i,56,true)), ...six(i=>cell(cat,i,88,true)),
  ...six(i=>cell(album,i,126,false,3)),compile(cover,0,0,cover.width,126)]))
const icon=compile(cover,190,306,592,64),h=Buffer.alloc(16)
h.write('ASTI');h.writeUInt16LE(1,4);h.writeUInt16LE(64,6);h.writeUInt16LE(64,8);h[10]=3;h.writeUInt32LE(icon.length,12)
fs.writeFileSync('res/icon.bin',Buffer.concat([h,icon]))
