'use strict'
const { Stack } = require('./voxel.cjs')
const {abs,sqrt,cos,sin,atan2,min,max,floor}=Math
const INK=1, M=64, S=80, A=96, D=112
const sq=x=>x*x
const between=(x,a,b)=>a<=x&&x<b
const fade=(a,b,t)=>a+(b-a)*t
// Cross sections are [longitudinal position, half width, top height].
function profile (line) {
  return y=>{
    if(y<line[0][0]||y>=line[line.length-1][0]) return null
    let i=1
    while(y>=line[i][0]) i++
    const a=line[i-1], b=line[i], t=(y-a[0])/(b[0]-a[0])
    return [fade(a[1],b[1],t),fade(a[2],b[2],t)]
  }
}
function decal07 (x,y) {
  if (abs(y)>3.24)return false
  if (between(x,-5,-.59))return x<-3.6||x>-2.04||abs(y)>1.94
  return between(x,.44,5.03)&&(y<-1.82||abs(x-2.82+y*.5)<.88)
}
// Wheels are coaxial cylinders with shaped sidewalls and inset alloys.
function wheels (car,v) {
  for(const y0 of v.axles) {
    const r=v.rad, outer=v.wheelX
    car.pair(outer-7,y0-r,0,outer,y0+r,r*2,(x,y,z)=>{
      const d=sqrt(sq(y-y0)+sq(z-r)), depth=outer-abs(x)
      if(d>r-max(0,.8-depth)) return
      const phi=atan2(z-r,y-y0)
      if(depth>1.4) return d<r-.5?10:z<r*.55?10:11
      if(d>r*.75) return d>r*.91?10:z>r*1.08?13:11
      if(d>r*.65) return v.rim?v.rim+(z>r?9:5):z>r?7:5
      if(d>r*.55) return d>r*.62?4:v.rim?v.rim+7:8
      if(d<1.1)return 3
      if(d<1.7)return 6
      if(sin(phi*(v.spokes||5)+.42)>.04)return v.rim?v.rim+(z>r?8:6):z>r?9:7
      return d<r*.38?3:10
    })
  }
}
// Cut wheel wells and stamp a contoured flare into the side panels.
function shell (car,v) {
  const section=profile(v.hull)
  const base=v.base||3
  let py,p
  car.box(-26,-51,base,26,51,25,(x,y,z)=>{
    if(y!==py){p=section(y);py=y}
    if(!p)return
    const [half,deck]=p, u=abs(x)
    const wheel=min(abs(y-v.axles[0]),abs(y-v.axles[1]))
    const ring=sqrt(sq(wheel)+sq(max(0,z-v.rad)))-v.rad
    const bevel=max(0,z-deck+1.65)
    const w=half-max(0,base+2-z)*.38-bevel*.65+max(0,1.1-abs(ring-1.4)*.5)
    if(u>=w||z>=deck)return
    if(ring<.9&&u>v.wheelX-7)return
    if(y>v.axles[1]&&u>v.wheelX-7&&z<6.6)return
    if((ring<.92&&u>v.wheelX-7.55)||z<base+.55)return 2
    if(ring<3.65&&u>w-1.4){
      if(v.clad)return ring<1.35?1:ring>3.2?M+2:z>v.rad?4:2
      if(ring<1.42)return M+2
      if(ring<2.64)return z>v.rad?M+9:M+5
      return z>v.rad?M+5:M+3
    }
    const top=z>deck-.48&&u<half-1.2
    if(top){
      const special=v.deck?.(x,y,z)
      if(special!=null)return special
      if(u>=half-2.3)return M+10
      if(u>half-4.8)return M+6
      if(u>half-5.6)return M+3
      return (v.stripes?.(u,y)?S:M)+(y<0?7:6)
    }
    const shade=bevel>0?9:z>=deck-2.8?6:z>=deck-3.75?8:z>=10?5:z>=9?2:z>8?6:z>base+2?4:z>=base+1.55?6:2
    const side=v.side?.(x,y,z)
    if(side!=null)return side
    return M+shade
  })
}
function cabin (car,v) {
  const cfg=v.cab, shape=profile(cfg.shape)
  const {front,rear,roof,belt,pillar}=cfg
  const fSlope=max(1,(roof-belt)/(front-cfg.shape[0][0]))
  const rSlope=max(1,(roof-belt)/(cfg.shape.at(-1)[0]-rear))
  let py,p
  car.box(-22,-37,belt-3,22,48,38,(x,y,z)=>{
    if(y!==py){p=shape(y);py=y}
    if(!p)return
    const [half,height]=p
    const u=abs(x),top=height-z
    const fromEdge=half-u-(z-belt)*cfg.slope-max(0,.95-top)*.86
    if(top<0||fromEdge<0||z<cfg.floor) return
    if(z<=belt) return z<belt-.9?M+5:M+9
    const cap=z>=roof-1.35||between(y,front,rear)
    if(cap&&z>roof-1.8){
      if(fromEdge<.65)return M+6
      if(fromEdge<2)return M+10
      const paint=v.roof?.(x,y,z)
      if(paint!=null)return paint
      if(v.stripes?.(u,y))return S+10
      if(fromEdge<3.65)return M+6
      if(fromEdge<4.75)return M+9
      const r=x+.73*y
      if(between(r,2,6)||between(r,7.5,8.6))return M+9
      return M+(z>=roof-.75?8:7)
    }
    if(top<.74*(y>rear?rSlope:fSlope)&&fromEdge>1.26&&!cap){
      if(fromEdge<2.18||z<belt+.85)return INK
      if(z>roof-2.3)return 14
      if(y>rear) {
        const a=u-(z-belt)*.67
        if(between(z,belt+1,belt+2)&&abs(x)<5.2)return 2
        if(z<belt+5.75&&u>5.6&&u<11.5)return z>belt+4.9?4:2
        if(v.driver&&sq(x+8)+sq(z-belt-5.3)<10.5)return z>belt+7.36?24:23
        if(between(a,5,7)||between(a,8.1,8.86))return x<0?19:18
        return z>roof-4?17:z>roof-7?16:15
      }
      const glint=x+(z-belt)*.9
      if(between(glint,10,13)||between(glint,-10,-8.7))return 19
      if(abs(x)<3&&z>roof-4.4)return 4
      if(v.driver&&x<0){
        const fx=x+7.8,fy=z-belt-4.45
        if(sq(fx)+sq(fy)<12.8){
          if(fy>1.5)return abs(fx)<1.1&&fy<3.4?8:25
          if(fy>.52)return fx<1.75?23:24
          if(abs(fx)>2.24||fy<-1.95)return 2
          return fy>-.67&&between(abs(fx),.65,1.6)?1:60
        }
        if(fy<-2.1&&abs(fx)<5.3)return abs(fx)<3.3?3:35
      }
      if(u<14&&u>3&&z<belt+6)return z>belt+4.6?3:2
      return z>roof-5?18:z>roof-9?17:15
    }
    if(fromEdge<1.1){
      if(top<1.65||y>cfg.last||y<cfg.first)return top<.8?M+10:M+6
      if(z<belt+1.1||z>roof-2.7||top<2.55||y>cfg.last-1.1||y<cfg.first+1)return 14
      if(abs(y-pillar)<1.4)return 2
      const shine=y+(z-belt)*.6
      if(between(shine,-4,-2)||between(shine,21,22))return 19
      return z>roof-6?17:z>belt+3?16:15
    }
    return M+5
  })
}
// Mirrors and bumpers are built separately so their geometry is legible at
// grazing angles where painting the shell would compress an entire feature.
function mirrors(car,y,z,material=A){
  car.pair(19,y-1,z-2,23,y+1,z,2)
  car.pair(21,y-1.65,z-1.6,25.3,y+1.6,z+1.8,(x,j,k)=>{
    const u=abs(x)
    if(u>24.65&&(k>z+1.1||k<z-1))return
    if(j>y+.8&&u<24.5&&u>21.5&&abs(k-z)<1)return 19
    return material+(k>z+.8?9:k>z-.75?6:3)
  })
}
function bumper(car,front,z0,z1,w,extent,paint){
  const f=front?-1:1
  car.box(-w,front?-extent:extent-6,z0,w,front?-extent+6:extent,z1,(x,y,z)=>{
    const u=abs(x)
    if(u>=w-max(0,abs(y)-extent+2.25)*.97-max(0,z0+.84-z))return
    return paint(u,z,x,y*f)
  })
}

