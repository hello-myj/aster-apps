'use strict'
const {A,lerp,lit,TAU,cos,sin,ink,ivory,red,gold}=require('./model.cjs')
const {broad,crown,palettes,rocks}=require('./flora.cjs')
const {post,windowPane,sideWindow,balcony,door,awning}=require('./town.cjs')
const {panel}=require('./harbor.cjs')
const indigo=0x343561,blue=0x31559a,plaster=0xffdbac,cyan=0x61d6ff,verm=0xfd4b27
function ginkgo(m){
  const p=[0x762734,0xa7401a,0xe26513,0xff9d12,0xffd635,0xfffa9b]
  m.rod([1,0,0],[0,0,91],7,0x7f4534,4)
  for(let i=0;i<7;i++){
    for(const k of [-1,1]){
      const x=(34-4*i)*k,y=m.rand(-10,9),z=60+i*12+(k===1?3:0)
      m.rod([0,0,z-29],[x,y,z],3.5,0x79342e,1.8)
      crown(m,x,y,z,19-i,12,16,p,i>3?1:0)
    }
  }
}
function reed(m){
  const p=palettes[5]
  for(let j=0;j<4;j++)crown(m,j*24-36,0,9,15,9,10,p)
  for(let j=0;j<18;j++){
    const x=j*5-43,y=m.rand(-6,4),h=m.rand(29,58)
    const a=[x,y,4],b=[x+10,y,h*.78],c=[x+20,y-1,h]
    m.rod(a,b,.92,j%2?0xffbc39:0xb55917,.5)
    m.rod(b,c,1,0xefba56,.5)
    for(let i=0;i<5;i++){
      const k=i/5,u=lerp(b,c,k),v=A(u,[3,-.5,9])
      m.rod(u,v,2.4-i*.2,i%2?ivory:0xffd16c,.5,6)
    }
    m.face(p[3],a,[x-3,y,13],[x-11,y-1,h*.61],[x-6,y,11])
  }
}
function star(m,x,y,z,r,c){
  for(let i=0;i<5;i++){
    const t=TAU*i/5,p=(a,d)=>[x+sin(a)*d*r,y,z+cos(a)*d*r]
    m.face(c,p(t,1),p(t+.625,.46),p(t,0),p(t-.625,.46))
    m.face(lit(c,.27),p(t,1),p(t,0),p(t-.625,.46))
  }
}
function dish(m,x,y,z,r){
  const a=[x,y,z],b=[x-r*.52,y-r*.16,z+r*.64]
  m.rod(a,b,r*.13,indigo,r*.15)
  m.rod(b,A(b,[-r*.26,-r*.05,r*.32]),r*.42,ivory,r,14)
  m.rod(A(b,[-r*.26,-r*.05,r*.32]),A(b,[-r*.3,-r*.06,r*.39]),r,plaster,r*.97,14)
  m.rod(b,A(b,[-r*1.1,-r*.2,r*1.28]),r*.061,blue)
  m.oval(...A(b,[-r*1.1,-r*.2,r*1.28]),r*.18,r*.18,r*.18,red)
}
function lab(m){
  m.block(0,0,0,89,56,13,blue)
  m.block(0,0,13,89,56,61,plaster)
  for(let i=0;i<4;i++)windowPane(m,i*21-31,-29,55,15,21,blue,true)
  for(const y of [-15,1,16])for(const z of [22,56])sideWindow(m,44.5,y,z,11,19,blue,true)
  m.block(0,0,37,93,59,4,blue)
  m.block(0,0,74,93,59,5,indigo)
  m.block(0,0,79,96,62,4,ivory)
  m.block(8,0,83,37,30,19,blue)
  m.block(8,0,102,40,35,4,ivory)
  dish(m,7,0,106,23)
  m.tube(-38,0,83,1.3,41,blue)
  m.oval(-38,0,124,2.5,2.5,2.5,red)
  door(m,-18,-30,0,22,33,indigo)
  windowPane(m,17,-30,20,31,18,blue,true)
  awning(m,16,-30,35,39,8,verm,7)
  for(let i=0;i<4;i++)m.panel(i*8-4,-16,93,4,8,cyan)
  balcony(m,0,-29,42,84,9)
  crown(m,31,-35,7,15,12,10,palettes[5])
}
function telescope(m,x,y,z,s=1){
  for(const [dx,dy] of [[-28,-13],[26,-14],[-9,21]])m.rod([x+dx*s,y+dy*s,z],[x,y,z+49*s],2.7*s,blue,3.7*s)
  m.tube(x,y,z+46*s,7*s,9*s,indigo)
  for(const k of [-1,1])m.rod([x-4*s,y+12*s,z+20*s],[x+16*k*s,y-8*s,z+20*s],1.5*s,gold)
  const p=t=>[x+t*s,y,z+(59-.46*t)*s]
  for(const [a,b,r,c] of [[-52,-46,16,blue],[-46,-31,14,ivory],[-31,-27,15,verm],[-27,5,13,plaster],[5,11,14,blue],[11,31,10,ivory],[31,41,6,indigo],[41,46,8,gold]]){
    m.rod(p(a),p(b),r*s,c,r*s,16)
  }
  m.oval(x,y-15*s,z+59*s,7*s,3*s,7*s,blue)
  m.oval(x,y-18*s,z+59*s,4*s,2*s,4*s,gold)
  m.rod(A(p(-24),[0,0,17*s]),A(p(-1),[0,0,17*s]),3*s,blue)
}
function stall(m){
  m.block(0,0,0,94,38,36,blue)
  m.block(0,-3,34,100,51,5,plaster)
  m.block(0,16,37,93,7,46,indigo)
  for(const x of [-41,41])m.block(x,-16,38,5,5,47,gold)
  m.block(0,0,81,103,49,7,blue)
  m.block(0,0,88,108,54,3,ivory)
  awning(m,0,-18,83,101,10,verm,13)
  for(const x of [-22,-9,4,17,30])star(m,x,10,63,4,ivory)
  for(let i=0;i<13;i++){
    const h=m.rand(11,17)
    m.block(5+i*2.4,-14,39,2,10,h,[gold,verm,cyan,ivory][i%4])
    m.panel(5+i*2.4,-19.2,48,2,1,blue)
  }
  telescope(m,-22,-10,39,.36)
  m.oval(0,0,108,23,10,22,indigo)
  star(m,0,-11,108,19,gold)
  for(let i=0;i<4;i++)star(m,i*21-30,-19.6,18,8,i%2?gold:ivory)
  m.block(0,-22,5,93,4,4,verm)
}
function dome(m){
  m.tube(0,0,0,55,10,indigo)
  m.tube(0,0,10,51,58,plaster)
  m.tube(0,0,25,52,4,blue)
  m.tube(0,0,65,55,7,blue)
  m.tube(0,0,72,54,4,gold)
  for(let i=0;i<16;i++){
    const a=TAU*i/16
    m.tube(cos(a)*51,sin(a)*51,29,3.8,36,ivory)
    m.tube(cos(a+.19)*50,sin(a+.19)*50,37,4.8,20,blue)
    m.tube(cos(a+.19)*51,sin(a+.19)*51,39,4,15,cyan)
  }
  m.oval(0,0,77,51,51,49,ivory,24,14)
  for(let j=0;j<8;j++){
    const az=TAU*j/8
    const pt=t=>[cos(az)*cos(t)*51.4,sin(az)*cos(t)*51.4,77+sin(t)*49.4]
    for(let i=0;i<12;i++)m.rod(pt(i*TAU/48),pt((i+1)*TAU/48),.8,0xc7b5ad)
  }
  const p=(j,x)=>[x, -51*cos(j*TAU/56),77+49*sin(j*TAU/56)]
  for(let i=0;i<20;i++){
    m.face(indigo,p(i,-13),p(i,13),p(i+1,13),p(i+1,-13))
    for(const x of [-13,13])m.rod(p(i,x),p(i+1,x),2.2,blue)
  }
  m.rod([0,-33,96],[-18,-65,115],10,blue,10,16)
  m.rod([-18,-65,115],[-20,-69,117],11,gold,11,16)
  m.rod([-20,-69,117],[-21,-71,118],8,ink,8,16)
  m.oval(-22,-73,118,5,2,5,blue)
  m.oval(-24,-74,120,2,2,2,cyan)
  m.block(0,-51,0,27,10,33,blue)
  door(m,0,-57,0,18,26,verm)
  star(m,0,-57,37,7,gold)
  m.block(0,-58,0,34,15,4,ivory)
}
function balloon(m){
  m.block(0,0,0,28,23,17,0xba5d31)
  m.block(0,0,15,31,25,4,gold)
  m.block(0,0,3,29,24,2,0x683e34)
  for(let i=0;i<5;i++)m.panel(i*6-12,-12,8,2,12,0xffb247)
  for(const x of [-13,13])for(const y of [-10,10])m.rod([x,y,14],[x*.9,y*.9,42],1.3,indigo)
  m.tube(0,0,28,7,14,gold,10)
  m.tube(0,0,40,17,7,indigo)
  const shape=[[44,14],[62,30],[80,46],[96,54],[114,56],[132,51],[145,37],[153,19],[156,1]]
  for(let i=0;i<16;i++){
    const a=TAU*i/16,b=TAU*(i+1)/16,t=TAU*(i+.5)/16
    const p=(j,q,f=1)=>[f*shape[j][1]*cos(q),f*shape[j][1]*sin(q),shape[j][0]]
    for(let j=0;j<shape.length-1;j++){
      const c=[blue,ivory,verm,gold][i%4],tone=-.27*cos(t)+.18*sin(t)+.04*j-.13
      const sc=j===2||j===6?gold:c
      m.face(lit(sc,tone+.15),p(j,a),p(j,t,1.04),p(j+1,t,1.04),p(j+1,a))
      m.face(lit(sc,tone),p(j,t,1.04),p(j,b),p(j+1,b),p(j+1,t,1.04))
    }
  }
  m.oval(0,-56,106,18,5,18,indigo)
  star(m,0,-62,106,15,ivory)
}
function lamp(m){
  m.tube(0,0,0,9,5,indigo)
  m.tube(0,0,5,7,19,blue,4)
  m.tube(0,0,24,3,126,blue,2)
  m.tube(0,0,86,6,8,gold)
  m.tube(0,0,94,9,20,0xffbc54,13,8)
  m.oval(0,-8,104,6,5,9,ivory)
  for(let i=0;i<5;i++)m.rod([cos(i*TAU/5)*9,sin(i*TAU/5)*9,94],[cos(i*TAU/5)*13,sin(i*TAU/5)*13,114],1.2,indigo)
  m.tube(0,0,114,18,10,blue,3)
  m.oval(0,0,148,4,4,5,gold)
  m.rod([-31,0,138],[28,0,138],2,blue)
  m.face(verm,[-40,-1,138],[-21,-1,146],[-21,-1,130])
  m.face(gold,[14,-1,138],[34,-1,145],[34,-1,131])
  m.tube(0,0,68,5,5,gold)
  m.rod([0,0,71],[33,0,71],1.5,blue)
  m.cable([[25,0,71],[25,0,60]],1,gold)
  star(m,25,0,48,14,gold)
}
function billboard(m){
  panel(m)
  m.panel(0,-7,78,98,53,indigo)
  m.oval(-8,-10,78,20,3,19,gold,24,10)
  const p=t=>[-8+36*cos(t),-12-5*sin(t),78+7*sin(t)+10*cos(t)]
  for(let i=0;i<32;i++)m.rod(p(i*TAU/32),p((i+1)*TAU/32),2,ivory)
  star(m,36,-10,94,8,ivory)
  star(m,22,-10,65,6,cyan)
  star(m,-38,-10,93,7,cyan)
}
function office(m){
  post(m)
  for(const x of [-31,31])star(m,x,-27,72,10,gold)
  dish(m,26,8,82,16)
  crown(m,41,-35,8,17,12,8,palettes[5])
}
module.exports={ridge:[m=>broad(m,1),ginkgo,reed,rocks,lab,stall,dome,balloon,lamp,billboard,m=>telescope(m,0,0,0),office]}
