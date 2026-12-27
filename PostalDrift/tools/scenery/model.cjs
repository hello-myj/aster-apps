'use strict'
// Orthographic sprite bake. Local axes point right, away from the lens and up.
// Rasterize directly at the final pixel grid to preserve crisp one-pixel accents.
const W=128,H=160,TAU=Math.PI*2, sin=Math.sin, cos=Math.cos
const ink=0x102042, ivory=0xfff6d9, red=0xef3e34, gold=0xffbc38, sky=0x5edbfa, sea=0x199cbb
function mix(a,b,k){
  k=Math.max(0,Math.min(1,k))
  return Math.round((a>>16)*(1-k)+(b>>16)*k)<<16 |
         Math.round((a>>8&255)*(1-k)+(b>>8&255)*k)<<8 |
         Math.round((a&255)*(1-k)+(b&255)*k)
}
function lit(c,t){
  if(t<0) return mix(c,0x132250,-t)
  return mix(c,0xfff6c6,t)
}
const A=(a,b,k=1)=>[a[0]+k*b[0],a[1]+k*b[1],a[2]+k*b[2]]
const cross=([a,b,c],[x,y,z])=>[b*z-c*y,c*x-a*z,a*y-b*x]
const unit=v=>v.map(x=>x/(Math.hypot(...v)||1))
const lerp=(a,b,k)=>A(a,A(b,a,-1),k)
const ca=cos(TAU/18),sa=sin(TAU/18),cb=cos(TAU/24),sb=sin(TAU/24)
const project=([x,y,z])=> [ca*x+sa*y,(sa*x-ca*y)*sb-z*cb,(sa*x-ca*y)*cb+z*sb]