const mint={
  driver:true,
  axles:[-29,28],rad:8.35,wheelX:22,spokes:5,
  hull:[[-44,18.5,16.8],[-41,21.7,17.8],[-29,21.75,18.5],[-18,21.5,19.4],[18,21.5,19.4],[32,21.85,19.8],[41,21.5,20],[44,19.5,19.5]],
  stripes:u=>between(u,1.1,4.4),
  deck:(x,y,z)=>{
    if(between(y,-24.5,-22.8)&&between(abs(x),6,13.8))return 3
    if(between(y,-42,-41))return M+3
  },
  side:(x,y,z)=>{
    const dy=y*Math.sign(x), dz=z-11.75
    if(between(y,8.75,13.25)&&between(z,14,16))return z<15.3?2:5
    if(between(y,15,15.7)||between(y,-16.8,-16.2))return M+2
    if(dy*dy+dz*dz<43.5)return decal07(-dy,-dz)?INK:8
  },
  cab:{shape:[[-21,20,19],[-6.5,20.8,31.2],[-3,20.8,32.2],[18.7,20.8,32.2],[22,20.8,31.3],[40,20,19]],
       floor:18.5,belt:19.9,roof:32.2,front:-6.5,rear:22,slope:.285,first:-16,pillar:15,last:32}
}

