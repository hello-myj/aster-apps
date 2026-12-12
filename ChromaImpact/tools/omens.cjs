// Compile four transparent key images to premultiplied RGB565 cutouts.
// Pixel 0 is transparent, opaque black is encoded as 1, like the actor atlas.
'use strict'
const fs=require('node:fs'),path=require('node:path')
const {PNG}=require('../../../aster-sim-4e3835f/node_modules/pngjs')
process.chdir(path.resolve(__dirname,'..'))
const art=PNG.sync.read(fs.readFileSync('art/omens.png'))
if(art.width!==1254||art.height!==1254)throw Error('Unexpected emblems sheet')
const cells=[[4,1,627,594,150],[619,14,1254,591,176],[0,592,617,1252,158],[618,643,1254,1159,64]]
const frames=cells.map(([left,top,right,bottom,n])=>{
  const px=Buffer.alloc(n*n*2)
  const scale=Math.max(right-left,bottom-top)/n
  for(let y=0;y<n;y++)for(let x=0;x<n;x++){
    let w=0,r=0,g=0,b=0
    for(let i=0;i<5;i++)for(let j=0;j<5;j++){
      const a=Math.floor((right+left)*.5+(x-n*.5+(i+.5)/5)*scale)
      const c=Math.floor((bottom+top)*.5+(y-n*.5+(j+.5)/5)*scale)
      if(a<left||a>=right||c<top||c>=bottom)continue
      const p=(a+c*art.width)*4,h=art.data[p+3]
      r+=h*art.data[p];g+=h*art.data[p+1];b+=h*art.data[p+2];w+=h
    }
    if(w>=25*116)px.writeUInt16LE(((r/w>>3)<<11|(g/w>>2)<<5|(b/w>>3))||1,2*(x+n*y))
  }
  return px
})
const raw=Buffer.concat(frames)
fs.writeFileSync('res/omens.bin',raw)
console.log('4 mobile emblems',raw.length)