class Model {
  constructor(region,seed){
    this.region=region
    this.seed=seed+999
    this.tris=[]
    this.box=[1e6,1e6,-1e6,-1e6]
  }
  rand(min=0,max=1) {
    this.seed=(Math.imul(this.seed,1664525)+1013904223)>>>0
    return min+this.seed/4294967296*(max-min)
  }
  pick(a){ return a[Math.floor(this.rand(0,a.length))] }
  face(c,...points){
    const p=points.map(project)
    for(const [x,y] of p){
      this.box[0]=Math.min(this.box[0],x)
      this.box[1]=Math.min(this.box[1],y)
      this.box[2]=Math.max(this.box[2],x)
      this.box[3]=Math.max(this.box[3],y)
    }
    for(let i=2;i<p.length;i++)this.tris.push([c||1,p[0],p[i-1],p[i]])
  }
  // Block centers on x and y, bases on z. Front is y-depth/2.
  block(x,y,z,w,d,h,c,side=lit(c,-.37),top=lit(c,.29)){
    const a=x-w/2,b=x+w/2,f=y-d/2,r=y+d/2,t=z+h
    this.face(c,[a,f,z],[b,f,z],[b,f,t],[a,f,t])
    this.face(side,[b,f,z],[b,r,z],[b,r,t],[b,f,t])
    this.face(top,[a,f,t],[b,f,t],[b,r,t],[a,r,t])
  }
  // Face details defined by center point and two edge lengths.
  panel(x,y,z,w,h,c){this.face(c,[x-w/2,y,z-h/2],[x+w/2,y,z-h/2],[x+w/2,y,z+h/2],[x-w/2,y,z+h/2])}
  side(x,y,z,d,h,c){this.face(c,[x,y-d/2,z-h/2],[x,y+d/2,z-h/2],[x,y+d/2,z+h/2],[x,y-d/2,z+h/2])}
  // Tubes with variable radius, oriented from a to b.
  rod(a,b,r,c,rr=r,n=8,sheen=0){
    const axis=unit(A(b,a,-1))
    const u=unit(cross(axis,Math.abs(axis[2])>.88?[0,-1,0]:[0,0,1]))
    const v=cross(axis,u)
    const ring=[],cap=[]
    for(let i=0;i<n;i++) {
      const t=TAU*i/n
      const p=A(u.map(x=>x*cos(t)),v,sin(t))
      ring.push(A(a,p,r));cap.push(A(b,p,rr))
    }
    for(let i=0;i<n;i++){
      const j=(i+1)%n,t=TAU*(i+.5)/n
      const [x,y,z]=A(u.map(a=>a*cos(t)),v,sin(t))
      const angle=-.68*x-.48*y+.56*z
      const tone=angle<0?-.35+angle*.17:angle<.4?-.14:angle<.75?.02:.19+sheen
      this.face(lit(c,tone),ring[i],ring[j],cap[j],cap[i])
    }
    if(rr)this.face(lit(c,.30),...cap)
    if(r)this.face(lit(c,-.27),...ring)
  }
  tube(x,y,z,r,h,c,rr=r,n=16,shine=0){
    this.rod([x,y,z],[x,y,z+h],r,c,rr,n,shine)
  }
  // Squashed round form, z is center.
  oval(x,y,z,rx,ry,rz,c,n=9,layers=6){
    let prev
    for(let i=0;i<=layers;i++){
      const phi=Math.PI*(i/layers-.5),ring=[]
      for(let j=0;j<n;j++) {
        const t=TAU*j/n
        ring.push([x+rx*cos(t)*cos(phi),y+ry*sin(t)*cos(phi),z+rz*sin(phi)])
      }
      if(i)for(let j=0;j<n;j++){
        const k=(j+1)%n,t=TAU*(j+.5)/n,p=phi-Math.PI*.5/layers
        const light=(-.65*cos(t)-.44*sin(t))*cos(p)+.69*sin(p)
        this.face(lit(c,light<-.15?-.42:light<.15?-.27:light<.54?-.08:light<.86?.06:.25),prev[j],prev[k],ring[k],ring[j])
      }
      prev=ring
    }
  }
  // Screen-facing polygon for individual hand-painted leaf or petal accents.
  fleck(x,y,z,w,h,c,dx=0){
    const pos=[x,y,z],r=[ca,sa,0],v=[sa*sb,-ca*sb,-cb]
    this.face(c,A(pos,r,-w),A(A(pos,v,h),r,dx),A(pos,r,w),A(A(pos,v,-h),r,-dx))
  }
  // Wavy material tube bent through the supplied points.
  cable(points,r,c,n=6){
    for(let i=1;i<points.length;i++)this.rod(points[i-1],points[i],r,c,r,n)
  }
  frame(){
    const result=new Uint32Array(W*H),depth=new Float32Array(W*H).fill(-1e5)
    const [xmin,ymin,xmax,ymax]=this.box
    const scale=Math.min((W-6)/(xmax-xmin),(H-6)/(ymax-ymin))
    const dx=(W-1)/2-(xmin+xmax)*scale/2,dy=H-3.5-ymax*scale
    const toRaster=([x,y,z])=>[dx+x*scale,dy+y*scale,z*scale]
    for(const [c,u,v,w] of this.tris) {
      const [x,y,z]=toRaster(u),[x1,y1,z1]=toRaster(v),[x2,y2,z2]=toRaster(w)
      const ax=x1-x,ay=y1-y,bx=x2-x,by=y2-y,area=ax*by-ay*bx
      if(Math.abs(area)<1e-6)continue
      const left=Math.ceil(Math.min(x,x1,x2)),right=Math.floor(Math.max(x,x1,x2))
      const top=Math.ceil(Math.min(y,y1,y2)),bottom=Math.floor(Math.max(y,y1,y2))
      for(let j=top;j<=bottom;j++)for(let i=left;i<=right;i++){
        const a=((i-x)*by-(j-y)*bx)/area,b=((j-y)*ax-(i-x)*ay)/area
        if(a<-.00001||b<-.00001||a+b>1.00001)continue
        const d=z+(z1-z)*a+(z2-z)*b,p=j*W+i
        if(depth[p]>d+.0001)continue
        depth[p]=d
        result[p]=c
      }
    }
    const shade=new Uint32Array(result)
    for(let j=1;j<H-1;j++)for(let i=1;i<W-1;i++){
      const p=j*W+i
      if(!result[p]) {
        if(result[p-1]||result[p+1]||result[p-W]||result[p+W])shade[p]=ink
        continue
      }
      // Ink behind stepped surfaces, preserving delicate bright details.
      const drop=Math.max(depth[p-W],depth[p-1],depth[p+1],depth[p+W])-depth[p]
      if(drop>4) shade[p]=mix(result[p],ink,drop>12?.55:.32)
    }
    // Tiny detached samples can appear where a subpixel-wide tip reaches a
    // raster center a few rows beyond the rest of a leaf. Trim these islands.
    const marked=new Uint8Array(W*H)
    const adjacent=[-W-1,-W,-W+1,-1,1,W-1,W,W+1]
    for(let i=0;i<shade.length;i++)if(shade[i]&&!marked[i]){
      const queue=[i]
      marked[i]=1
      for(let q=0;q<queue.length;q++)for(const d of adjacent){
        const p=queue[q]+d
        if(shade[p]&&!marked[p]){marked[p]=1;queue.push(p)}
      }
      if(queue.length<16)for(const p of queue)shade[p]=0
    }
    return shade
  }
}

module.exports={W,H,Model,project,A,lerp,mix,lit,TAU,cos,sin,ca,sa,ink,ivory,red,gold,sky,sea}