function hero(car){
  shell(car,mint)
  cabin(car,mint)
  wheels(car,mint)
  mirrors(car,-13.35,21.7)
  // White rally lamps, slit radiator and fog lights.
  bumper(car,true,3,11,22.4,46,(u,z)=>{
    if(z<4.1)return 2
    if(z>10)return M+9
    if(between(u,11,18.6)&&between(z,7.8,10))return z>9?30:29
    if(between(z,4.6,7.7)&&(u<10.6||between(u,13,17.5)))return z<5?5:1
    return z>7?M+6:M+4
  })
  car.box(-20.2,-44.75,11,20.2,-42.7,16.75,(x,y,z)=>{
    const u=abs(x)
    if(u<8.8)return z<13.4?2:(mint.stripes(u)?S+7:M+6)
    if(z<11.6||z>16.1||u<9.6||u>19.65)return INK
    if(u>17.2)return z>14?30:29
    if(u>16.6)return 3
    return z>15?7:z<12.4?40:42
  })
  // A wide black lamp panel wraps around the rear quarter.
  car.box(-21,42,11,21,44.6,18.4,(x,y,z)=>{
    const u=abs(x)
    if(u>20.1&&y>43.5)return
    if(z<11.5||z>17.7)return M+4
    if(z>17.3||z<11.9)return INK
    if(u<8.4) {
      if(u<3.35&&between(z,13.25,16.6))return abs(z-13.7-u*.71)<.54?24:9
      if(u<6.1&&between(z,15.4,16.35))return 7
      if(u<4.85&&between(z,13.9,14.74))return 6
      return 2
    }
    if(u>19.65||between(u,16.1,17.1)||between(u,11.1,12))return 22
    if(u>17.1&&z>=14.5)return z>16?31:30
    if(u<11.65&&z<14.5)return 7
    return z>16?26:z>14.4?25:z>13?24:23
  })
  bumper(car,false,3,11.7,22.4,46,(u,z,x)=>{
    if(z<6.6&&u>15)return
    if(u<6.75&&between(z,5.15,10.76)) {
      if(u>5.7||z<5.75||z>10)return 2
      return between(z,7.1,8.65)&&((x>-3.7&&x<.4)||x>1.2&&x<3.9)?2:9
    }
    if(z<4.3)return 2
    if(z<6.2&&u>11&&u<17)return 22
    return M+(z>10.7?9:z>8.3?6:z>7.4?3:5)
  })
  car.pair(10,42,3.1,14,46.5,6.5,(x,y,z)=>sq(abs(x)-12)+sq(z-4.75)<1.62?INK:5)
  // Twin supports and the small mint wing above the rear window.
  car.pair(16.1,36,19,18.6,42,23,(x,y,z)=>M+(z<21?3:y>41?5:7))
  car.box(-20.4,38.2,22.3,20.4,44.4,24.7,(x,y,z)=>{
    if(z<23.15)return 2
    if(z>24.1)return (mint.stripes(abs(x))?S:M)+(y>43.4?10:7)
    return M+4
  })
}

// A rear plate and small tailpipes. Lamps and fascias are model-specific.
function plate (x,z) {
  if(abs(x)>=6.3||abs(z)>2.95)return
  if(abs(x)>5.4||abs(z)>2)return INK
  if(between(z,-.79,.9)&&(between(x,-3.5,-1.55)||between(x,-.68,3.75)))return 3
  return 8
}
function exhaust(car,x,y,z,r=1.8){
  car.pair(x-r,y-4,z-r,x+r,y,z+r,(u,j,k)=>{
    const d=sq(abs(u)-x)+sq(k-z)
    if(d<=r*r) return d<r*r*.53||j<y-.6?1:k>z?6:4
  })
}
function dotLight (d,r){
  if(d>r+.22)return 1
  if(d>r-.56)return 22
  if(d>r-1.44)return 25
  if(d>r-1.95)return 24
  return 27
}
function scarlet(car){
  // Low two-seater with twin pop-up lamps, short flying buttresses and an
  // offset white strip that runs all the way from nose to integrated spoiler.
  const stripe=x=>between(x,-10.1,-4.4)||between(x,-2.8,-1.65)
  const cfg={
    axles:[-27.5,26.75],rad:8.08,wheelX:22.8,spokes:6,
    hull:[[-44,17,12.5],[-39,21.6,14.6],[-29,22.6,17.2],[-17,21.85,17.6],[-10,21,17.7],[12,21,17.55],[23,22.6,17.9],[36,22.55,17.86],[43,20.8,17]],
    deck:(x,y,z)=>{
      if(abs(x)<15.6&&between(y,-23,-19))return (floor(y)&1)?3:1
      if(y>25&&y<35&&abs(x)<14)return (floor(y/1.33)&1)?2:4
      if(stripe(x))return S+9
      if(abs(x)<7&&between(y,-40,-39.3))return M+2
    },
    roof:(x,y)=>stripe(x)?S+9:undefined,
    side:(x,y,z)=>{
      if(between(y,9.2,17.7)&&z>7.1&&z<14.5&&y+z*.35>15)return y+z*.35>16.75?2:S+7
      if(z<6.1)return S+(z>5.3?9:5)
      if(abs(y+14.5)<.47||abs(y-9.6)<.54)return M+2
      if(between(y,3,7.35)&&between(z,13,14.74))return 2
      if(z>8.5&&z<9.73)return S+9
    },
    cab:{shape:[[-20,19.5,17.3],[-1.5,20,27.55],[2,20,28],[12,20,28],[15.9,20,27.55],[27,19,17]],
         floor:16.6,belt:17.95,roof:28,front:-1.5,rear:15.9,slope:.39,first:-15.5,pillar:14,last:20}
  }
  shell(car,cfg); cabin(car,cfg); wheels(car,cfg); mirrors(car,-11,19.3,M)
  car.pair(14.2,13,16.8,18.9,32,27.2,(x,y,z)=>{
    const u=abs(x)
    if(z>27.1-(y-13)*.52||u>18.9-(z-17)*.31)return
    return z>26-(y-13)*.52?M+8:M+4
  })
  car.pair(10.7,-38,13.7,20,-28.85,21.45,(x,y,z)=>{
    const u=abs(x)
    if(z>20.2-(y+38)*.35)return
    if(z>19.44-(y+38)*.35)return M+6
    if(y>-37.4)return z<16.1?M+5:2
    if(z<15.4||u<11.7||u>19||z>19.15)return 1
    return z>18.3?8:z>16.26?42:6
  })
  bumper(car,true,2.25,12.8,22.65,46,(u,z,x)=>{
    if(z<3.65)return 1
    if(z<5.05)return S+8
    if(z<8.05&&u<12.8)return 2
    if(between(u,13.8,19.85)&&between(z,6,8.96))return u>17.3?30:7
    return (stripe(x)?S:M)+(z>11.5?8:z>8.9?6:4)
  })
  bumper(car,false,3.25,17.45,22.45,44.5,(u,z,x,y)=>{
    if(u>15&&z<6.6)return
    if(z<6.2)return 2
    if(z<8)return S+8
    if(z<9.85)return M+6
    if(z<16.87){
      const p=plate(x,z-12.8)
      if(p)return p
      return dotLight(sqrt(sq(min(abs(u-10),abs(u-17)))+sq(z-13.2)),3.25)
    }
    return stripe(x)?S+8:M+5
  })
  car.box(-21.25,39.15,17,21.25,44.55,19.6,(x,y,z)=>{
    if(z>17.35+(y-39)*.48||abs(x)>21-(y-39)*.08)return
    return (stripe(x)?S:M)+(z>16.6+(y-39)*.48?8:4)
  })
  exhaust(car,11.2,45.7,4.3)
}

