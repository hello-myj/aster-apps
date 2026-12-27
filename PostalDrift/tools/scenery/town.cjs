'use strict'
const {A,lerp,lit,ink,ivory,red,gold,sea,sky}=require('./model.cjs')
const {palettes}=require('./flora.cjs')
const blue=0x2066ad, mint=0x2dbaab, wood=0xbb6442
const tile=[0xe75c32,0xba3d31,0x23567a,0x8b287e,0x5ba1c4,0x315885]
const trim=[blue,0x447340,0xab553b,0x19b2e7,red,0xc83938]
const paint=[0xffeec8,0xffbc65,0xcd8552,0x4c4887,0xe8b782,0xffe3b3]
function windowPane(m,x,y,z,w,h,c,litUp=false){
  const shade=litUp?0xfea937:0x15345e,glint=litUp?ivory:0x6ac7dc
  m.block(x,y,z-h/2-.7,w+3,3,h+3,lit(c,-.25))
  m.panel(x,y-1.6,z,w,h,shade)
  m.panel(x,y-1.7,z-h*.19,w,h*.36,litUp?0xffde68:0x276898)
  for(const k of [1,2]){
    const a=x-w/2+w*k*.23,b=z-h*.5
    m.face(glint,[a,y-1.8,b+1],[a+w*.08,y-1.8,b+1],[a+w*.5,y-1.8,b+h*.82],[a+w*.43,y-1.8,b+h*.82])
  }
  m.panel(x,y-1.95,z,1.3,h,c)
  m.panel(x,y-2,z+h*.22,w,1.5,c)
  m.block(x,y-.5,z-h*.5-2,w+5,5,2,c)
}
function sideWindow(m,x,y,z,w,h,c,litUp){
  m.side(x+.1,y,z,w+4,h+3,lit(c,-.31))
  m.side(x+.2,y,z,w,h,litUp?0xffb040:0x13274c)
  m.side(x+.3,y,z-h*.16,w-2,h*.45,litUp?ivory:0x254676)
  m.side(x+.4,y,z,2,h,lit(c,-.32))
  m.side(x+.4,y,z+h*.16,w,1.5,lit(c,-.32))
}
function balcony(m,x,y,z,w=28,d=10){
  m.block(x,y-d*.5,z-2,w+3,d+1,2,0xffcc9b)
  for(let i=-w*.5;i<=w*.5;i+=5)m.block(x+i,y-d,z,1,1,10,ink)
  m.block(x,y-d,z+9,w+2,2,1.4,blue)
  for(const a of [-1,1])m.block(x+a*w*.5,y-d*.5,z+9,1,d,1.4,ink)
}
function planter(m,x,y,z,w=23,c=red){
  const p=palettes[m.region]
  m.block(x,y,z,w,7,5,wood)
  m.block(x,y,z+4,w+2,8,2,0xff9c67)
  for(let j=-w*.43;j<w*.49;j+=3){
    const a=m.rand(4,8)
    m.oval(x+j,y,z+a,3,4,3.5,p[j%2?2:3],6,4)
    if(m.rand()>.27)m.oval(x+j,y-2.4,z+a+2,2,1.4,2,m.rand()>.17?c:ivory,6,4)
  }
}
function roof(m,x,y,z,w,d,h,c,planks=10){
  const a=x-w*.5,b=x+w*.5,f=y-d*.5,r=y+d*.5,t=z+h
  m.face(lit(c,-.48),[b,f,z],[b,r,z],[b,y,t])
  m.face(c,[a,f,z],[b,f,z],[b,y,t],[a,y,t])
  m.face(lit(c,-.25),[a,r,z],[b,r,z],[b,y,t],[a,y,t])
  // Terracotta tiles and ridge.
  for(let j=0;j<=planks;j++){
    const u=a+w*j/planks,base=[u,f,z],end=[u,y,t]
    m.rod(base,end,1.5,lit(c,j%3===1?.17:.04),1.4,6)
    if(j===planks)continue
    for(let i=0;i<6;i++){
      const p=lerp(base,end,i/6),q=lerp(base,end,(i+1)/6)
      const tint=lit(c,m.pick([-.18,-.11,-.05,.03,.07]))
      m.face(tint,A(p,[0,0,.08]),A(p,[w/planks,0,.08]),A(q,[w/planks,0,.3]),A(q,[0,0,.3]))
    }
  }
  m.rod([a,y,t],[b,y,t],2,lit(c,.07))
  m.rod([b,y,t],[b,r,z],1.7,c)
  m.block(x,f,z-2.7,w+1,3,2.7,lit(c,-.35))
  m.block(x,f,z-1.3,w+2,4,1.4,lit(c,.17))
}
function awning(m,x,y,z,w,d,c,parts=11,alt=ivory){
  for(let j=0;j<parts;j++){
    const a=x+w*(j/parts-.5),b=a+w/parts,h=d*.5
    const color=j%2?alt:c
    m.face(lit(color,.23),[a,y,z],[b,y,z],[b,y-d,z-h],[a,y-d,z-h])
    m.panel((a+b)/2,y-d,z-h-2,b-a,4,color)
    m.face(lit(color,-.18),[a,y-d,z-h-4],[b,y-d,z-h-4],[(a+b)/2,y-d,z-h-6])
    if(j===parts-1)m.face(lit(color,-.35),[b,y,z],[b,y-d,z-h],[b,y,z-h])
  }
}
function envelope(m,x,y,z,w,h){
  m.panel(x,y,z,w+4,h+4,ink)
  m.panel(x,y-.2,z,w,h,ivory)
  const a=[x-w*.5,y-.3,z+h*.5],b=[x+w*.5,y-.3,z+h*.5],f=[x,y-.3,z-h*.17]
  m.face(0xffd798,[x-w/2,y-.24,z-h*.5],[x+w/2,y-.24,z-h*.5],[x,y-.24,z+h*.1])
  m.cable([a,f,b],1.2,red)
  m.oval(x,y-1,z-h*.15,2.8,1,2.5,red)
}
function mailbox(m,x,y,z){
  m.tube(x,y,z,5.8,2,ink)
  m.tube(x,y,z+2,3.8,8,red)
  m.tube(x,y,z+10,7,18,red)
  m.tube(x,y,z+28,8.5,2,0xf03327)
  m.tube(x,y,z+30,8,3,red,4)
  m.panel(x,y-7.25,z+24,9,2,ink)
  m.panel(x,y-7.25,z+18,7,5,ivory)
}
function door(m,x,y,z,w,h,c){
  m.block(x,y,z,w+4,4,h+2,lit(c,-.34))
  m.panel(x,y-2.1,z+h*.5,w,h,c)
  windowPane(m,x,y-2.3,z+h*.66,w-4,h*.5,c,m.region===3||m.region===4)
  m.panel(x,y-2.4,z+h*.16,w-4,h*.22,lit(c,-.17))
  m.oval(x+w*.38,y-3,z+h*.33,1.5,1.1,1.5,gold)
  m.block(x,y-3,z,w+8,12,2.7,0xbc927e)
}
function home(m){
  const r=m.region,c=trim[r],painted=paint[r],litUp=r>=3
  m.block(0,0,0,84,58,8,0x9a6c57)
  m.block(0,0,8,84,58,78,painted)
  m.block(0,0,44,86,60,3,lit(painted,-.19))
  m.block(0,0,80,85,60,6,lit(painted,-.26))
  for(const x of [-38,38])m.block(x,-29,2,5,3,80,lit(painted,-.11))
  for(const x of [-23,21]){
    windowPane(m,x,-30,65,18,23,c,litUp)
    for(const a of [-1,1]){
      m.block(x+a*15,-30.7,54,7,2,23,lit(c,.12))
      for(let i=0;i<6;i++)m.panel(x+a*15,-31.8,56+i*3,6,1,lit(c,-.23))
    }
    balcony(m,x,-31,51)
    planter(m,x,-42,53,21,r===1?gold:red)
  }
  for(const z of [24,65])for(const y of [-11,12])sideWindow(m,42,y,z,14,21,c,litUp)
  door(m,-18,-30,1,19,37,c)
  windowPane(m,17,-30,26,26,24,c,litUp)
  planter(m,18,-36,5,29)
  awning(m,17,-31,46,35,13,r===0?sea:red,7)
  roof(m,0,0,86,94,66,24,tile[r],16)
  m.block(-27,11,90,11,12,31,lit(painted,-.1))
  m.block(-27,11,119,15,16,5,tile[r])
  m.rod([28,1,109],[28,1,135],.75,ink)
  m.rod([20,1,134],[37,1,134],.8,ink)
  for(let i=0;i<5;i++)m.rod([21+i*4,-4,134],[21+i*4,6,134],.7,ink)
}
function post(m){
  const r=m.region,wall=paint[r],c=trim[r],litUp=r===3||r===4
  m.block(0,0,0,94,52,9,0xaa7666)
  m.block(0,0,9,94,52,55,wall)
  m.block(0,0,48,96,54,16,lit(wall,-.14))
  for(const x of [-43,-12,12,43])m.block(x,-26,2,4,4,50,r===2?wood:ivory)
  for(const x of [-26,26]){
    windowPane(m,x,-27,29,21,24,c,litUp)
    awning(m,x,-28,45,28,10,red,7)
    planter(m,x,-32,9,22,r===4?ivory:red)
  }
  for(const y of [-11,9])sideWindow(m,47,y,28,14,23,c,litUp)
  door(m,0,-28,2,18,37,red)
  m.block(0,-30,41,27,11,4,0xb63132)
  roof(m,0,0,64,100,59,20,red,17)
  m.block(0,-13,45,38,34,44,lit(red,-.14))
  m.block(0,-30,48,36,3,39,red)
  for(const x of [-17,17])m.block(x,-32,46,2,3,43,ivory)
  m.block(0,-13,88,42,39,5,ivory)
  m.block(0,-13,92,46,40,5,red)
  envelope(m,0,-33,69,28,19)
  m.rod([0,-12,97],[0,-12,121],1,ivory)
  m.face(red,[0,-12,121],[23,-10,115],[0,-12,109])
  mailbox(m,-43,-42,0)
}
function ice(m,x,y,z,s){
  m.tube(x,y,z,s*.18,s*1.9,0xd77c31,s*.79)
  for(let i=0;i<4;i++)m.tube(x,y,z+s*(.6+i*.33),s*(.39+i*.117),s*.065,0xffde86)
  for(let i=0;i<3;i++)m.oval(x+(i===1?2:0),y,z+s*(2+i*.56),s*(1-i*.13),s*.88,s*.68,[0xea5682,ivory,mint][i])
  m.oval(x,y,z+s*3.91,s*.32,s*.32,s*.34,red)
}
function kiosk(m){
  m.block(0,0,0,84,49,11,ink)
  m.block(0,0,8,81,46,58,0x30b9bf)
  m.block(0,0,15,82,47,19,ivory)
  m.block(0,-23,31,70,3,33,0x213554)
  m.block(0,-27,30,81,12,4,red)
  for(let j=0;j<3;j++){
    const x=19*j-19
    m.block(x,-24,35,17,8,12,lit([mint,0xea7692,gold][j],-.13))
    m.block(x,-24,47,19,9,2,ivory)
    m.oval(x,-28,49,2,1,2,ivory)
    m.panel(x,-28.5,40,10,4,ivory)
  }
  m.block(0,0,65,87,53,7,blue)
  m.block(0,0,72,91,57,4,ivory)
  awning(m,0,-24,67,88,17,red)
  sideWindow(m,40.6,2,46,29,23,blue,true)
  m.tube(0,0,76,14,3,blue,11)
  ice(m,0,0,78,13)
  for(const k of [-1,1]){
    m.block(k*34,-17,76,14,7,5,blue)
    m.panel(k*34,-20.6,78,11,3,sky)
    m.block(k*38,-23,4,3,3,55,0xffcb46)
  }
  for(const a of [-1,1]){
    m.block(a*43,-7,2,3,3,95,ivory)
    m.face(a===1?red:gold,[a*43,-7,97],[a*43,-7,81],[a*60,-6,90])
  }
  m.tube(-43,-37,0,7,15,blue,8)
  ice(m,-43,-37,15,6)
  for(let j=0;j<8;j++)m.panel(-33+j*9,-24.4,23,5,4,j%2?red:mint)
}
module.exports={windowPane,sideWindow,balcony,planter,roof,awning,envelope,mailbox,door,home,post,kiosk,ice,tile,trim,paint,wood,mint,blue}
