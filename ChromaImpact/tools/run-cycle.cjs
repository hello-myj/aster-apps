// Bake a full two-step run in ground coordinates. No IK, sampling, rotations,
// compositing or per-frame file reads are required on the handheld.
const fs=require('node:fs'),path=require('node:path')
const {createCanvas,loadImage}=require('../../../aster-sim/node_modules/@napi-rs/canvas')
process.chdir(path.resolve(__dirname,'..'))
const frames=32, stride=160, width=172, height=144, origin=84, base=139, ss=4
const TAU=Math.PI*2,rad=Math.PI/180
const s=createCanvas(width*ss,height*ss),c=s.getContext('2d')
const cast=require('./rig.cjs')
let source,carrySheet,h,hero
// Original cel geometry stays rigid. Rotations happen about the joint, not
// the middle of the bounding box. All occlusion is done by the layer order.
function part(window,pivot,x,y,angle=0,carry=false){
  c.save()
  c.translate(x,y)
  c.rotate(angle)
  const scale=carry?h.carry.scale:h.z
  c.scale(scale,scale)
  c.translate(-pivot[0],-pivot[1])
  c.beginPath()
  for(let j=0;j<window.length;j+=2)c.lineTo(window[j],window[j+1])
  c.closePath();c.clip()
  if(carry)c.drawImage(carrySheet,0,0)
  else c.drawImage(source,627,0,313,306,0,0,313,306)
  c.restore()
}
function limb(def,x,y,direction){
  const [a,b,shape]=def,ref=Math.atan2(b[1]-a[1],b[0]-a[0])
  part(shape,a,x,y,direction-ref)
  const length=h.z*Math.hypot(b[1]-a[1],b[0]-a[0])
  return [x+length*Math.cos(direction),y+length*Math.sin(direction)]
}
const length=([a,b])=>h.z*Math.hypot(a[0]-b[0],a[1]-b[1])
// Project each shoe's actual outline, including the sole and toe cap, so
// asymmetric boots can roll over the same floor rather than sink into it.
function bind(){
  const t=createCanvas(313,306),g=t.getContext('2d')
  g.drawImage(source,627,0,313,306,0,0,313,306)
  const pixels=g.getImageData(0,0,313,306).data
  for(const [pivot,baseAngle,shape] of [h.foot,h.backFoot]){
    g.beginPath()
    for(let j=0;j<shape.length;j+=2)g.lineTo(shape[j],shape[j+1])
    g.closePath()
    const pts=[]
    for(let y=180;y<305;y++)for(let x=0;x<313;x++)
      if(pixels[(y*313+x)*4+3]>145&&g.isPointInPath(x,y))
        pts.push([(x-pivot[0])*h.z,(y-pivot[1])*h.z])
    pivot.height=a=>{
      let ca=Math.cos(a),sa=Math.sin(a),depth=0
      for(const [x,y] of pts)depth=Math.max(depth,x*sa+y*ca)
      return depth
    }
  }
}
// 160 pixels per cycle, with the first 50 of each step spent in stance.
function sole(i,shoe){
  const [pivot,baseAngle]=shoe
  let ax,ay,a
  if(i<=10){
    a=[-10,-5,0,0,0,0,0,4,11,22,37][i]*rad
    const px=i<2?-4:9
    ax=19-5*i+px-px*Math.cos(a)+pivot.height(-baseAngle*rad)*Math.sin(a)
    ay=0
  }else{
    const [x,y,angle]=[
      [-26,-2,49],[-34,-6,66],[-40,-10,82],[-41,-16,89],
      [-39,-21,95],[-36,-25,91],[-32,-28,83],[-27,-28,75],
      [-21,-26,66],[-14,-23,58],[-7,-21,49],[0,-19,41],
      [7,-18,34],[13,-18,24],[19,-18,15],[25,-17,5],
      [30,-16,-8],[34,-14,-19],[36,-10,-28],[31,-6,-21],[25,-2,-15]
    ][i-11]
    ax=x;ay=y;a=angle*rad
  }
  const turn=a-baseAngle*rad
  return [ax,ay-pivot.height(turn),turn]
}
function leg(frame,high,near){
  const [thigh,shin,shoe]=near?[h.thigh,h.shin,h.foot]:[h.backThigh,h.backShin,h.backFoot]
  const hx=near?1:-1,hy=-high
  const [x,y,turn]=sole(frame,shoe)
  const l=length(thigh),r=Math.max(24,length(shin)),dx=x-hx,dy=y-hy
  const d=Math.max(.01,Math.hypot(dx,dy))
  const m=(l*l-r*r+d*d)/(2*d)
  const z=Math.sqrt(Math.max(0,l*l-m*m))
  const kneeX=hx+(dx*m+dy*z)/d,kneeY=hy+(dy*m-dx*z)/d
  // Place lower and upper cels from their respective ends. Joint overlap
  // keeps both the trouser hem and shoe cuff intact on deeper knee bends.
  const calfAngle=Math.atan2(y-kneeY,x-kneeX)
  const slide=(r-length(shin))*.6
  const tx=x-Math.cos(calfAngle)*(length(shin)+slide),ty=y-Math.sin(calfAngle)*(length(shin)+slide)
  part(shoe[2],shoe[0],x,y,turn)
  limb(shin,tx,ty,calfAngle)
  limb(thigh,hx,hy,Math.atan2(kneeY-hy,kneeX-hx))
}
function arm(i,high,front){
  const t=i/frames
  const phase=Math.cos(TAU*(t-.36))
  const root=h.upper[0]
  const x=(root[0]-h.root[0])*h.z+(front?-1:7)+phase*2
  const y=(root[1]-h.root[1])*h.z-high+(front?1:-1)
  if(front&&h.carry){
    // An asymmetric running gait: the far arm drives forward while the
    // occupied arm stays low. The wrist lags the shoulder by two frames.
    const {shoulder,elbow,sleeve,hand,scale}=h.carry
    const a=(-17-25*phase)*rad
    const b=(-7+5*Math.cos(TAU*(t-.36-2/frames)))*rad
    const dx=(elbow[0]-shoulder[0])*scale,dy=(elbow[1]-shoulder[1])*scale
    const ex=x+dx*Math.cos(a)-dy*Math.sin(a),ey=y+dx*Math.sin(a)+dy*Math.cos(a)
    part(hand,elbow,ex,ey,b,true)
    part(sleeve,shoulder,x,y,a,true)
    return
  }
  const tilt=(-25+57*phase)*rad
  const [ex,ey]=limb(h.upper,x,y,Math.PI/2-tilt)
  // Tuck the forward fist below the chin. On the backswing the elbow
  // opens, then bends again as the other foot comes through.
  const angle=(49+84*phase)*rad
  limb(front?h.lower:h.other,ex,ey,Math.PI/2-angle)
}
function torso(i,high){
  const fold=Math.sin(TAU*i/16)
  if(h.tail){
    const [pivot,shape]=h.tail
    part(shape,pivot,(pivot[0]-h.root[0])*h.z,(pivot[1]-h.root[1])*h.z-high,fold*.12)
  }
  if(h.strap){
    const [pivot,shape]=h.strap
    part(shape,pivot,(pivot[0]-h.root[0])*h.z,(pivot[1]-h.root[1])*h.z-high,-.18*fold)
  }
  part(h.torso,h.root,0,-high)
}
function render(i){
  c.resetTransform();c.clearRect(0,0,s.width,s.height)
  c.save();c.scale(ss,ss);c.translate(origin,base)
  const hip=[58,56,54,53,52.5,52.5,53,54,55,56,57,58,59,59.5,59.5,59][i%16]+h.height
  const far=(i+16)%32
  arm(far,hip,false)
  leg(far,hip,false)
  torso(i,hip)
  leg(i,hip,true)
  arm(i,hip,true)
  c.restore()
  const small=createCanvas(width,height),ctx=small.getContext('2d')
  ctx.imageSmoothingQuality='high'
  ctx.drawImage(s,0,0,width,height)
  return small
}
function pack(small){
  const data=small.getContext('2d').getImageData(0,0,width,height).data
  const body=new Uint16Array(width*height)
  for(let i=0;i<body.length;i++){
    let o=4*i
    if(data[o+3]>104)body[i]=((data[o]>>3)<<11)|((data[o+1]>>2)<<5)|(data[o+2]>>3)||1
  }
  let y=0;while(!body.subarray(y*width,(y+1)*width).some(Boolean))y++
  const buf=[origin,base-y]
  for(;y<base;y++){
    let x=0
    while(x<width){
      const start=x
      if(!body[y*width+x]){x++;continue}
      while(x<width&&body[y*width+x])x++
      buf.push((start<<8)|(x-start))
      for(let j=start;j<x;j++)buf.push(body[y*width+j])
    }
    buf.push(65535)
  }
  return Buffer.from(Uint16Array.from(buf).buffer)
}
async function main(){

  const sizes=Buffer.alloc((cast.length+1)*4),banks=[]
  for(hero=0;hero<cast.length;hero++){
    h=cast[hero]
    source=await loadImage('art/'+h.name+'.png')
    carrySheet=h.carry?await loadImage('art/'+h.carry.sheet+'.png'):null
    bind()
    const table=Buffer.alloc(frames*4),data=[]
    let n=table.length
    const sheet=createCanvas(8*width,4*height),ctx=sheet.getContext('2d')
    ctx.fillStyle='#495270';ctx.fillRect(0,0,sheet.width,sheet.height)
    for(let i=0;i<frames;i++){
      const pic=render(i),block=pack(pic)
      table.writeUInt32LE(n/2,i*4);data.push(block);n+=block.length
      const x=(i%8)*width,y=Math.floor(i/8)*height
      ctx.fillStyle='#8695ad';ctx.fillRect(x,y+base,width,1);ctx.drawImage(pic,x,y)
    }
    fs.mkdirSync('build/run-preview',{recursive:true})
    fs.writeFileSync('build/run-preview/'+h.name+'.png',sheet.toBuffer('image/png'))
    sizes.writeUInt32LE(sizes.length+banks.reduce((s,a)=>s+a.length,0),4*hero)
    banks.push(Buffer.concat([table,...data]))
    console.log(h.name,n)
  }
  sizes.writeUInt32LE(sizes.length+banks.reduce((s,a)=>s+a.length,0),4*cast.length)
  if(banks.some(b=>b.length>480*480*2))throw Error('Animation bank exceeds scene buffer')
  fs.writeFileSync('res/stride.bin',Buffer.concat([sizes,...banks]))
}
main().catch(e=>{console.error(e);process.exitCode=1})
