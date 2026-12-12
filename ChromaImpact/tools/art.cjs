// Compile the original game's print art into indexed, seekable pages.
// Pixel expansion, including the cold grey palette, happens once per scene.
const {PNG}=require('../../../aster-sim/node_modules/pngjs')
const {readFileSync:read,writeFileSync:write}=require('node:fs')
const {resolve}=require('node:path')
process.chdir(resolve(__dirname,'..'))
const rgb=(r,g,b)=>((r>>3)<<11)|((g>>2)<<5)|(b>>3)
const pages=['title','bg_hub','bg_district1','bg_district2','bg_district3','bg_district4',
  'bg_district5','bg_boss','bg_ending',...Array.from({length:12},(_,i)=>'cg_'+String(i+1).padStart(2,'0')),
  ...['rei','ryo','hina','saku','sui','shion'].map(n=>'portrait_'+n)]
write('res/city.bin',Buffer.concat(pages.map((k,i)=>{
  const {data,width,height}=PNG.sync.read(read('../ChromaNightwalk/res/illus/'+k+'.png'))
  const count=width*height
  if(count!==(i<9?230400:i<21?153600:76800))throw Error(k)
  const page=Buffer.alloc(384+count), pal=new Map()
  for(let j=0;j<count;j++){
    const pos=4*j, key=data.readUInt32BE(pos)
    if(!pal.has(key)){
      const n=pal.size
      if(n>=64)throw Error(k)
      const r=data[pos],g=data[pos+1],b=data[pos+2],l=(3*r+5*g+2*b)/10
      pal.set(key,n)
      page.writeUInt16LE(rgb(r,g,b),n*2)
      page.writeUInt16LE(rgb(10+l*.38,10+l*.37,27+l*.48),128+n*2)
      page.writeUInt16LE(rgb(5+r*.78,4+g*.78,13+b*.78),256+n*2)
    }
    page[384+j]=pal.get(key)
  }
  // The source uses at most 64 palette entries. Store four indices in
  // three bytes so the larger soundtrack still fits the P4 install window.
  const packed=Buffer.alloc(384+count*3/4)
  page.copy(packed,0,0,384)
  for(let n=384,p=384;n<page.length;n+=4,p+=3){
    const value=page[n]|page[n+1]<<6|page[n+2]<<12|page[n+3]<<18
    packed.writeUIntLE(value,p,3)
  }
  return packed
})))
// Sample each isolated sprite in premultiplied alpha. Zero is the key.
const im=PNG.sync.read(read('art/cast.png'))
function sprite(i,size){
  let x0=Math.round((i%4)*im.width/4), y0=Math.round((i>>2)*im.height/4)
  const w=Math.floor(im.width/4),h=Math.floor(im.height/4)
  const buf=Buffer.alloc(2*size*size)
  for(let y=0;y<size;y++) for(let x=0;x<size;x++){
    let r=0,g=0,b=0,a=0
    for(let j=0;j<6;j++)for(let k=0;k<6;k++){
      const u=x0+Math.floor((x+(k+.5)/6)*w/size),v=y0+Math.floor((y+(j+.5)/6)*h/size)
      const o=4*(u+im.width*v), op=im.data[o+3]
      r+=op*im.data[o];g+=op*im.data[o+1];b+=op*im.data[o+2];a+=op
    }
    if(a>36*100)buf.writeUInt16LE(rgb(r/a,g/a,b/a)||1,2*(x+y*size))
  }
  return buf
}
const icon=Buffer.alloc(16+48*48*3),pixels=sprite(0,48)
Buffer.from('415354490100300030000400001b0000','hex').copy(icon)
for(let i=0;i<48*48;i++){
  icon.writeUInt16LE(pixels.readUInt16LE(2*i)||(i%48+Math.floor(i/48)<48?0x2910:0xc815),16+2*i)
  icon[16+48*48*2+i]=255
}
write('res/icon.bin',icon)
