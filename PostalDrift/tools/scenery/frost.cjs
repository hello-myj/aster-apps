'use strict'
const {A,lerp,lit,TAU,cos,sin,ink,ivory,red,gold,sea,sky}=require('./model.cjs')
const {crown,palettes}=require('./flora.cjs')
const {windowPane,sideWindow,post,roof,door,balcony,wood}=require('./town.cjs')
const {cedar,steam}=require('./valley.cjs')
const {panel}=require('./harbor.cjs')
const snow=0xe5ffff, powder=0xb9deff, ice=0x55bfe3,navy=0x253661,walnut=0x883c2c
function bank(m,x,y,z,w,r){
  for(let j=0;j<7;j++){
    const q=j/6-.5,h=r*m.rand(.67,1)
    m.oval(x+q*w,y,z+r*.44,w*.16,r,h*.7,powder)
    m.oval(x+q*w-1,y,z+r*.61,w*.16,r,h*.64,snow)
  }
}
function birch(m){
  function limb(a,b,r,n,dir){
    m.rod(a,b,r,powder,r*.73)
    if(n>1){
      m.rod(lerp(a,b,.44),lerp(a,b,.53),r*.94,navy,r*.9)
      m.rod(lerp(a,b,.73),lerp(a,b,.79),r*.87,navy,r*.85)
    }
    if(n===0)return
    const len=Math.hypot(...A(b,a,-1))
    for(const k of [-1,1]){
      const t=dir+(k===1?.29:-.41)+m.rand(-.28,.28)
      const start=k===1?b:lerp(a,b,.85)
      const tip=A(start,[sin(t)*len*.84,m.rand(-7,7),cos(t)*len*.81])
      limb(start,tip,r*.7,n-1,t)
    }
    if(n<4&&n>0){
      const q=lerp(a,b,.74)
      m.oval(q[0],q[1],q[2]+2,8,6,4.5,powder,7,5)
      m.oval(q[0]-1,q[1]-1,q[2]+3,7,6,3.9,snow,7,4)
    }
  }
  limb([3,0,0],[0,0,44],6,5,.14)
  limb([1,0,24],[-23,-6,51],3.9,3,-.47)
  limb([3,0,38],[30,0,62],4,3,.58)
  bank(m,0,0,0,45,10)
}
function holly(m){
  for(let i=0;i<5;i++){
    const x=i*18-36,h=18+12*sin(i*1.4)
    crown(m,x,6,h*.7,21,16,h,palettes[4])
    m.oval(x,3,h*1.55,18,13,7,snow)
    for(let j=0;j<4;j++){
      const t=j*TAU/4
      m.oval(x+5*cos(t),-11,h+5*sin(t),4,4,4,red)
    }
  }
  bank(m,0,-13,0,76,7)
}
function glacier(m){
  for(const [x,y,h,r] of [[-24,0,61,16],[7,13,89,18],[32,0,53,15],[-39,-11,31,13],[9,-11,43,18]]){
    const p=(i,z)=>[x+r*cos(i*TAU/6)+z*x*.23,y+r*sin(i*TAU/6),z*h]
    for(let i=0;i<6;i++){
      const c=[powder,sea,0x279bc1,0x71cce9,ice,0x2879b9][i]
      const u=i+1
      m.face(c,p(i,0),p(u,0),p(u,.68),p(i,.68))
      m.face(lit(c,.29),p(i,.68),p(u,.68),[x*1.4,y,h])
      m.face(snow,p(i,.68),lerp(p(i,.68),p(u,.68),.18),p(i,.14))
    }
  }
  bank(m,0,-23,0,80,12)
}
function snowRoof(m,x,y,z,w,d,h){
  roof(m,x,y,z,w,d,h,powder,13)
  const a=x-w/2,b=x+w/2
  m.face(snow,[a,y-.5*d,z+2],[b,y-.5*d,z+2],[b,y,z+h+2],[a,y,z+h+2])
  for(let j=0;j<18;j++){
    const p=a+(b-a)*(j+.5)/18
    m.oval(p,y-d/2,z,4,3,3,powder)
    if(j%2)m.tube(p,y-d/2,z-m.rand(6,11),.4,11,ice,1.5,5)
  }
  m.rod([b,y-d/2,z],[b,y,z+h],2.5,snow)
  for(let i=0;i<8;i++){
    const xp=x+m.rand(-w*.4,w*.4),t=m.rand(.06,.86)
    const q=y-(1-t)*d*.5,zh=z+h*t+2.2
    m.face(0xc8edff,[xp-6,q,zh],[xp-4,q+2,zh+2*h/(d*.5)],[xp+5,q+2,zh+2*h/(d*.5)],[xp+7,q,zh])
  }
}
function chalet(m){
  m.block(0,0,0,82,57,80,wood)
  for(let j=0;j<14;j++)m.block(0,0,j*5.6,84,58,2,walnut)
  for(const k of [-1,1]){
    windowPane(m,k*25,-30,24,17,23,navy,true)
    windowPane(m,k*21,-30,59,23,22,walnut,true)
    for(const z of [24,59])sideWindow(m,42.2,k*12,z,16,24,walnut,true)
    m.block(k*39,-29,2,5,4,76,walnut)
  }
  door(m,0,-30,1,18,36,navy)
  m.block(0,0,43,88,61,4,walnut)
  balcony(m,0,-29,46,76,12)
  m.block(0,-41,55,80,4,3,snow)
  snowRoof(m,0,0,81,99,74,43)
  m.block(-24,13,92,15,16,44,0xb56c57)
  m.block(-24,13,135,18,19,4,powder)
  steam(m,-24,13,141,3)
  for(let i=0;i<11;i++)m.oval(i*8-40,-37,76-5*sin(i*.7),2.4,2,2.4,[red,gold,sea][i%3])
  for(const k of [-1,1])bank(m,k*30,-34,0,26,8)
}
function cocoa(m){
  m.block(0,0,0,95,46,65,walnut)
  for(let i=0;i<9;i++)m.block(i*11-44,-23,3,4,2,61,wood)
  windowPane(m,16,-24,36,47,32,navy,true)
  door(m,-29,-24,1,21,44,red)
  sideWindow(m,47.5,0,34,29,28,walnut,true)
  snowRoof(m,0,0,65,102,59,22)
  m.block(14,-30,18,56,13,3,ice)
  m.block(14,-30,54,56,11,6,red)
  m.block(14,-31,59,57,12,3,snow)
  m.block(0,0,82,50,20,7,walnut)
  m.tube(0,0,89,14,26,red,20,16)
  m.tube(0,0,115,20,2,ivory)
  m.tube(0,0,117,17,1,walnut)
  m.fleck(0,-20,103,7,9,ivory)
  for(let i=0;i<8;i++){
    const p=i=>[15+11*cos((i-4)*TAU/16),0,104+8*sin((i-4)*TAU/16)]
    m.rod(p(i),p(i+1),2.8,red)
  }
  steam(m,-7,0,119,2.4);steam(m,5,0,119,2)
  for(const x of [19,29,39])m.tube(x,-30,21,3,6,red,4)
  bank(m,19,-30,0,44,9)
}
function gondola(m,x,y,z,s=1){
  const b=(dx,dy,dz,w,d,h,c)=>m.block(x+dx*s,y+dy*s,z+dz*s,w*s,d*s,h*s,c)
  b(0,0,0,59,36,6,navy)
  b(0,0,5,64,41,15,red)
  b(0,0,19,64,41,4,ivory)
  b(0,0,23,60,38,29,navy)
  for(let i=-1;i<=1;i++){
    b(i*19,-19,25,16,1,25,0x1a5187)
    const p=(a,t)=>[x+(i*19+a)*s,y-20*s,z+t*s]
    m.face(ice,p(-7,26),p(-3,26),p(7,49),p(3,49))
    m.face(0x2880bd,p(0,25),p(7,25),p(7,42))
  }
  b(0,0,52,65,41,6,red)
  b(0,0,58,66,42,3,powder)
  b(0,0,61,22,12,5,navy)
  b(0,-21,8,19,2,8,navy)
  b(0,-22,13,14,1.5,2,sky)
  b(0,-22,10,14,1.5,1.5,ice)
  b(0,19,28,2,4,18,ice)
  for(const k of [-1,1])b(30,k*9,25,1,14,24,0x326292)
  for(const k of [-1,1])m.oval(x+k*25*s,y-20*s,z+14*s,3*s,2*s,3*s,gold)
}
function lift(m){
  m.block(0,0,0,36,32,7,navy)
  m.block(0,0,7,29,24,9,powder)
  m.tube(0,0,16,10,114,0x496294,6)
  for(let j=0;j<4;j++)m.tube(0,0,21+9*j,11,5,j%2?red:ivory)
  for(const x of [-42,42]){
    m.rod([0,0,97],[x,0,128],3,navy)
    for(let j=-1;j<=1;j++)m.rod([x,j*11-4,132],[x+8,j*11-4,132],5,navy)
    m.block(x,0,133,15,38,4,ice)
  }
  m.block(0,0,126,110,12,6,navy)
  m.block(0,0,132,111,12,4,snow)
  m.rod([42,-5,130],[42,-18,108],2,navy)
  gondola(m,42,-18,69,.61)
  m.rod([-42,-4,130],[-42,9,113],2,navy)
  gondola(m,-42,9,84,.46)
  m.tube(0,0,136,2,11,ink)
  m.oval(0,0,148,3,3,3,red)
  bank(m,0,-14,0,33,7)
}
function cabin(m){
  gondola(m,0,0,0)
  m.cable([[0,0,65],[-9,0,85],[3,0,99]],3,navy)
  m.block(4,0,99,30,15,8,navy)
  for(const x of [-5,13])m.oval(x,-8,103,4,2,4,ice)
  m.block(4,0,107,38,8,4,ice)
}
function lamp(m){
  m.tube(0,0,0,8,6,navy)
  m.tube(0,0,6,4,114,navy)
  for(let j=0;j<6;j++)m.tube(0,0,8+j*8,5,8,j%2?red:ivory)
  m.block(0,-4,74,45,6,22,0x387ccc)
  m.panel(0,-7.2,85,40,18,snow)
  m.panel(0,-7.4,85,37,15,marineBlue)
  m.face(snow,[-14,-8,85],[-3,-8,91],[-3,-8,79])
  m.panel(3,-8,85,18,4,snow)
  m.block(0,-4,96,48,8,2,snow)
  m.cable([[0,0,110],[13,0,126],[50,0,126]],3,navy)
  m.block(39,0,117,28,13,8,gold)
  m.block(39,0,118,25,14,5,ivory)
  m.block(39,0,125,31,15,5,navy)
  m.block(39,0,130,32,16,3,snow)
  bank(m,0,0,0,24,6)
}
const marineBlue=0x3478bd
function snowman(m){
  m.oval(0,0,23,25,23,25,snow,16,9)
  m.oval(0,0,58,19,19,18,snow,16,8)
  m.tube(0,0,40,17,7,red)
  m.tube(0,0,45,18,3,gold)
  m.block(13,-17,19,9,5,24,red)
  m.block(13,-17,22,10,6,4,gold)
  for(const k of [-1,1]){
    m.oval(k*7,-17,61,2.1,2,2.5,ink)
    m.rod([k*15,0,31],[k*39,-1,47],2.3,walnut,1.4)
    m.rod([k*31,0,41],[k*31,0,50],1.8,walnut,1)
  }
  for(let j=0;j<3;j++)m.oval(0,-22,15+8*j,2.5,2.5,2.5,ink)
  m.rod([0,-18,56],[-4,-31,54],3.3,0xff741f,.5)
  for(let j=0;j<5;j++)m.oval(j*3-6,-18,50+Math.abs(j-2),1,1,1,ink,6,4)
  m.tube(0,0,70,18,4,navy)
  m.tube(0,0,74,14,17,marineBlue,12)
  m.tube(0,0,79,14,5,gold)
  m.oval(0,0,94,6,6,6,red)
  bank(m,0,-15,0,50,8)
}
function billboard(m){
  panel(m)
  m.oval(18,-6,92,13,1,12,gold)
  for(const [x,h] of [[-20,29],[19,33],[-5,45]]){
    const a=[x-23,-8,56],b=[x,-8,56+h],c=[x+23,-8,56]
    m.face(navy,a,b,c)
    m.face(marineBlue,b,c,[x,-8,56])
    m.face(snow,lerp(a,b,.64),b,lerp(c,b,.64))
    m.face(snow,lerp(a,b,.64),lerp(c,b,.64),[x,-8,56+h*.47])
  }
  m.panel(0,-9,56,94,3,powder)
}
function office(m){
  post(m)
  for(const x of [-33,33])bank(m,x,-28,65,29,4)
  m.block(0,-13,96,46,40,4,snow)
  bank(m,33,-42,0,26,8)
}
module.exports={frost:[cedar,birch,holly,glacier,chalet,cocoa,lift,cabin,lamp,billboard,snowman,office]}