function satsuma(car){
  // Citrus pickup. The two crates have their own slatted sides and real,
  // individually cut fruit so the top-down sprite shows the cargo too.
  const cfg={
    axles:[-27.4,29.6],rad:8.22,wheelX:21.6,spokes:5,
    hull:[[-42,19.65,20.25],[-40,21,20.6],[-24,21.1,20.9],[-12,21,21],[5,21,21],[6,21,19.3],[42,21.25,19.3],[44,20,19.3]],
    deck:(x,y,z)=>{
      if(y>6.15&&abs(x)<18.97)return 32
      if(y<-25.6&&between(abs(x),10.7,13.4))return S+7
      if(between(y,-25,-23)&&abs(x)<16)return 4
      if(abs(x)>14.5&&abs(x)<15.4)return M+4
    },
    side:(x,y,z)=>{
      if(abs(y-4.25)<.6||abs(y+17.35)<.6)return M+2
      if(z<6.32)return 3
      if(z<9.8)return S+6
      if(between(y,-3,2)&&between(z,16.5,18.6))return 3
      if(y<-1&&sq(y+7)+sq(z-13)<23)return sq(y+7)+sq(z-13)<9.5?29:8
      if(between(y,10,41)&&between(z,13,15.45))return S+7
    },
    cab:{shape:[[-22.5,20.9,20.5],[-15,20.9,33.45],[-12,21,34.8],[3.5,21,34.8],[5,20.8,33.5],[6,20.8,20.65]],
         floor:20.36,belt:21.4,roof:34.8,front:-15,rear:5,slope:.16,first:-19,pillar:2,last:3}
  }
  shell(car,cfg); cabin(car,cfg); wheels(car,cfg); mirrors(car,-18,24.2,A)
  // Thin trim runs along the side of the bed.
  car.pair(19.15,5,18,21.45,44,20.35,(x,y,z)=>z>19.5?M+9:M+5)
  car.box(-20.5,43,9,20.5,44.75,20,(x,y,z)=>{
    const u=abs(x)
    if(u>16)return z<12.6?29:z<15.3?24:z<16.5?26:22
    if(u>14.6)return M+3
    if(sq(x)+sq(z-14)<13)return z>15.6?30:29
    if(abs(z-17.35-x*.47)<1.28&&x>0&&x<3.55)return 50
    return M+(z>19?9:z<11.4?4:6)
  })
  bumper(car,false,5.1,10.4,22,46.5,(u,z,x)=>{
    if(u>15&&z<6.6)return
    return plate(x,z-7.95)??(z>9.3?6:z>6.28?3:2)
  })
  bumper(car,true,4.8,11.25,21.35,44,(u,z)=>{
    if(z<6.4)return 2
    if(between(u,11.75,18)&&between(z,7.5,9.8))return 30
    return z>9.68?6:3
  })
  car.box(-19.65,-42.84,10.7,19.65,-41.2,19.3,(x,y,z)=>{
    const u=abs(x)
    if(u<10)return u<1.37&&abs(z-15)<1.8?9:floor(z)%2?2:4
    const d=sqrt(sq(u-15)+sq(z-15.1))
    if(d<2.7)return z>15?42:41
    if(d<3.65)return 6
    return 2
  })
  // Corner brackets, two crates and sixteen oranges at staggered heights.
  for(const offset of [8.9,-8.9]){
    car.box(offset-8.55,8.6,19.2,offset+8.55,41.8,25.3,(x,y,z)=>{
      const u=abs(x-offset)
      if(u<7.4&&y>10&&y<40.7)return 55
      if(u>6.4&&y>39.6)return z>24.3?6:4
      if(z>=24.34)return 35
      if(z<20||between(z,21.7,22.5))return 32
      return u<1.1?34:33
    })
    for(let j=0;j<4;j++)for(let i=0;i<2;i++){
      const px=offset-3.83+i*7.56,py=13.9+j*7.54,pz=26.1+((j*11+i*3+(offset>0?1:0))%4)*.53
      car.box(px-3.8,py-3.8,pz-3.56,px+3.8,py+3.8,pz+3.56,(x,y,z)=>{
        if(sq((x-px)/3.54)+sq((y-py)/3.48)+sq((z-pz)/3.45)>1)return
        if(z>pz+2.15&&abs(y-py-.74)<1.27&&abs(x-px-.3)<1.56)return abs(x-px)<.65?49:51
        if(z>pz+1.4&&x<px-.6&&y<py-1.26)return 31
        return z>pz+1.8?30:z>pz-.92?29:28
      })
    }
  }
  // Dark tie-downs are wrapped around the goods.
  for(const y of [17.75,32.9]){
    car.box(-19.5,y-1,19.5,19.5,y+1,29.1,(x,j,z)=>{
      if(abs(x)<18.1&&z<27.48)return
      return z>28.2?A+4:A+2
    })
  }
}

