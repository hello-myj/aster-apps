// Indexed RGB565 pages. Each page is self-contained and seekable on SD.
// Quantize from a histogram of actual device colours, preserving rare lights.
const fs=require('node:fs'),{PNG}=require('../../../aster-sim/node_modules/pngjs')
process.chdir(require('node:path').resolve(__dirname,'..'))
function encode(f,cols,rows,name,height){
 const im=PNG.sync.read(fs.readFileSync('art/'+f+'.png'))
 const portraits=name==='memories'&&f==='roads'?PNG.sync.read(fs.readFileSync('art/locals.png')):null
 const pages=[]
 const width=480
 for(let id=0;id<cols*rows;id++){
   const x0=Math.round(im.width*(id%cols)/cols)+3,y0=Math.round(im.height*Math.floor(id/cols)/rows)+3
   const w=im.width/cols-6,h=im.height/rows-6
   const out=Buffer.alloc(512+width*height),pixels=new Uint16Array(width*height),freq=new Uint32Array(65536)
   for(let y=0,i=0;y<height;y++)for(let x=0;x<width;x++,i++){
     const a=(Math.floor((y+.5)*h/height+y0)*im.width+Math.floor((x+.5)*w/width+x0))*4
     let r=im.data[a],g=im.data[a+1],b=im.data[a+2]
     if(portraits){
       // Album layout: a larger version of the resident sprite on the same street.
       const sx=x-((id&1)?-65:65),sy=y+27
       const u=Math.floor((sx-240)*1.2+256),v=Math.floor(sy*1.2)
       const p=4*((Math.floor(id/3)*512+v)*1536+id%3*512+u)
       if(u>=0&&u<512&&v<512&&portraits.data[p+3]>148){
         r=portraits.data[p];g=portraits.data[p+1];b=portraits.data[p+2]
       }else{
         r=r*.59+15;g=g*.57+9;b=b*.66+20
       }
     }
     const p=((r>>3)<<11)|((g>>2)<<5)|(b>>3)
     pixels[i]=p;freq[p]++
   }
   let colors=[]
   for(let p=0;p<freq.length;p++)if(freq[p])colors.push([p>>11<<3,(p>>5&63)<<2,(p&31)<<3,p,Math.pow(freq[p],.62)])
   function box(colors){
     const span=[0,1,2].map(k=>{let lo=255,hi=0;for(const c of colors){lo=Math.min(lo,c[k]);hi=Math.max(hi,c[k])}return hi-lo})
     const axis=span.indexOf(Math.max(...span))
     const mass=colors.reduce((s,c)=>s+c[4],0)
     return {colors,axis,mass,score:span[axis]*Math.sqrt(mass)}
   }
   let table=[box(colors)]
   while(table.length<256){
     table.sort((a,b)=>b.score-a.score)
     let {colors:c,axis:k,mass}=table.shift()
     c.sort((a,b)=>a[k]-b[k])
     let s=0,i=0
     while(i<c.length-1&&s<mass/2)s+=c[i++][4]
     table.push(box(c.slice(0,i)),box(c.slice(i)))
   }
   const map=new Uint8Array(65536)
   for(let j=0;j<256;j++){
     let {colors:c,mass}=table[j]
     const [r,g,b]=[0,1,2].map(k=>Math.round(c.reduce((s,v)=>s+v[k]*v[4],0)/mass/(k===1?4:8)))
     out.writeUInt16LE((r<<11)|(g<<5)|b,j*2)
     for(const p of c)map[p[3]]=j
   }
   for(let j=0;j<pixels.length;j++)out[j+512]=map[pixels[j]]
   pages.push(out)
 }
 const data=Buffer.concat(pages)
 fs.writeFileSync('res/'+name+'.bin',data)
 console.log(name,im.width,im.height,data.length)
}
encode('daybreak',1,4,'daybreak',120)
if(process.argv.includes('--daybreak'))process.exit(0)
encode('roads',3,2,'roads',480)
encode('paths',3,2,'paths',320)
if(fs.existsSync('art/memories.png'))encode('memories',2,3,'memories',320)
else encode('roads',3,2,'memories',320)
