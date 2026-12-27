'use strict'
const {A,lerp,lit,TAU,cos,sin,ivory,red,gold,sky}=require('./model.cjs')
const palettes=[
  [0x0c4b62,0x0f7969,0x299b57,0x68bc39,0xbadd3a,0xffef81],
  [0x3f2b52,0x344947,0x707033,0xb99727,0xf1bd32,0xffed7e],
  [0x11394c,0x116064,0x177760,0x3da351,0x97ca45,0xd0f77a],
  [0x1b1d54,0x242e75,0x264a95,0x167dac,0x1bd7c9,0x94fcda],
  [0x19385c,0x295a81,0x3891b4,0x64c3da,0xa4f9ff,0xfbfdfd],
  [0x441d47,0x82213e,0xbe2826,0xf95025,0xff9e24,0xffec59]
]
function trunk(m,x,y,z,r,h,dx,dy,c){
  const bend=t=>[x+dx*t+.11*dx*sin(t*TAU),y+dy*t,z+h*t]
  for(let i=0;i<12;i++){
    const a=bend(i/12),b=bend((i+1)/12),r0=r*(1-i*.045)
    m.rod(a,b,r0,c,r0-.3,9)
    m.rod(a,lerp(a,b,.24),r0*1.06,lit(c,-.29),r0*1.02,9)
  }
  return bend(1)
}
function palm(m){
  const night=m.region===3,p=palettes[m.region]
  const t=trunk(m,-13,0,0,6,105,21,0,night?0x654888:0xad5734)
  // A frond's center follows a quadratic spline, with separate blade pairs.
  const leaves=[
    [-49,36,41,21,5],[40,34,49,24,6],[-28,22,54,36,5],[22,7,58,43,6],
    [-64,11,41,8,7],[55,-7,42,11,7],[-53,-12,23,-7,6],[47,-12,21,-18,7],
    [-22,-38,10,-33,6],[23,-36,15,-37,8]
  ]
  for(const [dx,dy,h,drop,w] of leaves){
    const front=dy<0,k=dx>=0?1:-1
    const center=q=>A(t,[dx*(1.3*q-.3*q*q),dy*q,h*2*q*(1-q)+drop*q*q])
    const light=front?3:2
    const edge=(q,s)=>{
      const width=w*sin(Math.PI*(.04+q*.92))**.8
      return A(center(q),[-k*dy*.019*s*width,s*width,-width*(s<0?1.35:.54)])
    }
    for(let j=0;j<19;j++){
      let q=j*.05,r=q+.05
      for(const side of [-1,1]){
        const i=side===-1?light-1:light
        const a=center(q),b=center(r)
        const u=edge(q,side),v=edge(r,side)
        const c=p[i]
        m.face(c,a,b,lerp(b,v,.60),lerp(a,u,.6))
        const d=Math.min(1,q+.12)
        const e=A(edge(d,side),[k*.7,0,m.rand(-2,0)])
        const f=A(edge(Math.min(d+.042,1),side),[k*.7,0,m.rand(-2,0)])
        m.face(j%3?c:p[i-1],a,b,f,e)
        const sun=[0,-1.2,.7]
        m.face(j%3?p[i+1]:p[i-1],A(a,sun),A(lerp(a,b,.5),sun),A(e,sun))
        m.face(j%2?p[i+1]:lit(c,.1),a,lerp(a,b,.42),e)
      }
      m.rod(center(q),center(r),.66,p[light+1],.55,4)
      if(night){
        const shift=[0,-1.3,.75]
        m.rod(A(center(q),shift),A(center(r),shift),.76,front?0x52f4fb:0x599dff,.73,6)
      }
    }
  }
  for(const [dx,dy,dz] of [[-7,-12,-6],[1,-15,-11],[7,-12,-6]])m.oval(t[0]+dx,dy,t[2]+dz,4,4,6,night?0xff4699:0xd6792c)
  if(night){
    for(let i=0;i<6;i++){
      const f=(15*i+2)/105
      m.tube(-13+21*f+2.31*sin(f*TAU),0,15*i+2,7-i*.48,2.5,i%2?0xff3288:sky)
    }
  }
}
// Shingled groups of foliage with isolated sunlit edges.
function crown(m,x,y,z,rx,ry,rz,p,light=0,fruit=false){
  const col=i=>p[Math.min(5,Math.max(0,i+light))]
  m.oval(x,y,z,rx*.94,ry*.96,rz*.93,col(1),12,7)
  for(let i=0;i<35;i++){
    const a=i*2.4,t=m.rand(-.83,.93),b=Math.sqrt(1-t*t)
    const u=b*cos(a),v=b*sin(a),q=.33+m.rand(-.09,.1)
    const nx=x+rx*u*.85,ny=y+ry*v*.84,nz=z+rz*t*.84
    const shine=.82*t-.47*u-.31*v
    const tone=shine<-.17?0:shine<.2?1:shine<.79?2:3
    m.oval(nx,ny,nz,rx*q,ry*q,rz*q*.83,col(tone),7,4)
    for(let j=0;j<7;j++){
      const phi=m.rand(-.3,2.3),a=m.rand(-2.7,-.35)
      const fx=nx+rx*q*cos(a)*cos(phi),fy=ny+ry*q*sin(a)*cos(phi),fz=nz+rz*q*sin(phi)*.89
      m.fleck(fx,fy,fz,rx*.13,rz*m.rand(.044,.121),col(tone+(j%2?1:0)),-rx*.075)
      if(j%3===0)m.fleck(fx+rx*.08,fy-.26,fz+.56,rx*.092,rz*.062,col(tone+2),-rx*.04)
    }
    if(fruit&&v<0&&i%3===1){
      m.oval(nx,ny-ry*q,nz,2.65,2.65,2.8,0xff6912)
      m.fleck(nx-1,ny-ry*q-2.5,nz+1,1.3,1.3,0xffec6a)
    }
  }
}
function broad(m,shape=0){
  const autumn=m.region===5,twilight=m.region===1
  const p=palettes[m.region],bark=autumn?0x8e3730:0x995337
  const t=trunk(m,-8,0,0,8,70,11,2,bark)
  const coords=shape===0?[
    [-31,2,76,25,20],[-9,10,92,29,21],[30,7,87,27,23],[40,0,68,18,19],
    [11,2,109,26,20],[-24,-5,100,24,19],[-7,-12,71,21,15],[14,-9,85,25,18]
  ]:shape===1?[
    [-27,3,87,26,15],[18,5,70,32,13],[36,9,90,25,12],[-11,2,117,33,12],
    [16,2,104,36,11],[-41,-5,65,18,10],[-17,-6,87,25,12]
  ]:[
    [-24,0,76,33,25],[27,6,86,31,29],[1,0,107,32,28],[-6,-13,76,29,22],
    [-27,-8,99,22,24],[16,-13,103,26,18],[29,-19,65,20,16]
  ]
  for(const [x,y,z,rx,rz] of coords){
    const a=[t[0]-4,0,z*.49],b=[x*.68,y*.8,z*.72],end=[x,y,z]
    m.rod(a,b,4.7,bark,3.2); m.rod(b,end,3.2,bark,1.6)
    m.rod(b,[x+(x>0?12:-12),y,z-3],2,bark,1)
    crown(m,x,y,z,rx,rx*.7,rz,p,z>98?1:0,twilight&&shape===2)
  }
  for(const x of [-8,-4,2,6,12])m.rod([-8,0,20],[x-6,m.rand(-7,4),0],4.4,bark,2)
}
function flowers(m){
  const p=palettes[m.region],colors=[red,gold,0xee80b3,0xff51de,ivory,gold]
  for(let i=0;i<6;i++){
    const x=m.rand(-42,42),z=m.rand(16,27)
    crown(m,x,8-i*4,z,18,12,z,p)
    for(let j=0;j<4;j++){
      const a=m.rand(0,TAU),u=x+14*cos(a),v=7-i*4+11*sin(a),w=z+.72*z
      const top=w+m.rand(5,17)
      m.rod([u,v,z],[u,v,top],.81,p[2])
      const c=j%3===2?ivory:colors[m.region]
      for(let k=0;k<5;k++)m.oval(u+3*cos(TAU*k/5),v,top+3*sin(TAU*k/5),2.6,2.1,2.6,c,6,4)
      m.oval(u,v-2,top,2,1.8,2,j%3===2?gold:0xffda49)
    }
  }
}
function rocks(m){
  const p=palettes[m.region],c=[0xd59e73,0xb16a4e,0x799e8a,0x6d5090,0xa8d9f3,0xffae75][m.region]
  for(const [x,y,r,h] of [[-23,7,26,49],[6,6,20,58],[34,7,19,30],[-45,0,15,17],[-5,-9,19,35],[27,-13,13,21],[-31,-23,12,12]]){
    const q=m.rand(.25,.44)
    const ring=(z,scale)=>Array.from({length:8},(_,i)=>[x+z*.19*h+m.rand(.78,1)*cos(TAU*i/8)*r*scale,y+sin(TAU*i/8)*r*scale,h*z+(i===5?4:0)])
    const base=ring(0,1),a=ring(.7,.86),b=ring(.97,.59)
    for(let i=0;i<8;i++){
      const j=(i+1)%8,t=(cos(TAU*(i+.5)/8)+1)*.34
      m.face(lit(c,-t+.05),base[i],base[j],a[j])
      m.face(lit(c,-t-.13),base[i],a[j],a[i])
      m.face(lit(c,.22-t*.63),a[i],a[j],b[j],b[i])
      m.face(lit(c,.32+q*t),b[i],b[j],[x+3,y,h])
      if(i%2===0)m.face(lit(c,-t-.35),lerp(a[i],base[i],.41),lerp(a[i],base[i],.32),lerp(a[j],base[i],.4))
    }
  }
  for(const x of [-41,3,24])crown(m,x,-19,9,18,12,9,p)
  for(const x of [-6,4])crown(m,x,0,56,11,7,6,p)
}
module.exports={palettes,crown,palm,broad,flowers,rocks}
