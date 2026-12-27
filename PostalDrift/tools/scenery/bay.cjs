'use strict'
const {TAU,cos,sin,ink,ivory,red,gold,sky}=require('./model.cjs')
const {crown,palettes,palm}=require('./flora.cjs')
const {post,windowPane}=require('./town.cjs')
const {steam,paper}=require('./valley.cjs')
const {panel}=require('./harbor.cjs')
const navy=0x201452,marine=0x244fa1,indigo=0x472990,lavender=0xaf51ff,ice=0x21f8ff,pink=0xff2286,salmon=0xff6e7f
function blossom(m){
  const p=[0x231956,0x3c2085,0x7335b8,0xb52b9e,0xf451ca,0xff97c6]
  m.tube(0,0,0,7,76,indigo,3)
  for(const [x,y,z] of [[-24,8,69],[23,6,84],[2,9,98],[-5,-8,81],[33,-6,69],[-34,-2,92]]){
    m.rod([0,0,28],[x*.6,y,z*.67],5,navy,4)
    m.rod([x*.6,y,z*.67],[x,y,z],4,indigo,2)
    crown(m,x,y,z,31,19,21,p,z>85?1:0)
    for(let i=0;i<3;i++)m.oval(x-16+i*12,y-14,z-8,1.8,2,1.8,i%2?ice:salmon)
  }
  for(let i=0;i<5;i++)m.tube(0,0,6+i*7,7,2,i%2?pink:ice)
}
function planter(m){
  m.block(0,0,0,95,33,21,indigo)
  m.block(0,0,4,97,34,3,ice)
  m.block(0,0,20,103,37,6,marine)
  m.block(0,0,23,104,38,2,pink)
  for(let j=0;j<5;j++)crown(m,j*18-36,0,34,16,15,16,palettes[3])
  for(let i=0;i<10;i++){
    const x=i*9-41,h=43+9*sin(i*1.42)
    m.rod([x,-13,32],[x,-14,h],1.2,ice)
    m.oval(x,-14,h+4,3,3,6,i%2?pink:salmon)
    m.fleck(x-1,-17,h+5,1.5,3,ivory,-1)
  }
}
function barrier(m){
  m.block(0,0,0,113,22,8,navy)
  m.block(0,0,5,111,23,4,pink)
  m.block(0,0,9,109,18,31,indigo)
  m.block(0,0,37,113,22,5,marine)
  m.block(0,0,40,114,23,2,ice)
  m.panel(0,-9.3,23,106,22,navy)
  for(let i=0;i<5;i++){
    const x=i*21-41
    const arrow=(y,r,c)=>m.cable([[x+5,y,15],[x-4,y,23],[x+5,y,31]],r,c)
    arrow(-10,4,marine)
    arrow(-12,2.7,i%2?pink:ice)
    arrow(-14,1,ivory)
  }
  for(const x of [-49,49]){
    m.tube(x,0,42,6,4,ink)
    m.tube(x,0,46,4,6,red)
    m.oval(x,0,52,4,4,3,gold)
  }
}
function windows(m,x,y,z,w,d,h,nx,nz){
  for(let j=0;j<nz;j++){
    const a=z+(j+.5)*h/nz
    for(let i=0;i<nx;i++){
      const b=x-w*.5+(i+.5)*w/nx
      const c=m.pick([ice,sky,marine,marine,salmon,lavender,0xffc164,0x4063ce])
      m.panel(b,y-d*.5-.2,a,w*.67/nx,h*.54/nz,c)
      if(i%3===1)m.panel(b,y-d*.5-.3,a+h*.18/nz,w*.7/nx,1,ivory)
    }
    for(let i=0;i<4;i++){
      const c=m.pick([navy,marine,indigo,marine,0xff6f94,0x206abe])
      m.side(x+w*.5+.2,y-d*.5+(i+.5)*d/4,a,d*.16,h*.56/nz,c)
    }
  }
}
function sign(m,x,y,z,w,h,c){
  m.block(x,y,z,w,10,h,navy,indigo,marine)
  m.panel(x,y-5.1,z+h*.5,w-3,h-3,c)
  m.panel(x,y-5.2,z+h*.5,w-6,h-6,navy)
  for(let i=0;i<3;i++)m.fleck(x,y-6,z+h*(i+1)/4,w*.31,w*.34,i===1?gold:ice)
}
function apartment(m){
  m.block(0,0,0,75,54,112,indigo)
  for(let j=0;j<5;j++){
    const z=j*17+25
    windows(m,0,0,z,75,54,17,6,1)
    m.block(0,-31,z,79,13,4,marine)
    m.block(0,-37,z+3,78,2,1.5,ice)
    m.block(0,-37,z+7,77,1.5,1.5,navy)
    for(const x of [-35,0,35])m.block(x,-37,z+4,1.8,2,4,navy)
    m.block(0,0,z,76,55,3,navy)
  }
  m.block(0,0,111,81,56,5,marine)
  m.block(0,0,111,82,57,2,pink)
  m.block(-5,4,116,39,25,12,navy)
  m.block(-5,4,127,40,26,3,ice)
  m.tube(17,0,116,1.4,31,lavender)
  m.oval(17,0,147,2,2,2,pink)
  sign(m,41,-33,32,21,67,pink)
  for(const x of [-24,0,24])windowPane(m,x,-29,14,19,18,marine,true)
  m.block(0,-32,23,81,17,5,pink)
  m.panel(0,-41,25,77,2,0xffa099)
  for(const x of [-35,35])m.block(x,-33,0,4,4,24,indigo)
}
function bowl(m,x,y,z,s=1){
  m.tube(x,y,z,8*s,3*s,pink)
  m.tube(x,y,z+3*s,9*s,15*s,0xffd484,21*s,16)
  m.tube(x,y,z+16*s,22*s,3*s,red)
  m.tube(x,y,z+19*s,19*s,s,0xf6821d)
  for(let j=0;j<2;j++)m.rod([x+7*s,y,z+19*s],[x+(17+j*6)*s,y,z+40*s],1.4*s,ivory)
  steam(m,x-4*s,y,z+22*s,s*2)
}
function ramen(m){
  m.block(0,0,0,86,42,64,navy)
  m.block(0,0,2,88,43,26,indigo)
  m.block(0,0,8,89,44,2,ice)
  m.block(0,0,62,92,49,6,pink)
  m.block(0,0,68,95,53,5,marine)
  m.block(0,0,73,99,56,2,ice)
  m.block(0,-25,27,85,20,4,salmon)
  m.panel(0,-22,47,72,28,0xff8d50)
  for(const x of [-28,-14,0,14,28]){
    m.panel(x,-29,58,13,18,red)
    m.fleck(x,-30,58,4,6,ivory)
  }
  for(const x of [-40,40]){
    m.block(x,-22,0,5,4,64,lavender)
    paper(m,x,-33,47,pink)
  }
  for(let i=0;i<3;i++){
    const x=i*25-25
    m.tube(x,-41,0,6,2,navy)
    m.tube(x,-41,2,2,15,ice)
    m.tube(x,-41,17,8,4,pink)
    bowl(m,x,-29,31,.37)
  }
  for(let j=0;j<4;j++)m.side(43.1,0,34+j*6,33,2,j%2?pink:ice)
  bowl(m,0,0,75,1.3)
}
function tower(m){
  const sections=[[74,46,19,2],[62,38,51,6],[46,36,44,6],[29,27,28,3],[14,14,17,2]]
  let z=0
  for(const [w,d,h,n] of sections){
    m.block(0,0,z,w,d,h,navy)
    windows(m,0,0,z,w,d,h,w>40?8:4,n)
    m.block(0,0,z+h-2,w+2,d+2,2,marine)
    m.block(0,0,z+h,w+4,d+4,1.7,pink)
    for(const x of [-1,1])m.block(x*(w/2-1),-d/2,z,2,2,h,x===1?pink:ice)
    z+=h+2
  }
  m.tube(0,0,z,1.3,18,ice)
  m.oval(0,0,z+18,2.5,2.5,2.5,pink)
  for(const x of [-11,11]){
    m.block(x,0,114,5,5,39,lavender)
    m.block(x,0,153,2,2,9,ice)
  }
}
function wheel(m){
  const p=(i,y,r)=>[cos(i*TAU/24)*r,y,79+sin(i*TAU/24)*r]
  m.block(0,0,0,83,31,8,marine)
  m.block(0,0,8,85,33,3,pink)
  for(const y of [6,-6])for(let i=0;i<24;i++){
    const accent=i%2?ice:pink
    for(const r of [51,59])m.rod(p(i,y,r),p(i+1,y,r),1.8,r===51?lavender:accent)
    m.rod(p(i,y,51),p(i+1,y,59),1.3,marine)
    if(i%2===0){
      m.rod(p(i,y,4),p(i,y,58),1.3,i%4?marine:lavender)
      m.rod(p(i,-8,59),p(i,7,59),1.7,ice)
      if(y<0){
        const [x,,z]=p(i,y,59)
        m.block(x,-1,z-12,12,11,10,[pink,lavender,marine][(i/2)%3])
        m.panel(x,-6.7,z-6,9,5,[ivory,ice,gold][(i/2)%3])
        m.block(x,-1,z-2,13,12,2,salmon)
      }
    }
    m.oval(...p(i,y,55),1.5,1.5,1.5,ivory)
  }
  for(const x of [-29,29])for(const y of [-11,11])m.rod([x,y,7],[0,y,79],3,marine,2)
  m.rod([0,-13,79],[0,13,79],10,pink,10,12)
  m.oval(0,-14,79,6,1,6,ice)
  m.fleck(0,-16,79,4,5,ivory)
}
function lamp(m){
  m.block(0,0,0,14,12,8,marine)
  m.block(0,0,8,10,8,121,indigo)
  m.block(0,-4,12,2,1,112,ice)
  for(let j=0;j<3;j++){
    const k=j===1?1:-1,c=k===1?ice:pink,z=77+25*j
    m.rod([0,0,z],[30*k,0,z+14],3,marine)
    m.block(42*k,0,z+11,31,13,6,c)
    m.block(42*k,0,z+10,25,12,4,ivory)
    m.block(42*k,0,z+17,32,12,3,marine)
  }
  m.tube(0,0,127,5,11,pink)
  sign(m,14,0,28,27,61,pink)
}
function billboard(m){
  panel(m)
  m.panel(0,-6,78,102,57,navy)
  for(let i=0;i<6;i++)m.panel(0,-6.1,54+i*9,99,1.4,indigo)
  m.oval(-4,-8,78,25,2,24,pink,20,10)
  m.oval(-4,-9,78,22,2,21,indigo,20,10)
  const bolt=[[4,105],[-23,75],[-5,75],[-15,52],[18,83],[-2,83],[13,105]]
  m.face(gold,...bolt.slice(0,3).map(([x,z])=>[x,-12,z]))
  m.face(gold,...bolt.slice(2,6).map(([x,z])=>[x,-12,z]))
  m.face(gold,...[0,2,5,6].map(i=>[bolt[i][0],-12,bolt[i][1]]))
  for(const k of [-1,1])for(const z of [62,78,94])
    m.fleck(k*37,-8,z,z===78?7:4,z===78?9:5,ice)
}
function vending(m){
  m.block(0,0,0,63,36,5,navy)
  m.block(0,0,5,66,39,91,0xc42b62)
  m.block(0,0,96,67,40,5,pink)
  m.panel(0,-20,69,58,50,navy)
  for(let i=0;i<3;i++){
    const z=49+i*15
    m.panel(0,-20.3,z+6,53,10,sky)
    m.panel(0,-20.5,z,56,2,ice)
    for(let j=0;j<7;j++){
      const x=j*7.4-22
      m.tube(x,-21,z+1,2.6,9,[pink,gold,ivory,marine][(j+i)%4])
      m.panel(x,-23.7,z+6,4,3,ivory)
      m.panel(x,-20.9,z-1.8,4,1.8,pink)
    }
  }
  m.panel(0,-20,18,48,15,navy)
  m.panel(0,-20.2,22,46,4,indigo)
  m.panel(16,-20,35,20,11,navy)
  m.oval(19,-21,35,3,1,3,gold)
  m.panel(12,-20.3,35,5,2,ice)
  m.side(33.1,0,50,29,83,indigo)
  for(const z of [18,30,70,82])m.side(33.2,0,z,24,4,pink)
  m.side(33.3,0,50,20,24,ice)
}
function office(m){
  post(m)
  sign(m,51,-24,23,17,52,pink)
  for(const x of [-30,30])m.block(x,-30,61,40,3,3,ice)
  m.block(0,-34,91,42,3,2,pink)
  for(const x of [-44,44])m.block(x,-29,9,2,3,48,ice)
}
module.exports={bay:[palm,blossom,planter,barrier,apartment,ramen,tower,wheel,lamp,billboard,vending,office]}
