'use strict'
const {A,lit,TAU,cos,sin,ink,ivory,red,gold}=require('./model.cjs')
const {crown,palettes,flowers,rocks}=require('./flora.cjs')
const {sideWindow,post,roof,door,planter,wood}=require('./town.cjs')
const {panel}=require('./harbor.cjs')
const evergreen=0x106457,shade=0x184144,timber=0x713831,rust=0xca4731,stone=0x739391
function cedar(m,slender=false){
  const snow=m.region===4,p=palettes[m.region],count=slender?10:8
  m.tube(0,0,0,6.5,142,timber,1)
  for(const k of [-1,1])m.rod([0,0,13],[k*12,0,0],4,timber,2)
  for(let j=0;j<count;j++){
    const f=j/(count-1),r=(slender?30:46)*(1-f*.78),z=39+102*f
    m.tube(0,0,z-5,r*.8,27*(1-.3*f),p[1],1,10)
    // Natural tiers of boughs, offset from their neighbors.
    for(let k=0;k<10;k++){
      const t=(k+j*.57)*TAU/10,q=m.rand(.78,1.1),w=r*.37
      const v=(u,y,h)=>[(r*q*u)*cos(t)-w*y*sin(t),(r*q*u)*sin(t)+w*y*cos(t),z+h]
      const h=m.rand(-4,5)
      const tone=sin(t)<0&&cos(t)<0?3:sin(t)<0?2:1
      const c=snow?0x84b4e5:p[tone]
      const a=v(0,0,22),b=v(1,0,h-6)
      m.rod(v(.07,0,7),b,2,p[0],.6)
      m.face(p[0],a,v(.62,-1,h-4),b,v(.62,1,h-4))
      m.face(c,a,v(.65,-.86,h),v(1,0,h-4))
      m.face(lit(c,-.21),a,v(.65,.86,h),v(1,0,h-4))
      for(let i=1;i<=5;i++){
        const u=.2+i*.12,d=(1-u)*18+h*u
        for(const dir of [-1,1]){
          const end=v(u+.11,dir*(1-u)*.82,d-5)
          const light=dir===1?p[tone]:p[tone+1]
          m.face(light,v(u-.17,0,d+4),v(u+.1,0,d-3),end)
          if(!snow)m.face(dir===1?p[tone]:p[tone+1],v(u-.1,0,d+7),v(u+.06,0,d+3),v(u+.32,dir*.31,d-4))
          if(snow){
            const sc=cos(t)<-.2?0xfbffff:0xc1e5ff
            m.oval(...v(u,0,d+1),w*.50,w*.50,4.4,sc,6,4)
          }
        }
      }
      if(snow&&k%2===0)m.rod(v(.8,0,h+3),v(.76,0,h-9),1.4,0xaaf7ff,.1,5)
    }
  }
  if(snow){
    m.oval(0,0,154,7,6,8,ivory)
    for(const x of [-6,5])m.oval(x,0,3,9,7,4,0xf4ffff)
  }
}
function bamboo(m){
  const p=palettes[m.region]
  for(let j=0;j<6;j++){
    const x=12*j-34,y=m.rand(-6,8),dx=x*.4+m.rand(-8,8),h=[83,110,147,99,128,91][j]
    const q=t=>[x+dx*t,y,t*h],c=j%2?p[2]:p[3]
    m.rod(q(0),q(1),3.6,c,2,8)
    for(let i=0;i<8;i++){
      const f=i*.125
      m.rod(q(f),q(f+.027),3.9-f,p[1],4-f,8)
      m.rod(q(f+.027),q(f+.04),3.8-f,p[4],3.8-f,8)
      if(i<3||i%2===j%2)continue
      for(const k of [-1,1]){
        const a=q(f),b=A(a,[k*m.rand(9,17),0,m.rand(5,23)])
        m.rod(a,b,.9,p[0],.45)
        for(let n=0;n<7;n++){
          const t=n*.8,u=A(b,[k*cos(t)*9,5*sin(t),5*sin(t)])
          const color=p[(n+j)%4+1]
          m.face(color,b,A(u,[0,0,3]),A(u,[k*5,0,-m.rand(5,15)]),A(u,[0,0,-3]))
        }
      }
    }
  }
  for(const x of [-33,0,33])crown(m,x,0,8,20,15,8,p)
}
function screen(m,x,y,z,w,h,c){
  m.block(x,y,z,w,3,h,c)
  m.panel(x,y-1.6,z+h*.5,w-4,h-4,0xffd780)
  for(let k=1;k<4;k++){
    m.panel(x-w*.5+w*k/4,y-1.8,z+h*.5,1.3,h-2,timber)
    m.panel(x,y-1.8,z+h*k/4,w-1,1.3,timber)
  }
}
function paper(m,x,y,z,c=red){
  m.oval(x,y,z,6,5,9,c,10,6)
  for(let i=0;i<5;i++)m.tube(x,y,z-5+i*2.5,i===0||i===4?5:6,.6,lit(c,-.35))
  m.tube(x,y,z-10,3,2,ink)
  m.tube(x,y,z+8,3,2,ink)
  m.rod([x,y,z+10],[x,y,z+15],.7,ink)
  m.tube(x,y,z-15,1.1,5,gold)
}
function ryokan(m){
  const c=0x234b59
  m.block(0,0,0,91,55,9,stone)
  m.block(0,0,9,91,55,42,wood)
  m.block(0,0,51,79,45,49,0xffce8a)
  for(const y of [-13,12]){
    sideWindow(m,45.5,y,30,18,23,timber,true)
    sideWindow(m,39.5,y,78,14,21,timber,true)
  }
  roof(m,0,0,100,99,68,27,c,19)
  for(const x of [-27,0,27]){
    screen(m,x,-24,64,25,28,timber)
    m.block(x,-27,92,25,4,4,wood)
    m.block(x,-28,61,29,9,3,timber)
  }
  roof(m,0,0,49,112,76,17,c,21)
  for(const x of [-32,32])screen(m,x,-30,15,21,24,timber)
  for(const x of [-45,-17,17,45])m.block(x,-33,6,4,5,42,timber)
  for(const x of [-6,6])screen(m,x,-30,9,12,33,timber)
  m.block(0,-29,0,48,28,5,wood)
  m.block(0,-29,5,39,22,4,wood)
  for(const x of [-29,29])paper(m,x,-37,32)
  for(let i=-1;i<=1;i++)m.panel(i*10,-36,35,9,16,evergreen)
  m.oval(0,-36.3,36,3,.5,3,ivory)
}
function steam(m,x,y,z,s){
  for(let i=0;i<5;i++)m.oval(x+sin(i*1.4)*s,y,z+i*s*1.4,s*1.25,s,s*1.65,0xffefce,7,4)
}
function teapot(m,x,y,z,s=1){
  m.oval(x,y,z+7*s,11*s,9*s,7*s,shade)
  m.tube(x,y,z+13*s,7*s,2*s,evergreen,4*s)
  m.oval(x,y,z+16*s,2*s,2*s,2*s,ink)
  m.rod([x-8*s,y,z+7*s],[x-16*s,y,z+16*s],4*s,shade,2*s)
  for(let i=0;i<10;i++){
    const p=q=>[x+s*(10+6*cos(q)),y,z+s*(8+6*sin(q))]
    m.rod(p(i*TAU/10),p((i+1)*TAU/10),s,ink)
  }
  steam(m,x-16*s,y,z+18*s,s*1.4)
}
function tea(m){
  m.block(0,0,0,88,40,40,wood)
  for(let i=0;i<10;i++)m.block(i*9-40,-20,4,6,3,30,0x9a4830)
  for(const x of [-39,39])m.block(x,-7,38,5,5,48,timber)
  m.block(0,13,39,83,4,43,0xffb585)
  m.block(0,-5,37,94,55,4,0xd68143)
  roof(m,0,0,82,105,57,17,0x2c745e,16)
  for(let i=0;i<5;i++){
    m.panel(i*14-28,-29,71,13,20,evergreen)
    m.fleck(i*14-28,-30,71,4,6,ivory,-2)
  }
  for(const x of [-45,45])paper(m,x,-25,65)
  teapot(m,-8,-22,41)
  for(const x of [-25,24])m.panel(x,-23,24,19,13,0xe5a464)
  for(const x of [-24,25])m.panel(x,-23.1,24,11,5,evergreen)
  for(let i=0;i<3;i++)m.tube(14+i*11,-23,41,3,6,ivory,4.8)
  m.block(1,-42,1,70,13,10,timber)
  m.block(1,-42,9,75,16,5,rust)
  for(const x of [-45,45])planter(m,x,-34,0,18,ivory)
}
function watermill(m){
  m.block(0,0,0,91,48,10,stone)
  m.block(0,0,10,91,48,63,0xb66039)
  for(let i=0;i<8;i++)m.block(0,0,11+7*i,92,49,2,wood)
  for(const x of [-42,42,15])m.block(x,-25,8,5,5,67,timber)
  screen(m,29,-26,43,19,24,timber)
  door(m,30,-26,2,17,34,wood)
  roof(m,0,0,73,106,63,32,0x33585e,17)
  for(const y of [-11,10])sideWindow(m,46,y,45,13,19,wood,true)
  m.block(-15,17,82,13,12,28,stone)
  steam(m,-15,17,111,3)
  const n=16,p=(i,y,r)=>[-12+cos(i*TAU/n)*r,y,40+sin(i*TAU/n)*r]
  for(let i=0;i<n;i++){
    for(const y of [-31,-48]){
      m.rod(p(i,y,0),p(i,y,34),1.9,0xb15831)
      m.rod(p(i,y,33),p(i+1,y,33),3,timber)
      m.rod(p(i,y-1,31),p(i+1,y-1,31),1.5,0xf0a04a)
    }
    m.face(0xd48547,p(i,-31,32),p(i,-49,32),p(i,-49,39),p(i,-31,39))
  }
  m.rod([-12,-24,40],[-12,-53,40],7,wood)
  m.oval(-12,-53,40,4,3,4,ink)
}
function bridge(m){
  const pos=(t,y,h)=>[t*62,y,8+(1-t*t)*19+h]
  for(let i=0;i<24;i++){
    const t=i/12-1,u=(i+1)/12-1
    m.face(i%2?0xb95534:0xc46b3c,pos(t,-18,0),pos(u,-18,0),pos(u,18,0),pos(t,18,0))
    for(const y of [-19,19]){
      m.face(rust,pos(t,y,0),pos(u,y,0),pos(u,y,-7),pos(t,y,-7))
      m.rod(pos(t,y,-7),pos(u,y,-7),1.5,shade)
      m.rod(pos(t,y,13),pos(u,y,13),1.2,rust)
      m.rod(pos(t,y,21),pos(u,y,21),1.8,red)
    }
  }
  for(const y of [-19,19])for(let i=0;i<=6;i++){
    const t=i/3-1
    m.rod(pos(t,y,-2),pos(t,y,26),2,rust)
    m.oval(...pos(t,y,27),2.5,2.5,3.4,i%3?ink:gold)
  }
  for(const x of [-54,54])m.block(x,0,0,17,39,6,stone)
}
function stoneLamp(m){
  const c=stone
  m.block(0,0,0,40,40,8,c)
  m.block(0,0,8,29,29,6,c)
  m.tube(0,0,14,15,9,c,8)
  m.tube(0,0,23,7,29,c)
  m.tube(0,0,52,11,7,c,18)
  m.block(0,0,59,37,37,6,c)
  m.block(0,0,65,24,24,22,0xffd553)
  m.oval(0,-12,76,6,2,10,0xffefac)
  m.block(0,-14,67,1.3,2,19,shade)
  m.block(0,-14,76,21,2,1.3,shade)
  for(const x of [-12,12])for(const y of [-12,12])m.block(x,y,65,5,5,23,c)
  m.block(0,0,87,44,44,4,shade)
  m.tube(0,0,91,32,15,c,5,8)
  m.oval(0,0,111,6,6,8,stone)
  for(const x of [-13,9])crown(m,x,-8,98,10,8,4,palettes[2],-1)
  crown(m,10,-18,8,16,10,9,palettes[2])
}
function wayward(m){
  m.block(0,0,0,16,16,7,stone)
  m.block(0,0,7,9,8,120,timber)
  m.block(0,0,100,63,10,7,timber)
  roof(m,0,0,125,70,21,9,shade,12)
  for(const k of [-1,1]){
    m.rod([0,0,82],[k*22,0,102],2,wood)
    m.rod([k*23,0,101],[k*23,0,95],.8,timber)
    m.oval(k*23,0,76,12,12,20,rust)
    m.oval(k*23,-8,76,7,6,15,0xff9e3c)
    for(let j=-2;j<=2;j++){
      const a=k*23,r=13-.92*j*j
      m.tube(a,0,76+j*7,r,1.4,timber)
    }
    for(const h of [54,94])m.tube(k*23,0,h,7,4,ink)
    m.tube(k*23,0,45,2,10,gold)
  }
}
function matcha(m){
  panel(m)
  m.tube(-8,-18,63,12,21,ivory,26,24)
  m.tube(-8,-18,84,24,1,0x71a833)
  m.tube(-8,-18,60,10,4,stone)
  for(const x of [-18,-7,3])steam(m,x,-9,88,1.8)
  for(const x of [21,28])m.fleck(x,-18,67,12,8,0x9cdb34,-9)
  m.oval(-9,-43,75,4,1.2,4,red)
}
function office(m){
  post(m)
  for(const x of [-40,40])paper(m,x,-32,53)
  for(const x of [-31,31])crown(m,x,-31,71,16,10,6,palettes[2])
}
module.exports={cedar,screen,paper,steam,valley:[cedar,bamboo,flowers,rocks,ryokan,tea,watermill,bridge,wayward,matcha,stoneLamp,office]}