function cedar(car){
  // Compact expedition 4x4 with dark flares and a fifth, vertical wheel.
  const cfg={
    axles:[-27.5,26.1],rad:10.24,wheelX:23.5,spokes:6,clad:true,rim:S,base:6.4,
    hull:[[-42,19.8,23],[-40,22.5,23.5],[-22,22.7,23.9],[0,22.5,23.8],[29,22.45,23.8],[39,22.4,23.5],[41,20.3,23.5]],
    deck:(x,y,z)=>{
      if(abs(x)<9.86&&y>-39&&y<-27.6)return between(y,-38,-36)||between(y,-34.8,-32.8)||between(y,-31.86,-29.86)?2:M+5
      if(abs(x)>13&&abs(x)<16.2)return S+7
    },
    side:(x,y,z)=>{
      if(z<9)return 2
      if(z<11.35)return 4
      if(between(y,2,6.5)&&between(z,18,20))return 2
      if(between(y,7.5,8.6)||between(y,-15,-14.15))return M+2
      if(between(z,13.7,16.5))return S+7
      if(abs(z-17.7)<.46)return S+9
    },
    cab:{shape:[[-21.75,21.78,23.2],[-13.2,21.9,37],[-10.73,21.9,38.2],[34.6,21.6,38.2],[37.6,21.5,37.5],[40.2,21.5,23.2]],
         floor:22.75,belt:24.11,roof:38.2,front:-13.2,rear:37.6,slope:.17,first:-16.35,pillar:8,last:34.5}
  }
  shell(car,cfg); cabin(car,cfg); wheels(car,cfg); mirrors(car,-15.2,26.25,M)
  // Side steps, roof rails and a roof-mounted duffel.
  car.pair(20.5,-15.9,6.25,23.95,14.8,8.95,(x,y,z)=>z>8.05?6:2)
  car.pair(15,-12,37.8,17.65,33.3,41.5,(x,y,z)=>{
    if(z<39.42&&abs(y-11)>1.75&&between(y,-9.7,30.9))return
    return z>40.74?5:2
  })
  for(const y of [-8,10,30])car.box(-16.25,y,38.2,16.25,y+2.67,39.75,3)
  car.box(-12.75,12.6,38.2,12.75,29.4,44.4,(x,y,z)=>{
    const u=abs(x)
    if(u>12.8-max(0,z-42.8)||abs(y-21)>8.4-max(0,z-42.8))return
    if(between(u,6.5,8.57)||abs(y-21)<1.16)return 2
    return z>43.52?A+7:z>41.9?A+5:A+3
  })
  bumper(car,true,6.8,14.25,23.3,45.25,(u,z)=>{
    if(z<8.4)return 2
    if(between(u,13.5,19.9)&&between(z,10.1,12.32))return 30
    return z>13.2?5:3
  })
  car.box(-20.3,-42.84,14,20.3,-41.2,22.35,(x,y,z)=>{
    const u=abs(x)
    if(u<10.7)return u<1.37&&abs(z-17.7)<1.8?8:floor(u/1.65)%2?2:4
    const d=sqrt(sq(u-15.5)+sq(z-17.9))
    if(d<2.9)return z>18.55?42:41
    if(d<3.65)return 5
    return 2
  })
  car.pair(2.3,-46,10,10,-41,17.65,(x,y,z)=>{
    const d=sqrt(sq(abs(x)-6.1)+sq(z-13.85))
    if(d>3.7)return
    if(d>2.74)return 2
    return z>14.5?31:30
  })
  bumper(car,false,6.5,13.5,23.25,44,(u,z,x)=>{
    return plate(x,z-9.62)??(z>12.4?5:z>8.8?3:2)
  })
  car.pair(15.6,40,13.15,21.1,42.2,22.6,(x,y,z)=>{
    if(abs(x)<16.4||abs(x)>20.32||z>21.7||z<14)return 2
    return z<16.27?30:z<18?41:z<20.2?24:25
  })
  car.pair(13.2,41.7,13.7,14.63,42.6,29.3,(x,y,z)=>between(z,15,24)?4:undefined)
  car.box(-11,39,12.5,11,48.4,33.5,(x,y,z)=>{
    const d=sqrt(sq(x)+sq(z-23))
    if(d>10.3-max(0,y-47.2))return
    if(d>9.2&&y<47.5)return floor(atan2(x,z-23)*8)%2?10:12
    if(d>7.1)return z>26?12:10
    if(d>6.34)return 5
    if(d>4.9)return S+7
    if(d<1.78)return 4
    return cos(atan2(x,z-23)*6)>-.25?2:S+6
  })
  for(const x of [-11,-3.75,3.75,11]){
    car.box(x-3,-13,38,x+3,-9,42.8,(u,y,z)=>y<-12.45&&abs(u-x)<2.1&&abs(z-40.45)<1.42?31:2)
  }
}

