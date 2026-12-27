'use strict'
const {lit,TAU,cos,sin,ink,ivory,red,gold,sea,sky}=require('./model.cjs')
const {home,kiosk,post,blue,wood,mint,trim}=require('./town.cjs')
const {palm,broad,flowers,rocks}=require('./flora.cjs')
function lighthouse(m){
  m.tube(0,0,0,27,7,0x716780,26)
  m.tube(0,0,7,26,5,0xb3a1a0,23)
  for(let i=0;i<5;i++)m.tube(0,0,12+19*i,23-1.7*i,19.1,i%2?red:ivory,23-1.7*(i+1))
  for(let i=0;i<4;i++){
    const y=-22+1.7*i
    m.block(0,y,36+19*i,6,2,10,ink)
    m.panel(0,y-1.2,41+19*i,4,7,i%2?sea:gold)
    m.panel(0,y-1.3,42+19*i,4,1,ivory)
    m.block(0,y-1.6,35+19*i,9,4,2,blue)
  }
  m.block(0,-22,7,13,4,20,blue)
  m.block(0,-24,8,10,2,17,mint)
  m.block(0,-23,26,17,8,3,blue)
  m.panel(0,-25.1,20,6,6,ink)
  m.panel(0,-25.2,21,4,3,sky)
  m.oval(3,-25.3,14,1.3,1,1.3,gold)
  m.block(0,-26,3,16,9,5,ivory)
  m.tube(0,0,106,15,6,ink,20)
  m.tube(0,0,112,21,3,blue)
  const p=[]
  for(let i=0;i<=12;i++){
    const x=cos(i*TAU/12)*19,y=sin(i*TAU/12)*19
    m.tube(x,y,115,.75,10,ink)
    p.push([x,y,125])
  }
  m.cable(p,.9,ink)
  m.tube(0,0,115,12,8,red)
  m.tube(0,0,123,12,3,ink)
  m.tube(0,0,126,11,11,0xffc134)
  m.oval(0,-10,131,7,2,5,ivory)
  for(let i=0;i<6;i++)m.tube(12*cos(i*TAU/6),12*sin(i*TAU/6),125,1,13,blue)
  m.tube(0,0,137,15,3,ink)
  m.tube(0,0,140,16,12,red,1.5)
  m.tube(0,0,152,1,6,ink)
  m.oval(0,0,158,1.6,1.6,1.6,gold)
}
function boat(m){
  // Chined hull with flared bow. Deck at z=28.
  const xs=[-56,-39,29,55],ys=[.6,17,16,11]
  const p=(i,k,z)=>[xs[i]*(.64+z*.36),ys[i]*(.53+z*.47)*k,z*(i===0?36:28)]
  for(let i=0;i<3;i++){
    for(const k of [-1,1]){
      m.face(ivory,p(i,k,0),p(i+1,k,0),p(i+1,k,1),p(i,k,1))
      for(const [a,b,c] of [[0,.29,blue],[.29,.43,red],[.43,.89,ivory],[.89,1,blue]])
        m.face(lit(c,i===0?.02:-.06),p(i,k,a),p(i+1,k,a),p(i+1,k,b),p(i,k,b))
    }
    m.face(0xeeb472,p(i,-1,1),p(i,1,1),p(i+1,1,1),p(i+1,-1,1))
  }
  m.face(0x38538a,p(3,-1,0),p(3,1,0),p(3,1,1),p(3,-1,1))
  m.block(9,0,28,40,27,16,0x1687ad)
  m.block(8,0,44,34,25,18,ivory)
  for(const x of [-3,8,19]){
    m.panel(x,-13,53,9,12,blue)
    m.face(sky,[x-4,-13.1,47],[x-1,-13.1,47],[x+4,-13.1,59],[x+1,-13.1,59])
  }
  m.side(25.1,0,53,20,12,ink)
  m.block(7,0,62,42,31,3,red)
  m.block(13,0,65,4,4,16,ink)
  m.block(13,0,77,14,5,4,ivory)
  m.tube(-20,0,28,1.5,62,wood)
  m.face(red,[-20,0,90],[-38,0,86],[-20,0,81])
  m.cable([[-52,0,34],[-20,0,85],[5,0,64]],.76,ink)
  for(const x of [-31,-10,10,30]){
    m.rod([x,-14,22],[x,-19,22],5,ink,5,12)
    m.oval(x,-19.6,22,2.5,.6,2.5,0xafb5bf)
    m.rod([x,-16,26],[x,-16,31],.8,wood)
  }
  for(const [x,y] of [[-35,4],[38,-7],[43,2]])m.block(x,y,28,11,11,8,gold)
  for(const x of [9,39]){
    for(let i=0;i<8;i++){
      const end=t=>[x+6*cos(t),-17,36+6*sin(t)]
      m.rod(end(i*TAU/8),end((i+1)*TAU/8),2.5,i%2?ivory:red)
    }
  }
}
function lamp(m){
  const r=m.region,a=trim[r],b=r===3?0xdb219d:0x33436b
  m.tube(0,0,0,9,4,ink)
  m.tube(0,0,4,8,15,b,5)
  m.tube(0,0,19,5,3,gold)
  m.tube(0,0,22,3,99,b,2)
  m.tube(0,0,116,5,7,gold)
  m.tube(0,0,123,2.8,8,b)
  m.oval(0,0,133,3,3,4,gold)
  const t=[[-30,0,116],[-20,0,125],[0,0,126],[20,0,125],[30,0,116]]
  m.cable(t,2,b)
  for(const k of [-1,1]){
    const x=k*30
    m.cable([[0,0,95],[k*12,0,99],[k*22,0,113],[x,0,115]],1.6,b)
    m.tube(x,0,112,5,4,ink)
    m.tube(x,0,116,9,3,a)
    m.tube(x,0,119,6,19,0xffc233,10,6)
    m.block(x,-5,122,9,7,13,0xfff5b5)
    for(const y of [-1,1])m.rod([x+y*5,-4,117],[x+y*8,-5,138],1,b)
    m.tube(x,0,138,13,3,b)
    m.tube(x,0,141,12,9,a,1)
    m.tube(x,0,150,1.6,4,gold)
  }
  m.rod([-4,-2,96],[29,-2,96],1,gold)
  m.panel(15,-2.2,74,20,41,a)
  m.panel(15,-2.4,89,20,4,gold)
  m.panel(15,-2.4,57,20,3,gold)
  m.face(a,[5,-2.2,54],[25,-2.2,54],[15,-2.2,45])
  m.fleck(15,-3,73,8,11,ivory)
  m.fleck(15,-4,73,4,5,red)
}
function panel(m){
  const r=m.region,c=trim[r],back=[0x21c8df,0xfba233,0x2e996b,0x502587,0x389bdb,0xda4036][r]
  for(const x of [-33,33]){
    m.block(x,0,0,14,15,8,0x7d7b92)
    m.block(x,0,8,7,7,45,ink)
    for(let i=0;i<3;i++)m.block(x,0,12+i*10,8,8,5,gold)
    m.block(x,-6,39,7,23,2,ink)
    m.block(x,-18,41,15,6,6,c)
  }
  m.block(0,0,42,115,9,72,ink)
  m.panel(0,-4.6,78,111,68,ivory)
  m.panel(0,-4.8,78,105,62,back)
  for(let i=0;i<6;i++){
    const h=i%2?18:24
    m.face(lit(back,.17),[-52,-5,47+i*10],[52,-5,47+i*10+h*.5],[52,-5,51+i*10+h*.5],[-52,-5,51+i*10])
  }
  for(const x of [-50,50])for(const z of [49,107])m.oval(x,-5,z,1.6,1.2,1.6,ink)
}
function billboard(m){
  panel(m)
  m.oval(-3,-7,83,24,2,22,0xffdd50,24,12)
  m.face(red,[1,-9,103],[2,-9,69],[-24,-9,69])
  m.face(ivory,[5,-9,98],[6,-9,69],[24,-9,69])
  m.face(ink,[-32,-9,66],[27,-9,66],[22,-9,59],[-18,-9,59])
  for(let i=0;i<5;i++)m.oval(i*20-40,-11,53,13,1,5,blue)
  for(const x of [-28,30]){
    m.cable([[x-8,-9,92],[x,-9,88],[x+6,-9,94]],2,ivory)
  }
}
function parasol(m){
  m.tube(0,0,0,10,3,blue)
  m.tube(0,0,3,2,79,ivory)
  const n=12
  for(let i=0;i<n;i++){
    const a=i*TAU/n,b=(i+1)*TAU/n
    const p=(t,r,z)=>[r*cos(t),r*sin(t),z]
    const c=lit(i%2?ivory:red,-.12*(1+cos(a)))
    m.face(lit(c,.2),p(a,25,77),p(b,25,77),[0,0,82])
    m.face(c,p(a,25,77),p(b,25,77),p(b,54,58),p(a,54,58))
    m.face(lit(c,-.12),p(a,54,58),p(b,54,58),p((a+b)*.5,53,51))
    m.rod([0,0,82],p(a,25,77),.57,ivory)
  }
  m.tube(0,0,82,2.3,5,gold)
  for(const x of [-27,24]){
    for(const k of [-13,13]){
      m.rod([x+k,-26,0],[x+k,7,36],1.7,wood)
      m.rod([x+k,-18,17],[x+k,4,0],1.5,wood)
    }
    for(let i=0;i<5;i++){
      const a=x-12+i*4.8,b=a+4.8,c=i%2?ivory:sea
      m.face(c,[a,-18,15],[b,-18,15],[b,-5,9],[a,-5,9])
      m.face(c,[a,-5,9],[b,-5,9],[b,7,35],[a,7,35])
    }
  }
  m.tube(0,-17,0,1.5,16,wood)
  m.tube(0,-17,16,9,2,ivory)
  m.tube(0,-17,18,3,6,gold,4)
  m.rod([0,-17,24],[3,-17,29],.9,red)
}
module.exports={lamp,panel,harbor:[palm,m=>broad(m,1),flowers,rocks,home,kiosk,lighthouse,boat,lamp,billboard,parasol,post]}
