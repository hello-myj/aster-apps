'use strict'
const {lit,TAU,cos,sin,ink,ivory,red,gold}=require('./model.cjs')
const {crown,palettes,broad}=require('./flora.cjs')
const {windowPane,sideWindow,post,roof,awning,wood}=require('./town.cjs')
const {panel}=require('./harbor.cjs')
const tangerine=0xff7313, green=0x5d7e31, plum=0x572745, cream=0xffdb85
function poplar(m){
  const p=palettes[m.region]
  m.tube(0,0,0,6,118,wood,2)
  for(const k of [-1,1])m.rod([0,0,16],[k*20,0,78],4,wood,1)
  for(let i=0;i<7;i++){
    const z=i*15+48,w=31-1.6*i
    crown(m,0,0,z,w,w*.76,22,p,i>3?1:0)
  }
  for(const x of [-23,21,-12,9])crown(m,x,-10,67+x*.39,12,11,21,p,x<2?1:0)
}
function orange(m,x,y,z,r){
  m.oval(x,y,z,r,r,r*.88,tangerine)
  m.oval(x-r*.37,y-r*.69,z+r*.37,r*.34,r*.13,r*.2,cream,6,4)
  m.fleck(x+r*.35,y,z+r*.88,r*.49,r*.33,green,-r*.53)
}
function orangeTree(m){
  broad(m,2)
  for(const [x,y,z] of [[-36,-31,91],[-25,-23,112],[-11,-25,129],[5,-27,113],[24,-29,96],[43,-17,97],[-39,-24,83],[42,-19,71],[-18,-30,70],[-9,-39,81],[16,-39,63],[20,-40,81]])orange(m,x,y,z,5.1)
}
function daisies(m){
  const p=palettes[m.region]
  for(let i=0;i<4;i++)crown(m,i*22-32,2,16,23,14,17,p)
  for(const [x,y,h] of [[-20,2,72],[17,0,60],[-40,-10,44],[38,-11,47],[-3,-16,42]]){
    m.rod([x-4,y,3],[x,y,h],2,p[1])
    m.fleck(x+7,y,h*.56,13,5,p[3],-6)
    m.fleck(x-9,y,h*.49,14,5,p[2],9)
    for(let j=0;j<12;j++){
      const a=j*TAU/12
      m.oval(x+11*cos(a),y,h+11*sin(a),4.7,2,4.8,j%2?gold:0xffdb38,7,4)
    }
    m.oval(x,y-2,h,8,4,8,0x722e24)
    for(let j=0;j<6;j++)m.fleck(x+4*cos(j),y-6,h+4*sin(j),1.1,1.2,0xd58026)
  }
}
function wall(m){
  const r=m.region,p=palettes[r],c=r===1?0xc38357:0xa5ab93
  for(let i=0;i<4;i++){
    let x=-59+3*i
    while(x<51-3*i){
      const w=Math.min(60-3*i-x,m.rand(18,35))
      m.block(x+w*.5,i*1.6,12*i,w-1,m.rand(10,16),11.6,lit(c,m.rand(-.28,.08)))
      x+=w
    }
    m.block(0,6,12*i,113-i*5,14,12,0x5a4345)
  }
  for(let i=0;i<6;i++){
    const x=i*18-43,z=m.rand(46,51)
    crown(m,x,1,z,16,12,11,p)
    crown(m,x,-9,z-9,10,5,m.rand(7,17),p,-1)
    if(r===1&&i%2===0)orange(m,x,-14,z,5)
  }
  for(const x of [-40,18,41])crown(m,x,-8,7,16,9,7,p)
}
function barn(m){
  const a=0xb7342a,b=0xffcf8e,c=0x393359
  m.block(0,0,0,80,65,66,a)
  for(let i=-38;i<40;i+=6)m.block(i,-33,0,1,1,65,lit(a,.13))
  m.face(a,[-40,-32,65],[40,-32,65],[0,-32,100])
  for(const k of [-1,1]){
    const q=k*46
    m.face(k<0?0xcc5037:0x493152,[0,-38,103],[q,-38,64],[q,38,64],[0,38,103])
    for(let y=-38;y<=38;y+=6)m.rod([0,y,103],[q,y,64],1.15,c,1.15,5)
    m.rod([0,-39,103],[q,-39,64],2.5,b,2.5,4)
    m.block(k*38,-32,0,5,5,66,b)
    m.block(k*24,-35,0,4,4,46,b)
    for(const j of [-1,1])m.rod([1*k,-36,22+19*j],[k*22,-36,22-19*j],1.7,b)
    sideWindow(m,40,k*16,34,17,20,b,true)
  }
  m.block(0,-35,44,57,6,4,b)
  m.block(0,-35,62,81,4,3,b)
  m.block(0,-35,0,2.4,4,45,b)
  windowPane(m,0,-34,74,18,14,b,true)
  m.block(-16,41,0,27,25,111,b)
  for(let i=0;i<4;i++)m.block(-16,41,80+i*8,28,26,3,a)
  roof(m,-16,41,111,33,30,14,c,6)
  for(let i=0;i<3;i++){
    const x=28+i*5,y=-42+i*14
    m.block(x,y,0,19,15,13,0xffac2c)
    m.block(x,y,7,20,16,2,wood)
  }
}
function crate(m,x,y,z,s=1){
  const b=(dx,dy,dz,w,d,h,c)=>m.block(x+dx*s,y+dy*s,z+dz*s,w*s,d*s,h*s,c)
  b(0,0,0,35,24,15,0xa64825)
  for(let i=0;i<3;i++)b(0,0,i*6,36,25,5,0xdc8436)
  for(const k of [-1,1])for(const j of [-1,1])b(16*k,j*11,0,3,4,19,0xffbc60)
  b(0,-13,5,16,1.5,8,ivory)
  for(let i=0;i<3;i++)for(let j=0;j<4;j++)orange(m,x+(j-1.5)*8*s,y+(i-1)*7*s,z+(18+(j===i?1:0))*s,4.4*s)
}
function juice(m,x,y,z,s=1){
  m.tube(x,y,z,6*s,3*s,ivory)
  m.tube(x,y,z+3*s,6*s,14*s,tangerine)
  m.tube(x,y,z+17*s,6*s,5*s,cream,3*s)
  m.tube(x,y,z+22*s,3*s,5*s,ivory)
  m.tube(x,y,z+27*s,3.6*s,2*s,red)
  m.panel(x,y-6.1*s,z+10*s,9*s,6*s,ivory)
}
function stack(m){
  crate(m,-25,5,0,1.28)
  crate(m,24,9,0,1.35)
  crate(m,2,7,28,1.21)
  for(let i=0;i<4;i++)juice(m,7+15*i,-17,0,1+i*.06)
  for(let i=0;i<4;i++)orange(m,-40+11*i,-18,5,6)
}
function stall(m){
  m.block(0,0,0,90,38,33,wood)
  for(let i=0;i<5;i++)m.block(0,0,i*6,91,39,5,0xce7039)
  m.block(0,0,29,96,44,5,cream)
  for(const x of [-42,42]){
    m.block(x,4,30,4,4,58,wood)
    m.block(x,-18,30,4,4,41,wood)
  }
  awning(m,0,15,89,105,44,green,13)
  for(let i=0;i<3;i++)crate(m,-29+i*29,-4,34,.78)
  crate(m,-35,-32,0,1)
  for(let j=0;j<5;j++)juice(m,7+8*j,-30,0,.68+j*.06)
  m.panel(0,-31,68,36,23,ivory)
  m.panel(0,-31.5,68,32,19,0xfebb27)
  orange(m,0,-33,67,9)
  for(let j=0;j<6;j++)m.panel(j*11-27,-20,22,6,8,j%2?cream:green)
}
function mill(m){
  const c=0xe65623
  m.tube(0,1,0,31,8,wood,30)
  m.tube(0,1,8,30,86,0xffdb91,18,10)
  m.tube(0,1,94,24,30,c,3,12)
  m.tube(0,1,94,25,3,plum)
  m.block(0,-29,0,18,5,23,green)
  m.panel(0,-32,15,10,8,cream)
  m.block(0,-30,23,23,12,3,c)
  for(const x of [-14,14])windowPane(m,x,-21,63,9,16,wood,true)
  m.tube(0,0,38,34,4,wood)
  for(let i=0;i<16;i++){
    const v=t=>[cos(t*TAU/16)*32,sin(t*TAU/16)*32,52]
    m.rod(v(i),v(i+1),1.2,plum)
    m.tube(...v(i).slice(0,2),42,1,10,wood)
  }
  m.rod([0,0,93],[0,-37,93],5,plum)
  for(let i=0;i<4;i++){
    const a=TAU*(i/4+.087)
    const p=(u,v,y=-35)=>[cos(a)*u-sin(a)*v,y,93+sin(a)*u+cos(a)*v]
    m.rod(p(0,0),p(65,0),2,wood)
    m.face(ivory,p(17,1),p(65,1),p(65,14),p(17,9))
    m.rod(p(17,9,-36),p(65,14,-36),1,wood)
    for(let j=0;j<7;j++)m.rod(p(17+8*j,0,-36),p(17+8*j,9+j*.85,-36),1,wood)
    m.rod(p(65,0,-36),p(65,14,-36),1.4,c)
  }
  m.rod([0,-36,93],[0,-41,93],6,c)
  m.oval(0,-42,93,3,2,3,gold)
}
function tractor(m){
  for(const k of [-1,1])for(const [x,r] of [[-32,14],[27,24]]){
    const y=k*23
    m.rod([x,y-7,r],[x,y+7,r],r,ink,r,18)
    m.rod([x,y-8,r],[x,y+8,r],r*.63,cream,r*.63,18)
    m.rod([x,y-9,r],[x,y+9,r],r*.39,red)
    for(let i=0;i<5;i++)m.oval(x+r*.46*cos(i*TAU/5),y-8.6,r+r*.46*sin(i*TAU/5),1,1,1,ink,6,3)
    m.oval(x,y-10,r,r*.18,2,r*.18,plum)
    for(let i=0;i<15;i++){
      const t=i*TAU/15
      m.rod([x+r*cos(t),y-6,r+r*sin(t)],[x+r*cos(t),y+6,r+r*sin(t)],1.46,0x43354e)
    }
  }
  m.block(0,0,16,90,32,12,0x5b3442)
  m.block(-23,0,26,48,31,19,red)
  m.block(-18,0,44,36,30,4,0xff6722)
  m.panel(-29,-16,36,24,11,plum)
  for(let i=0;i<7;i++)m.panel(i*3-38,-16.1,36,1.5,10,cream)
  m.block(25,0,24,36,32,51,0x24637a)
  m.block(25,0,26,37,33,23,red)
  for(const x of [7,43])for(const y of [-16,16])m.block(x,y,48,4,4,28,cream)
  m.block(25,0,74,48,44,5,red)
  for(const u of [12,23])m.face(0x5498ad,[u,-16.2,49],[u+6,-16.2,49],[u+15,-16.2,72],[u+9,-16.2,72])
  m.block(28,-16.3,49,2,1,24,ink)
  m.block(-13,-16,34,2,4,10,gold)
  m.block(2,-19,15,14,7,4,0xb05229)
  m.block(2,-19,25,14,7,4,0xb05229)
  m.tube(-19,-9,47,2,25,ink)
  m.tube(-19,-9,58,3,8,plum)
  m.tube(30,-9,79,4,5,gold)
  m.block(-47,0,20,7,38,5,ink)
  for(const y of [-14,14])m.oval(-46,y,39,5,4,4,ivory)
}
function lantern(m){
  m.tube(0,0,0,12,5,plum)
  m.tube(0,0,5,9,14,wood,5)
  m.tube(0,0,19,4,80,wood)
  m.tube(0,0,89,6,8,plum)
  m.tube(0,0,97,15,5,green)
  m.tube(0,0,102,12,25,0xffc11e,17,6)
  for(let i=0;i<6;i++){
    const a=i*TAU/6
    m.rod([cos(a)*12,sin(a)*12,102],[cos(a)*17,sin(a)*17,127],1.5,plum)
  }
  m.panel(0,-14,115,11,22,ivory)
  m.tube(0,0,127,23,5,plum)
  m.tube(0,0,132,21,16,green,2)
  m.oval(0,0,150,4,4,5,gold)
  m.block(17,0,85,46,5,5,wood)
  m.rod([0,0,68],[21,0,85],2,wood)
  m.tube(32,0,74,1,12,plum)
  orange(m,32,0,61,12)
}
function billboard(m){
  panel(m)
  m.oval(-10,-10,78,25,4,24,tangerine,24,9)
  m.oval(-10,-11,78,22,4,21,cream,24,9)
  for(let i=0;i<8;i++){
    const p=a=>[-10+19*cos(a),-16,78+18*sin(a)]
    m.face(0xff9122,[-10,-16,78],p(i*TAU/8+.08),p((i+.5)*TAU/8),p((i+1)*TAU/8-.08))
  }
  m.oval(17,-9,94,11,2,6,green)
  m.oval(23,-9,99,8,2,4,green)
  orange(m,24,-14,71,15)
}
function office(m){
  post(m)
  crate(m,40,-45,0,.78)
  orange(m,-32,-21,77,9)
  orange(m,32,-21,77,9)
}
module.exports={wall,poplar,grove:[orangeTree,poplar,daisies,wall,barn,stall,mill,tractor,lantern,billboard,stack,office]}