function neon(car){
  // Flared street racer. Splitter, asymmetric bolt and a deep three-plane
  // rear wing are readable in silhouette as well as in the night palette.
  const cfg={
    axles:[-29,28],rad:8.6,wheelX:24.3,spokes:7,rim:S,base:2,
    hull:[[-47,18,13],[-43,22.45,15.3],[-30,23.9,18.45],[-20,22.75,18.6],[-13,21.8,18.34],[8,21.95,18.5],[22,23.75,19.1],[32,24.1,19.65],[44,22.7,19],[46.8,19.4,18.4]],
    deck:(x,y,z)=>{
      const u=abs(x)
      if(u<12&&between(y,-39,-26.5)){
        if(u<10&&between(y,-37,-28))return floor(y/2)&1?1:3
        return S+6
      }
      if(between(u,14,16.5))return A+6
      if(between(u,12.2,13.77))return S+7
    },
    side:(x,y,z)=>{
      if(z<5.8)return z<3?S+9:2
      if(abs(y-10.2)<.63||abs(y+15.7)<.6)return M+2
      if(between(y,3,8)&&between(z,14,15.16))return 2
      const bolt=z-.26*y-(y>0?7.7:11.5)
      if(between(bolt,0,2.6))return S+8
      if(between(bolt,3.54,5.5))return A+6
      if(between(y,11,15)&&z>7.1&&z<14)return 3
    },
    cab:{shape:[[-22,19.85,18.1],[-4.5,20.7,28.7],[1,20.8,29.45],[14,20.8,29.45],[17,20.9,28.6],[35,20.42,18.9]],
         floor:17.86,belt:18.7,roof:29.45,front:-4.5,rear:17,slope:.352,first:-15.1,pillar:11,last:26.8},
    roof:(x,y,z)=>{
      if(abs(x)<9.6&&y>2.4&&y<12.4){
        const u=x+1.68*(y-7.6)+(y<7.4? -2.2:2.2)
        if(abs(u)<2.14)return S+9
        if(between(u,3.2,4.3))return A+6
      }
      if(abs(x)>12.35&&abs(x)<14.1)return S+6
    }
  }
  shell(car,cfg); cabin(car,cfg); wheels(car,cfg); mirrors(car,-12.5,20.4,A)
  car.pair(22,-19,1.7,23.5,18,4.85,(x,y,z)=>z<2.94?S+8:2)
  bumper(car,true,2,13.87,23.75,48.45,(u,z,x,y)=>{
    if(z<3.3)return S+9
    if(z<4.65)return 2
    if(z<9.14&&u<11.53)return (floor(u/1.7)&1)?1:3
    if(z<8.74&&u>14.1&&u<20.34)return 1
    if(z>11&&u>8&&u<19.6)return 1
    return M+(z>12?7:z<7?3:5)
  })
  car.pair(6.4,-48.45,10.8,20.68,-42.47,15.3,(x,y,z)=>{
    const u=abs(x),h=z-11.03-(u-6.4)*.10
    if(h>2.52||y<-48.38+max(0,u-17)*.64)return
    if(h<0||h>2.01||u<7.25||u>19.76)return 2
    return u<10||u>17.15?S+8:42
  })
  bumper(car,false,2.3,18.53,23.65,47.5,(u,z,x,y)=>{
    if(u>17&&z<5.4)return
    if(z<3.5)return S+8
    if(z<7.41)return u>8.7&&u<16?3:1
    if(z<12.3)return plate(x,z-9.83)??(z<8.2?M+3:M+5)
    if(z>17.42)return M+7
    if(u<5.65)return z<14.3?1:S+4
    if(u>20.75||abs(u-13.36)<.54||z<13.1||z>16.72)return 22
    return z>15.5?27:z>14.6?24:25
  })
  exhaust(car,10.75,48.35,5.62,2.12)
  exhaust(car,15.34,48.35,5.62,2.12)
  car.pair(12.25,37.5,18.7,14.72,44.1,28.5,(x,y,z)=>y<38+(z-19)*.32?undefined:y>43?4:2)
  car.box(-24.2,38.3,27.53,24.2,46,30.1,(x,y,z)=>{
    if(z<28.23)return 1
    if(z<29.35)return S+7
    if(abs(x)>16&&abs(x)<20)return A+6
    return y>44.42?S+7:M+4
  })
  car.pair(22.84,37,25.5,24.48,47.12,31.6,(x,y,z)=>{
    if(y<40&&z>29)return
    return z>30.2?S+6:z<27.45?2:A+6
  })
}

