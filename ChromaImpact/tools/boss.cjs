// Build 24 hand-timed boss poses from the two original transparent sprite sheets.
// The on-disk layout is CBS1 + 7 byte offsets, then six independent districts.
// Each pose stores (pivot, height), (left << 8 | length, ...RGB565) runs,
// terminated by 0xffff per row. Durations and hit frames live in boss.c.
'use strict'
const fs = require('node:fs')
const path = require('node:path')
const assert = require('node:assert/strict')
const {PNG} = require('../../../aster-sim/node_modules/pngjs')
process.chdir(path.resolve(__dirname,'..'))

// Optical character centres in the original sheets, preserving forward reach.
// Width is secondary: character height and costume scale stay stable in motion.
const centres = [
  [180,518,925,1276], [174,523,917,1276], [169,536,894,1256],
  [180,541,925,1282], [170,527,919,1281], [181,540,851,1266]
]
const scale = [.478,.421,.455,.456,.464,.464]
const poses = []
const rgb = (r,g,b) => (r>>3)<<11 | (g>>2)<<5 | b>>3

// The train's trailing cloud overlaps an adjacent cell horizontally;
// assign connected areas to their nearest cell before sampling pixels.
function decompose(name) {
  const {data,width:w,height:h} = PNG.sync.read(fs.readFileSync('art/boss-'+name+'.png'))
  assert.equal(w,1448);assert.equal(h,1086)
  const owners = new Int8Array(w*h).fill(-1)
  const bounds = Array.from({length:12},()=>({x:w,y:h,right:-1,bottom:-1}))
  const queue = new Int32Array(w*h)
  for(let i=0;i<w*h;i++){
    if(owners[i]!==-1 || data[4*i+3]<120)continue
    queue[0]=i;owners[i]=-2
    let count=1,x=w,y=h,r=0,b=0
    for(let p=0;p<count;p++){
      const at=queue[p],u=at%w,v=at/w|0
      x=Math.min(x,u);y=Math.min(y,v);r=Math.max(r,u);b=Math.max(b,v)
      for(const j of [at-1,at+1,at+w,at-w]){
        if(owners[j]!==-1||data[4*j+3]<120||Math.abs(j%w-u)>1)continue
        queue[count++]=j;owners[j]=-2
      }
    }
    if(count<65)continue
    const id=Math.floor((x+r)*2/w)+4*Math.floor((y+b)*1.5/h)
    const box=bounds[id]
    box.x=Math.min(box.x,x);box.y=Math.min(box.y,y)
    box.right=Math.max(box.right,r);box.bottom=Math.max(box.bottom,b)
    for(let j=0;j<count;j++)owners[queue[j]]=id
  }
  return {w,data,owners,bounds}
}

function sample(sheet,region,idx,k){
  const {data,owners,w,bounds}=sheet
  const {x,y,right,bottom}=bounds[idx]
  const width=Math.floor((right-x+1)*k)
  const height=Math.floor((bottom-y+1)*k)
  const anchor=Math.round((centres[region][idx%4]-x)*k)
  assert(width>=72&&width<=220&&height>=76&&height<=172)
  assert(anchor>width/4&&anchor<width*3/4)
  const pixels=new Uint16Array(width*height)
  for(let j=0;j<height;j++)for(let i=0;i<width;i++){
    let a=0,r=0,g=0,b=0
    for(let q=0;q<4;q++)for(let p=0;p<4;p++){
      const u=x+Math.floor((i+(p+.5)/4)/k)
      const v=y+Math.floor((j+(q+.5)/4)/k)
      const at=u+w*v
      if(owners[at]!==idx)continue
      const al=data[4*at+3]
      a+=al;r+=al*data[4*at];g+=al*data[4*at+1];b+=al*data[4*at+2]
    }
    if(a>=16*99)pixels[i+j*width]=rgb(r/a,g/a,b/a)||1
  }
  const packed=[anchor,height]
  let count=0
  for(let j=0;j<height;j++){
    let i=0
    while(i<width){
      if(!pixels[j*width+i]){i++;continue}
      const start=i
      while(i<width&&pixels[j*width+i])i++
      count+=i-start
      packed.push(start<<8|(i-start))
      for(let x=start;x<i;x++)packed.push(pixels[j*width+x])
    }
    packed.push(65535)
  }
  assert(count>5000)
  const bytes=Buffer.alloc(packed.length*2)
  packed.forEach((x,i)=>bytes.writeUInt16LE(x,2*i))
  return {pixels,width,height,anchor,bytes}
}

