'use strict'
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict')
const root=path.resolve(__dirname,'../..')
const dir=path.join(root,'build/scenery')
const {W,H,Model}=require('./model.cjs')
const {harbor}=require('./harbor.cjs')
const {grove}=require('./grove.cjs')
const {valley}=require('./valley.cjs')
const {bay}=require('./bay.cjs')
const {frost}=require('./frost.cjs')
const {ridge}=require('./ridge.cjs')
const regions=[harbor,grove,valley,bay,frost,ridge]
const exportName=path.join(root,'res/scenery.bin')
function rgb(c){return [(c>>11)*255/31,(c>>5&63)*255/63,(c&31)*255/31].map(Math.round)}
function rgb565(c){return Math.round((c>>16)*31/255)<<11|Math.round((c>>8&255)*63/255)<<5|Math.round((c&255)*31/255)}
const delta=(a,b)=>(a[0]-b[0])**2+.98*(a[1]-b[1])**2+.84*(a[2]-b[2])**2
function encode(images){
  const count=new Map()
  for(const img of images)for(const c of img)if(c){
    const word=rgb565(c)
    count.set(word,(count.get(word)||0)+1)
  }
  // Weighted farthest-first centers preserve rare saturated accents.
  const colors=[...count].map(([word,hits])=>({word,color:rgb(word),weight:hits**.5,dist:Infinity,match:0}))
  const lut=Buffer.alloc(512)
  let next=colors.reduce((a,b)=>a.weight>b.weight?a:b)
  for(let i=1;i<=255;i++){
    lut.writeUInt16LE(next.word,i*2)
    const cc=next.color
    let worst=0
    for(const c of colors){
      const d=delta(c.color,cc)
      if(d<c.dist){c.dist=d;c.match=i}
      if(c.dist*c.weight>worst){worst=c.dist*c.weight;next=c}
    }
    if(!worst)break
  }
  const map=new Map(colors.map(c=>[c.word,c.match]))
  return Buffer.concat([lut,...images.map(img=>Buffer.from(img.map(c=>c&&map.get(rgb565(c)))))])
}
const bytes=512+W*H*12
function inspect(buf,id){
  assert.equal(buf.length,bytes)
  assert.equal(buf.readUInt16LE(0),0)
  const palette=Array.from({length:256},(_,i)=>rgb(buf.readUInt16LE(i*2)))
  const swatch=Array.from({length:12},(_,i)=>buf.subarray(512+i*W*H,512+(i+1)*W*H))
  const dims=swatch.map((img,id)=>{
    let l=W,r=0,t=H,b=0
    for(let j=0;j<img.length;j++)if(img[j]){
      const x=j%W,y=Math.floor(j/W)
      l=Math.min(l,x);r=Math.max(r,x);t=Math.min(t,y);b=Math.max(b,y)
    }
    assert(l>=1&&r<=W-2&&t>=1&&b<=H-2&&b>=H-4,JSON.stringify({id,l,r,t,b}))
    return [l,t,r-l+1,b-t+1].join(',')
  })
  return {palette,swatch,dims}
}
function imageType(){
  const sim=process.env.ASTER_SIM_ROOT||path.resolve(root,'../../aster-sim')
  const {PNG}=require(require.resolve('pngjs',{paths:[sim,__dirname]}))
  return PNG
}
function preview({palette,swatch,dims},id){
  const PNG=imageType()
  const s=2,cols=4,view=new PNG({width:(W+9)*cols*s,height:(H+8)*3*s})
  for(let y=0;y<view.height;y++)for(let x=0;x<view.width;x++){
    const i=Math.floor(x/s),j=Math.floor(y/s),a=i%(W+9)-4,b=j%(H+8)-3
    const n=Math.floor(i/(W+9))+cols*Math.floor(j/(H+8))
    const index=a<0||a>=W||b<0||b>=H?0:swatch[n][a+b*W]
    const color=index?palette[index]:b>=H-1?[38,63,87]:id===3?[40,45,93]:[152,196,219]
    view.data.set([...color,255],(x+y*view.width)*4)
  }
  fs.mkdirSync(dir,{recursive:true})
  fs.writeFileSync(path.join(dir,'region'+id+'.png'),PNG.sync.write(view))
  fs.writeFileSync(path.join(dir,'region'+id+'.txt'),dims.join('\n')+'\n')
}
function overview(all){
  const PNG=imageType(),cols=12
  const view=new PNG({width:cols*W,height:6*H})
  const colors=[[135,205,237],[249,191,126],[154,203,183],[43,44,91],[130,170,205],[248,179,141]]
  for(let row=0;row<6;row++){
    const {palette,swatch}=inspect(all.subarray(row*bytes,(row+1)*bytes),row)
    for(let j=0;j<H;j++)for(let col=0;col<cols;col++)for(let i=0;i<W;i++){
      const idx=swatch[col][j*W+i]
      const c=idx?palette[idx]:j>=H-2?[26,40,71]:colors[row]
      view.data.set([...c,255],((row*H+j)*view.width+col*W+i)*4)
    }
  }
  fs.writeFileSync(path.join(dir,'all.png'),PNG.sync.write(view))
}
function assemble(id){
  assert(Number.isInteger(id)&&id>=0&&id<regions.length,'--region expects 0 through 5')
  const art=regions[id].map((f,i)=>{
    const m=new Model(id,id*100+i)
    f(m)
    return m.frame()
  })
  assert.equal(art.length,12)
  const buf=encode(art)
  const data=inspect(buf,id)
  if(!process.argv.includes('--no-preview'))preview(data,id)
  return buf
}
const only=process.argv.indexOf('--region')
if(only!==-1)assemble(Number(process.argv[only+1]))
else{
  assert.equal(regions.length,6)
  const all=Buffer.concat(regions.map((_,i)=>assemble(i)))
  if(!process.argv.includes('--no-preview'))overview(all)
  if(process.argv.includes('--check'))assert(all.equals(fs.readFileSync(exportName)),'Rebuild scenery.bin from the current models')
  else {
    fs.mkdirSync(path.dirname(exportName),{recursive:true})
    fs.writeFileSync(exportName,all)
  }
  console.log(exportName,all.length)
}
