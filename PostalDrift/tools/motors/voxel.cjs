'use strict'
// Build an actual stack of horizontal voxel slices. One world unit corresponds
// to one orthographic output pixel. +Y points to the rear, +X to the right
// as seen from behind, +Z upwards. Z=0 is the tire contact patch.
const S = 4, X = 60*S, Y = 108*S, Z = 46*S
const W = 128, H = 112, INK = 1
const SUB = S, RW = W*SUB, RH = H*SUB
const { sin, cos, PI, floor, ceil } = Math
const { DISTANCE, FOCAL, camera } = require('./chase.cjs')

// A painter can return 0 to carve or undefined to retain the previous voxel.
class Stack {
  constructor () {
    this.volume = new Uint8Array(X*Y*Z)
  }
  box (x0,y0,z0,x1,y1,z1,paint) {
    const v = this.volume
    const a=ceil(x0*S+X/2-.5), b=ceil(y0*S+Y/2-.5), c=ceil(z0*S-.5)
    const u=ceil(x1*S+X/2-.5), w=ceil(y1*S+Y/2-.5), t=ceil(z1*S-.5)
    if (a<1 || b<1 || c<0 || u>=X || w>=Y || t>=Z) throw Error('Out of range '+[x0,y0,z0,x1,y1,z1])
    if (typeof paint === 'number') {
      for (let k=c;k<t;k++) for (let j=b;j<w;j++) {
        const p=(k*Y+j)*X
        v.fill(paint,p+a,p+u)
      }
      return
    }
    for (let k=c;k<t;k++) for (let j=b;j<w;j++) {
      let p=(k*Y+j)*X+a
      const y=(j+.5-Y/2)/S, z=(k+.5)/S
      for (let i=a;i<u;i++,p++) {
        const n=paint((i+.5-X/2)/S,y,z,v[p])
        if (n !== undefined) v[p]=n
      }
    }
  }
  pair (x0,y0,z0,x1,y1,z1,paint) {
    this.box( x0,y0,z0, x1,y1,z1,paint)
    this.box(-x1,y0,z0,-x0,y1,z1,paint)
  }
  // Eliminate all buried voxels before rasterisation.
  shell () {
    const v=this.volume, pts=[]
    for(let k=0;k<Z;k++) for(let j=1;j<Y-1;j++) for(let i=1,p=(k*Y+j)*X+1;i<X-1;i++,p++){
      if(!v[p]) continue
      let n=0
      if(!v[p+1]) n|=1
      if(!v[p-1]) n|=2
      if(!v[p+X]) n|=4
      if(!v[p-X]) n|=8
      if(!v[p+X*Y]) n|=16
      if(n) pts.push((i+.5-X/2)/S,(j+.5-Y/2)/S,(k+.5)/S-14,v[p],n)
    }
    return new Float32Array(pts)
  }
}

const canvas=new Uint8Array(RW*RH), depth=new Float32Array(RW*RH)
const weight=new Int32Array(256), seen=new Uint8Array(SUB*SUB)
function town (pts,angle) {
  const a=angle*PI/32,e=53*PI/180
  const A=cos(a), B=sin(a), C=cos(e), D=sin(e)
  const visible=(B>=0?1:2)|(A>=0?4:8)|16
  for(let p=0;p<pts.length;p+=5){
    if(!(pts[p+4]&visible)) continue
    const x=pts[p],y=pts[p+1],z=pts[p+2]
    const rx=x*A-y*B,ry=x*B+y*A
    const i=floor(RW/2+rx*SUB), j=floor(RH/2+(ry*D-z*C)*SUB)
    if(i<0 || j<0 || i>=RW || j>=RH) throw Error(`Clipped town yaw ${angle}`)
    const d=ry*C+z*D, at=j*RW+i
    if(d>depth[at]){depth[at]=d;canvas[at]=pts[p+3]}
  }
}
function road (pts,angle) {
  const {A,B,C,D,lensX,lensY}=camera(angle)
  for(let p=0;p<pts.length;p+=5){
    const x=pts[p],y=pts[p+1],z=pts[p+2]
    // A perspective lens can see different sides of the two mirrors.
    const visible=(lensX>=x?1:2)|(lensY>=y?4:8)|16
    if(!(pts[p+4]&visible)) continue
    const rx=x*A-y*B,ry=x*B+y*A,d=ry*C+z*D
    const scale=FOCAL/(DISTANCE-d)
    const px=RW/2+rx*scale*SUB,py=RH/2+(ry*D-z*C)*scale*SUB
    const i=floor(px),j=floor(py),at=j*RW+i
    if(i<1||j<1||i>=RW-1||j>=RH-1) throw Error(`Clipped road yaw ${angle}`)
    const color=pts[p+3]
    if(d>depth[at]){depth[at]=d;canvas[at]=color}
    // Fill the neighboring subpixels covered by the near voxel edges.
    const a=px-i,b=py-j,r=.15*scale
    const dx=a<r?-1:a>1-r?1:0,dy=b<r?-RW:b>1-r?RW:0
    if(dx&&d>depth[at+dx]){depth[at+dx]=d;canvas[at+dx]=color}
    if(dy&&d>depth[at+dy]){depth[at+dy]=d;canvas[at+dy]=color}
    if(dx&&dy&&d>depth[at+dx+dy]){depth[at+dx+dy]=d;canvas[at+dx+dy]=color}
  }
}
function render (pts,bank,angle) {
  canvas.fill(0);depth.fill(-1000)
  if(bank===0)road(pts,angle)
  else town(pts,angle)
  // Vote on palette entries instead of RGB interpolation. This keeps bright
  // pixels clean, preserves the sharp style and allows palette swaps in-game.
  const out=new Uint8Array(W*H)
  for(let y=0;y<H;y++) for(let x=0;x<W;x++){
    let sum=0,n=0
    for(let j=0;j<SUB;j++) for(let i=0,p=(y*SUB+j)*RW+x*SUB;i<SUB;i++,p++){
      const m=canvas[p]
      if(!m) continue
      const w=(i===1||i===2?2:1)*(j===1||j===2?2:1)
      if(!weight[m]) seen[n++]=m
      weight[m]+=w;sum+=w
    }
    let best=0,peak=0
    for(let j=0;j<n;j++){
      const m=seen[j]
      if(weight[m]>peak){peak=weight[m];best=m}
      weight[m]=0
    }
    if(sum>=12) out[y*W+x]=best
  }
  // Ink the edge *outside* the silhouette, so a one-pixel line on the
  // painted surface always survives, even on the roof or bumper.
  const framed=out.slice()
  for(let i=W+1;i<W*(H-1)-1;i++){
    if(!out[i]&&(out[i+1]||out[i-1]||out[i+W]||out[i-W])) framed[i]=INK
  }
  return framed
}
module.exports={Stack,W,H,render}
