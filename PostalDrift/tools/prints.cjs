// Compile the original paintings and voxel projections into seekable P4 pages.
// No canvas, file system or random-number calls are needed while racing.
'use strict'
const fs=require('node:fs'), path=require('node:path'), assert=require('node:assert/strict')
const {pack,verifier}=require('./p4z1.cjs')
const {PNG}=require(require.resolve('pngjs',{paths:[require('./sim-root.cjs').root]}))
process.chdir(path.resolve(__dirname,'..'))
const check=process.argv.includes('--check'), test=check?verifier():null
function emit(name,data) {
  const file='res/'+name+'.bin'
  if(check) assert(fs.readFileSync(file).equals(data),'Out of date: '+file)
  else fs.writeFileSync(file,data)
  console.log(check?'Verified':'Packed',file,data.length)
}
function pages(name,parts) {
  const data=pack(parts)
  if(check)test(parts,data)
  emit(name,data)
}
function split(name,n,size) {
  const data=fs.readFileSync('res/'+name+'.bin')
  assert.equal(data.length,n*size)
  return Array.from({length:n},(_,i)=>data.subarray(i*size,(i+1)*size))
}
function fleet() {
  const cars=split('motors',14,2048+64*128*112)
  // One full bank at a time for the player. During races only 17 poses of
  // the other driver are possible, so keep those together in a small page.
  const rivals=cars.slice(0,7).map(b=>{
    const F=128*112, part=[b.subarray(0,512)]
    for(let a=-8;a<=8;a++){
      const p=2048+(a&63)*F
      part.push(b.subarray(p,p+F))
    }
    return Buffer.concat(part)
  })
  const traffic=Buffer.concat(cars.slice(0,7).map(b=>Buffer.concat([
    b.subarray(0,2048),b.subarray(2048,2048+128*112)])))
  pages('fleet',[...cars,...rivals,traffic])
}
function world(){pages('world',split('scenery',6,512+12*128*160))}
function read(name){return PNG.sync.read(fs.readFileSync('art/'+name+'.png'))}
function samples(image,w,h,{nx=1,ny=1,ix=0,iy=0,inset=0,fit=false}={}){
  let cw=image.width/nx,ch=image.height/ny,ox=cw*ix,oy=ch*iy
  ox+=inset;oy+=inset;cw-=inset*2;ch-=inset*2
  if(fit){
    if(cw*h>ch*w){ox+=(cw-ch*w/h)/2;cw=ch*w/h}
    else {oy+=(ch-cw*h/w)/2;ch=cw*h/w}
  }
  const count=Math.min(8,Math.max(2,Math.ceil(Math.max(cw/w,ch/h))+1)), k=count*count
  const out=Buffer.alloc(w*h*2)
  for(let y=0;y<h;y++)for(let x=0;x<w;x++){
    let r=0,g=0,b=0
    for(let j=0;j<count;j++)for(let i=0;i<count;i++){
      const u=Math.floor(ox+(x+(i+.5)/count)*cw/w), v=Math.floor(oy+(y+(j+.5)/count)*ch/h)
      const p=(v*image.width+u)*4
      r+=image.data[p];g+=image.data[p+1];b+=image.data[p+2]
    }
    out.writeUInt16LE((Math.round(r/k)>>3)<<11|(Math.round(g/k)>>2)<<5|(Math.round(b/k)>>3),(y*w+x)*2)
  }
  return out
}
// Adaptive median cut on an RGB565 histogram. A per-page palette keeps the
// illustrated chapters under one byte per pixel before LZ compression.
function indexed(raw){
  const counts=new Uint32Array(65536)
  for(let p=0;p<raw.length;p+=2) counts[raw.readUInt16LE(p)]++
  const colors=[]
  for(let i=0;i<counts.length;i++) if(counts[i]) colors.push(i)
  const axis=[v=>v>>11,v=>(v>>5)&63,v=>v&31]
  function box(keys){
    let weight=0, sum=[0,0,0],sq=[0,0,0]
    for(const k of keys){
      weight+=counts[k]
      for(let i=0;i<3;i++){const v=axis[i](k);sum[i]+=v*counts[k];sq[i]+=v*v*counts[k]}
    }
    const vari=sum.map((v,i)=>(sq[i]-v*v/weight)*[3.3,1.3,2.7][i])
    const score=keys.length>1?Math.max(...vari):0, d=vari.indexOf(score)
    const [r,g,b]=sum.map(v=>Math.round(v/weight))
    return {keys,weight,score,d,color:r<<11|g<<5|b}
  }
  const groups=[box(colors)]
  while(groups.length<256){
    groups.sort((a,b)=>b.score-a.score)
    if(!groups[0].score)break
    const {keys,weight,d}=groups.shift()
    keys.sort((a,b)=>axis[d](a)-axis[d](b))
    let s=0,j=0
    while(s<weight/2&&j<keys.length-1)s+=counts[keys[j++]]
    groups.push(box(keys.slice(0,j)),box(keys.slice(j)))
  }
  const out=Buffer.alloc(512+raw.length/2)
  const id=new Uint8Array(65536)
  groups.forEach(({keys,color},i)=>{
    out.writeUInt16LE(color,2*i)
    for(const key of keys)id[key]=i
  })
  for(let p=0;p<raw.length;p+=2)out[512+p/2]=id[raw.readUInt16LE(p)]
  return out
}
function crew(){
  const cuts=[]
  for(let i=1;i<=2;i++){
    const im=read('crew'+i)
    for(let j=0;j<4;j++){
      const rect={nx:2,ny:2,ix:j%2,iy:j>>1,inset:4}
      cuts.push(indexed(samples(im,160,160,rect)))
      if(i===1&&j===0){
        const icon=Buffer.alloc(16+48*48*3,255)
        Buffer.from('415354490100300030000400001b0000','hex').copy(icon)
        samples(im,48,48,rect).copy(icon,16)
        emit('icon',icon)
      }
    }
  }
  emit('faces',Buffer.concat(cuts))
}
function accents(){
  const cuts=[]
  for(let i=1;i<=2;i++){
    const im=read('speed'+i)
    for(let j=0;j<4;j++)cuts.push(indexed(samples(im,352,88,{ny:4,iy:j,inset:4})))
  }
  const page=read('stamps')
  for(let j=0;j<6;j++)cuts.push(indexed(samples(page,192,192,{nx:3,ny:2,ix:j%3,iy:j/3|0,inset:4})))
  emit('accents',Buffer.concat(cuts))
}
function sky(){
  const result=[]
  for(let n=0;n<6;n+=2){
    const im=read('sky'+n+(n+1))
    for(let j=0;j<2;j++)result.push(indexed(samples(im,800,200,{ny:2,iy:j,inset:3})))
  }
  pages('sky',result)
}
function story(){
  const result=[indexed(samples(read('cover'),480,480))]
  for(let n=1;n<=6;n++){
    const im=read('route'+n)
    for(let j=0;j<2;j++)result.push(indexed(samples(im,480,320,{ny:2,iy:j,inset:5,fit:true})))
  }
  for(const name of ['last','return','shop','dispatch'])
    result.push(indexed(samples(read(name),480,320,{fit:true})))
  result.push(indexed(samples(read('album'),480,480)))
  pages('story',result)
}
const selected=process.argv.filter(x=>x.startsWith('--only=')).map(x=>x.slice(7))
for(const job of [fleet,world,crew,sky,story,accents])if(!selected.length||selected.includes(job.name))job()