function frost(car){
  const cfg={
    axles:[-29,29.75],rad:8.79,wheelX:22.8,spokes:8,base:4,rim:S,
    hull:[[-46,18.2,17.75],[-43,21.7,18.6],[-32,22.6,19.5],[-18,21.8,20],[12,21.84,20],[28,22.68,20.65],[43,21.93,20.66],[46,19.64,20.25]],
    deck:(x,y,z)=>{
      const u=abs(x)
      if(u<14&&between(y,-27,-23.35))return u>8.2?4:undefined
      if(y<0&&u<-y*.56-7.44)return u<-y*.56-10?S+8:A+6
      if(u>14.3&&u<17)return A+6
      if(y>0&&u<7.4)return S+8
    },
    side:(x,y,z)=>{
      if(z<7.1)return A+5
      if(abs(y+.2)<.54||abs(y-16.1)<.54||abs(y+16.23)<.54)return M+3
      if((between(y,-7,-2.35)||between(y,8.6,13.2))&&between(z,15.3,17.1))return 3
      const line=abs(z-11.85)*1.42+y
      if(abs(line-9.7)<3)return D+6
      if(abs(line-2.44)<3.5)return A+6
      if(abs(line+6)<3.92)return S+9
    },
    roof:(x,y,z)=>abs(x)<11.4?(abs(x)>9.36?A+6:S+9):undefined,
    cab:{shape:[[-22,20.46,19.75],[-7.5,20.7,31.36],[-4.75,20.7,32.5],[14.3,20.6,32.5],[17.3,20.6,31.46],[32.6,20.6,20.36]],
         floor:19.32,belt:20.4,roof:32.5,front:-7.5,rear:17.3,slope:.29,first:-17,pillar:.3,last:24.67}
  }
  shell(car,cfg); cabin(car,cfg); wheels(car,cfg); mirrors(car,-14,22.3,D)
  // Intake scoop and a low roof vent.
  car.box(-7.8,-36.4,18.6,7.8,-24.84,22.7,(x,y,z)=>{
    const h=22.61-(y+36.4)*.23
    if(z>h)return
    return abs(x)<6.4&&y<-35.51&&z<h-.92?1:S+8
  })
  car.box(-6.56,-4,32.4,6.56,3.73,35.21,(x,y,z)=>{
    const h=35.21-(y+4)*.26
    if(z>h)return
    return y<-3&&z<34.13?2:A+6
  })
  car.pair(16.8,36.8,20.1,19.74,43.6,27.5,(x,y,z)=>z<21.95?A+3:M+6)
  car.box(-20.5,37.9,25.4,20.5,44.36,28.3,(x,y,z)=>{
    if(z<26.4)return 2
    return abs(x)>17?D+6:y<43?S+8:A+6
  })
  bumper(car,false,4.24,19.96,22.47,47.1,(u,z,x,y)=>{
    if(u>15&&z<6.6)return
    if(z<7.45)return 2
    if(z<10.53)return A+5
    if(u<7.6)return plate(x,z-13.95)??(z>17.67?A+6:M+3)
    if(u>9.2&&u<20.41&&z>12.15){
      if(z>18.75||u<10.04||z<13.12||u>19.5)return 22
      return z<14.56?23:z<16.25?7:z<17.75?24:26
    }
    return (z>11?M:S)+7
  })
  exhaust(car,12.7,48.1,6.79,2.3)
  bumper(car,true,4,17.78,22.62,47.5,(u,z,x,y)=>{
    if(z<5.8)return A+5
    if(z<10.01&&u<11.7)return 3
    if(z>12.55&&u<8.9)return 2
    if(u>9.42&&u<19.45&&z>13.1)return u<10.61||u>18.86||z<14||z>16.9?3:42
    return S+(z>10.5?8:6)
  })
  // Four round amber fog lamps, the outer pair stepped slightly backward.
  for(const x of [4.68,13.89]){
    const y0=x>10?-49.24:-50.2
    car.pair(x-4.64,y0,6.9,x+4.63,-44,16.35,(u,y,z)=>{
      const d=sqrt(sq(abs(u)-x)+sq(z-11.63))
      if(d>4.58)return
      if(d>4.15||y>y0+1.12)return 2
      if(d>3.54)return 6
      if(d>2.85)return 29
      return z>12.73?43:z>10.6?31:30
    })
  }
  // Flexible red mud flaps.
  for(const y of [-20,38.9])car.pair(16.7,y,.96,22.68,y+1.11,8.9,(x,j,z)=>z<2.55?D+7:D+4)
}