const header=Buffer.alloc(32)
header.write('CBS1')
let size=header.length
for(const [n,name] of ['west','east'].entries()){
  const sheet=decompose(name)
  for(let row=0;row<3;row++){
    const district=n*3+row
    header.writeUInt32LE(size,4+4*district)
    const before=size
    for(let i=0;i<4;i++){
      const v=sample(sheet,district,row*4+i,scale[district])
      size+=v.bytes.length;poses.push(v)
    }
    assert(size-before<=110592)
    if(!process.argv.includes('--preview'))
      console.log('bank',district,size-before,'B',poses.slice(-4).map(a=>a.width+'x'+a.height).join(' '))
  }
}
header.writeUInt32LE(size,28)
assert(size<=1100000)
const packed=Buffer.concat([header,...poses.map(v=>v.bytes)])
const file='res/boss.bin'
if(process.argv.includes('--check'))assert.deepEqual(fs.readFileSync(file),packed)
else if(!process.argv.includes('--preview'))fs.writeFileSync(file,packed)

// Calling the packer always round-trips every row of the packed bank.
for(let d=0;d<6;d++){
  let offset=header.readUInt32LE(4+d*4)
  for(let i=0;i<4;i++){
    const ref=poses[d*4+i]
    const pivot=packed.readUInt16LE(offset),h=packed.readUInt16LE(offset+2)
    offset+=4
    assert.equal(pivot,ref.anchor);assert.equal(h,ref.height)
    for(let row=0;row<h;row++){
      const check=new Uint16Array(ref.width)
      let edge=0
      while(true){
        const cmd=packed.readUInt16LE(offset);offset+=2
        if(cmd===65535)break
        const a=cmd>>8,n=cmd&255
        assert(a>=edge&&n>0&&a+n<=ref.width)
        edge=a+n
        for(let j=0;j<n;j++)check[a+j]=packed.readUInt16LE(offset+j*2)
        offset+=n*2
      }
      assert.deepEqual(check,ref.pixels.subarray(row*ref.width,(row+1)*ref.width))
    }
  }
  assert.equal(offset,header.readUInt32LE(8+d*4))
}
if(!process.argv.includes('--preview'))console.log('24 poses OK:',size,'bytes')



