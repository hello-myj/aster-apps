'use strict'
// Contact sheet in motion, using the exact 64 road sprites for each car.
// The model baker does not require FFmpeg.
const fs=require('node:fs'),path=require('node:path')
const {execFileSync}=require('node:child_process')
const {file,output,extract}=require('./bake.cjs')
const {W,H}=require('./voxel.cjs')
const {FOCAL,DISTANCE,camera}=require('./chase.cjs')
const data=fs.readFileSync(file)
const ffmpeg=process.env.FFMPEG || [path.resolve(__dirname,'../../../../aster-sim/.tools/desktop/ffmpeg.exe'),'ffmpeg'].find(x=>x==='ffmpeg'||fs.existsSync(x))
const width=620,height=220,bytes=width*height*3
const frames=Buffer.alloc(64*bytes)
const swatches=[0x56dfbc,0xff534c,0xffbc2c,0x5cc76b,0xb568ff,0xa2d8ff,0xf1bc5d]
function draw(buf,id,angle) {
  const zoom=id===0?2:1
  const x0=id===0?3:224+(id-1)%3*132,y0=id===0?3:3+Math.floor((id-1)/3)*109
  const w=id===0?217:128,h=id===0?214:105
  const cx=x0+(w>>1),cy=y0+(h>>1)
  const accent=swatches[id]
  const dot=(x,y,c)=>{
    const p=(y*width+x)*3
    buf[p]=c>>16
    buf[p+1]=c>>8
    buf[p+2]=c
  }
  for(let j=0;j<h;j++)for(let i=0;i<w;i++){
    if(Math.abs(i-w/2)+Math.abs(j-h/2)>(w+h)/2-7)continue
    const grid=(i+j)%18===0||(i-j)%18===0
    let color=id===0?(grid?0x245869:0x234e62):(grid?0x293e57:0x25384e)
    const r=Math.hypot(i-w/2,(j-h/2-4*zoom)*1.76)/zoom
    if(r<56)color=id?0x203248:0x193b4c
    if(Math.abs(r-55.6)<.5)color=0x527491
    if(j<5&&j>1&&i<33+(5-j)&&i>9+(5-j))color=accent
    if(j<5&&j>1&&i<40+(5-j)&&i>35+(5-j))color=accent
    if(j>h-6&&j<h-2&&i>w-40&&i<w-9&&(i+j*2)%8<4)color=0x9fbacc
    dot(x0+i,y0+j,color)
  }
  // Unproject pixels to the ground plane through the same lens as the cars.
  const {A,B,C,D}=camera(angle)
  for(let j=-2*zoom;j<=32*zoom;j++){
    const sy=(j+.5)/zoom
    const v=(sy*(DISTANCE+14*D)-14*C*FOCAL)/(D*FOCAL+sy*C)
    const scale=(DISTANCE-v*C+14*D)/FOCAL
    for(let i=-52*zoom;i<=52*zoom;i++){
      const u=(i+.5)/zoom*scale
      const x=Math.abs(u*A+v*B),y=Math.abs(v*A-u*B)
      if(x<23&&y<46&&x+y<64)dot(cx+i,cy+j,0x10192a)
    }
  }
  const {frame,pal}=extract(data,0,id,angle)
  for(let i=0;i<frame.length;i++){
    const n=frame[i]
    if(!n)continue
    const x=cx+(i%W-W/2)*zoom,y=cy+(Math.floor(i/W)-H/2)*zoom
    const p=pal[n],rgb=(Math.round((p>>11)*255/31)<<16)|(Math.round((p>>5&63)*255/63)<<8)|Math.round((p&31)*255/31)
    for(let u=0;u<zoom;u++)for(let v=0;v<zoom;v++)dot(x+u,y+v,rgb)
  }
}
for(let t=0;t<64;t++){
  const buf=frames.subarray(t*bytes,(t+1)*bytes)
  buf.fill(Buffer.from([12,21,37]))
  for(let id=0;id<7;id++)draw(buf,id,(40+t)&63)
}
fs.mkdirSync(output,{recursive:true})
const input=['-loglevel','error','-y','-f','rawvideo','-pix_fmt','rgb24','-video_size',width+'x'+height,'-framerate','16','-i','pipe:0']
const scale='scale=iw*2:ih*2:flags=neighbor'
execFileSync(ffmpeg,[...input,'-vf',scale,'-frames:v','1',path.join(output,'turntable.png')],{input:frames.subarray(0,bytes),windowsHide:true})
execFileSync(ffmpeg,[...input,'-filter_complex',scale+',split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=none','-loop','0',path.join(output,'turntable.gif')],{input:frames,windowsHide:true})