function midnight(car){
  // Long hood, narrow waist and a falling roofline, with a narrow chrome
  // bumper and three vertical tail lights on each side.
  const cfg={
    axles:[-30.9,30.1],rad:8.7,wheelX:22.8,spokes:5,rim:S,
    hull:[[-49,16.4,15.4],[-45,20.7,16.13],[-37,22.18,17.27],[-30,22.57,18.48],[-23,21.48,18.65],[-12,20.75,18.99],[11,20.55,18.45],[21,22.28,18.9],[31,22.78,19.72],[39,22.35,19.16],[47.5,19.46,18.2],[49,17.94,17.67]],
    deck:(x,y,z)=>{
      const u=abs(x)
      if(u>14.15&&u<15.2)return M+10
      if(u<6.48&&u>1.14)return S+8
      if(between(y,-25.75,-19.12)&&between(u,8.35,12.6))return floor(y)%2?1:4
    },
    stripes:u=>between(u,1.14,6.48),
    side:(x,y,z)=>{
      if(z<4.64)return 6
      if(z<6.95)return S+6
      if(abs(y+7.2)<.52||abs(y-17.34)<.46)return M+1
      if(between(y,10,14.86)&&between(z,14,15.64))return 6
      if(between(y,-19,-10)&&between(z,8.5,14.26)){
        const q=(y+19+z*.4)%3
        return q>2.2?6:q<.78?1:M+4
      }
      if(abs(z-13.46-y*.085)<.6)return M+8
    },
    cab:{shape:[[-12.8,19.36,18.4],[1,19.63,28.91],[5.75,19.85,29.87],[16.5,19.85,29.87],[20.8,20.25,28.6],[37.9,20.57,19.4]],
         floor:18.14,belt:19.2,roof:29.87,front:1,rear:20.8,slope:.362,first:-9,pillar:27,last:26.5}
  }
  shell(car,cfg); cabin(car,cfg); wheels(car,cfg); mirrors(car,-6.36,20.5,S)
  car.pair(13.6,17,18.82,19.75,40,29,(x,y,z)=>{
    const u=abs(x)
    if(z>29.1-(y-17)*.49||u>19.75-(z-19)*.41)return
    return z>28.5-(y-17)*.49?6:M+5
  })
  // Raised cowling.
  car.box(-6.68,-38.6,17.2,6.68,-15.85,21.1,(x,y,z)=>{
    if(z>18.37+(y+38.6)*.116)return
    return abs(x)<1.15?M+6:abs(x)>6.11?M+4:S+8
  })
  bumper(car,true,3.3,9.6,21.3,50.2,(u,z,x)=>{
    if(z<4.2)return 2
    if(z<7.6){
      if(u>11&&u<16.7)return 30
      return (cfg.stripes(u)?S:M)+4
    }
    return z<8.5?5:7
  })
  car.box(-20.5,-49.3,9.6,20.5,-43.1,16.12,(x,y,z)=>{
    const u=abs(x)
    if(u>17.32+(y+49.3)*.64)return
    if(z<10.25||z>15.54||u>16.84)return 6
    if(u<2.14&&abs(z-12.9)<1.3)return S+8
    return floor(u/1.45)%2?1:3
  })
  car.pair(10.7,-49.35,9,20,-43.6,18.12,(x,y,z)=>{
    const d=sqrt(sq(abs(x)-15.24)+sq(z-13.54))
    if(d>4.5)return
    if(y>-48.46)return d<3.4?4:M+6
    if(d>3.8)return 7
    if(d>3.17)return 2
    return z>14.35?42:z>12.45?43:7
  })
  bumper(car,false,3.6,11.06,21.48,50.4,(u,z,x,y)=>{
    if(z<6.6&&u>15.6)return
    if(z<6.35)return 2
    if(z>8.72)return z>10.04?7:5
    return (cfg.stripes(u)?S:M)+5
  })
  car.box(-20.4,45.15,10.62,20.4,49.54,17.96,(x,y,z)=>{
    const u=abs(x)
    if(u>18.82+max(0,48.6-y)*.61)return
    if(u<7.3)return plate(x,z-14.5)??M+3
    if(z>17.4||z<11.4)return M+4
    const t=(u-7.3)%3.85
    if(t<.74)return 1
    if(t<1.17||z<12.08)return 22
    return z>16.32?26:z>14.2?25:24
  })
  exhaust(car,12.6,50.95,5.46,2.1)
}

const models=[hero,scarlet,satsuma,cedar,neon,frost,midnight]
function build(id){
  const car=new Stack()
  models[id](car)
  return car
}
module.exports={build}