if(process.argv.includes('--check')||process.argv.includes('--preview')){
  // Compile the shipping C rasterizer in memory. Do not require the main app
  // to be linked, and do not emit any test-only hooks into the game package.
  const cc=path.join(process.env.ASTER_WASI_SDK||'../../aster-sdk/build/windows-downloads/wasi-sdk-app','bin',process.platform==='win32'?'clang.exe':'clang')
  const source=`#include "ink.c"
#include "boss.c"
Save save;
Fight g;
View v;
void setup(int ptr,int row){
    fb=(Ink *)(uintptr_t)ptr;pitch=row;boss_target(fb,row);
}
int district(int k){R.d=k;boss_load(k);return loaded;}
void still(int id,int dir){pose(id,240,324,dir,0);}
void draw(int act,int move,int t,int x,int y,int dir,int mode){
    g.step=t+19;
    Enemy e={.kind=BOSS,.act=act,.time=t,.span=act==TELL?35:24,.dir=dir,
             .move=move,.focus=mode==2,.mark=230,.broken=mode==1,.flash=mode==3?4:0};
    boss_draw(&e,x,y);
}`
  const funcs=['setup','district','still','draw','__heap_base']
  const args=['--target=wasm32-unknown-unknown','-std=c11','-Wall','-Wextra','-Werror','-O3','-mbulk-memory','-ffreestanding','-ffunction-sections','-nostdlib','-Wl,--no-entry','-Wl,--allow-undefined',...funcs.map(f=>'-Wl,--export='+f),'-Isrc','-I../../aster-sdk/include','-I../../aster-sdk/lib/aster','-x','c','-','-o','-']
  const bin=require('node:child_process').execFileSync(cc,args,{input:source,windowsHide:true})
  const mod=new WebAssembly.Module(bin)
  let bytes,broken=false
  const env={
    read_file(ptr,start,dst,count){
      if(start+count>packed.length||start<0)return 0
      bytes.set(packed.subarray(start,start+count),dst)
      if(broken&&count>32)bytes.fill(0,dst,dst+5)
      return 1
    },
    stage_init(){},stage_draw(){},arena(){},menus(){},
    memcpy(dst,src,len){bytes.copyWithin(dst,src,src+len);return dst}
  }
  const api=new WebAssembly.Instance(mod,{env}).exports
  const pitch=494,base=api.__heap_base.value
  api.memory.grow(8)
  bytes=new Uint8Array(api.memory.buffer)
  const output=new Uint16Array(bytes.buffer,base,pitch*482)
  api.setup(base+2*pitch,pitch)
  function verify(){
    const guard=0x98de
    output.fill(guard)
    for(let y=1;y<=480;y++)output.fill(0,(y*pitch),(y*pitch)+480)
    let passes=0
    broken=true;assert.equal(api.district(0),-1);broken=false
    for(let k=0;k<6;k++){
      assert.equal(api.district(k),k)
      for(let i=0;i<4;i++)for(let d of [-1,1]){
        const v=poses[4*k+i]
        for(let y=1;y<=480;y++)output.fill(0,y*pitch,y*pitch+480)
        api.still(i,d)
        for(let y=0;y<v.height;y++)for(let x=0;x<v.width;x++){
          const xx=d<0?240+x-v.anchor:239-x+v.anchor
          assert.equal(output[(325-v.height+y)*pitch+xx],v.pixels[y*v.width+x])
        }
      }
      for(let j=0;j<6;j++)for(let m=0;m<9;m++)for(let d of [-1,1]){
        for(const [x,y,t] of [[-68,150,1],[0,331,5],[247,324,13],[480,154,20],[545,331,30]]){
          api.draw(j,m,t,x,y,d,(j+m+t)%4);passes++
        }
      }
    }
    for(let row=0;row<482;row++){
      const x=row===0||row===481?0:480
      for(let i=x;i<pitch;i++)assert.equal(output[row*pitch+i],guard,'padded stride exceeded')
    }
    console.log('Raster edges, scratch guard and damaged-bank fallback OK:',passes,'draws')
  }
  if(process.argv.includes('--check'))verify()
  if(process.argv.includes('--preview')){
    const img=new PNG({width:4*208,height:6*184})
    for(let k=0;k<6;k++){
      api.district(k)
      for(let i=0;i<4;i++){
        output.fill(0x18e9)
        api.draw([0,1,2,4][i],[1,3,4,8,7,6][k],[6,29,k===3?14:6,9][i],240,324,-1,i===3?1:0)
        for(let y=0;y<184;y++)for(let x=0;x<208;x++){
          const px=output[(y+154)*pitch+x+136]
          const at=4*((k*184+y)*img.width+i*208+x)
          img.data[at]=px>>11<<3;img.data[at+1]=(px>>5&63)<<2;img.data[at+2]=(px&31)<<3;img.data[at+3]=255
        }
      }
    }
    process.stdout.write(PNG.sync.write(img).toString('base64'))
  }
}
