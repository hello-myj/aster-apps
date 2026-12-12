// Each pose has a foot anchor. Index offsets are in RGB565 words.
const fs=require('node:fs')
const {PNG}=require('../../../aster-sim/node_modules/pngjs')
process.chdir(require('node:path').resolve(__dirname,'..'))
const cells=[]
// Source-art positions in the same image as the animation, measured at
// the outer yellow pixel of each emitter. Index 0 is the outstretched hand.
const tips={
  4:[[270,395],[150,435]],5:[[606,405],[548,405]],6:[[897,412],[884,478]],
  7:[[1199,390],[1192,314]],9:[[608,738],[559,757]],
  13:[[595,1056],[534,1031]],14:[[848,1122],[800,1127]]
}
const ports=[]
// Some of the new poses extend across the nominal column boundary.
// left, top, right, bottom, grounded pivot in the sheet, output scale.
const blade=[
 [6,0,299,328,132,.400], [331,0,605,326,434,.404],
 [601,0,936,312,790,.410], [931,0,1247,316,1091,.408],
 [0,334,299,640,121,.410], [300,335,660,645,444,.412],
 [645,329,938,644,752,.401], [970,291,1248,640,1087,.405],
 [10,660,304,919,132,.418], [290,657,664,921,435,.426],
 [577,650,942,925,779,.415], [931,630,1254,921,1093,.413],
 [0,923,280,1254,128,.404], [286,927,618,1254,411,.407],
 [621,925,900,1254,737,.402], [896,927,1254,1254,1058,.409]
]
// Shion: extra whole-body wind-up, cut-through and recovery drawings.
// Each row ends with the guard and tip coordinates measured on that cel.
const arcs=[
 [0,45,339,361,194,.411, 115,105,9,186],
 [385,0,685,361,539,.411, 532,91,639,21],
 [697,69,1154,355,848,.414, 1011,203,1143,181],
 [1082,87,1425,355,1214,.419, 1297,285,1407,342],
 [0,473,326,705,209,.413, 132,644,19,670],
 [349,463,721,708,502,.412, 593,655,713,686],
 [729,412,1112,710,883,.414, 1007,507,1090,430],
 [1151,356,1413,709,1266,.414, 1334,445,1306,365],
 [0,758,336,1053,194,.415, 119,854,12,862],
 [354,749,705,1054,509,.414, 604,932,692,985],
 [686,811,1140,1053,827,.414, 1006,933,1126,915],
 [1093,791,1421,1055,1305,.412, 1210,954,1107,1019]
]
const palms=[
 [0,1,359,361,171,.364,83,184],[381,1,700,361,533,.368,452,181],
 [735,1,1074,361,896,.37,950,150],[1094,1,1436,361,1258,.367,1353,143],
 [0,365,350,721,157,.363,290,492],[363,365,716,721,511,.361,676,491],
 [724,365,1081,721,875,.361,1045,479],[1100,365,1440,721,1251,.364,1358,499],
 [0,744,348,1075,147,.385,69,836],[347,744,689,1075,498,.39,420,866],
 [686,744,1093,1075,860,.385,1082,872],[1095,744,1448,1075,1250,.386,1219,932]
]
// Dedicated on-stage ultimates: 148..159 Ryo, 160..175 quartet, 176..178 spectral fist.
const windup=[
 [2,1,354,361,176,.353], [370,1,711,361,539,.357], [711,1,1077,361,893,.357], [1076,1,1447,361,1255,.357],
 [0,396,338,715,164,.370], [342,396,678,715,492,.373], [685,396,1034,699,850,.372], [1032,396,1448,698,1215,.379],
 [0,736,380,1084,161,.38],[350,736,731,1084,513,.38],[707,758,1097,1084,885,.38],[1105,710,1448,1084,1284,.355]
]
const quartet=[
 [2,1,308,312,153,.406],[318,1,620,312,470,.407],[642,1,932,312,784,.418],[943,1,1254,313,1103,.410],
 [0,318,298,624,153,.397],[339,318,610,592,475,.404],[641,318,923,624,782,.410],[942,319,1246,624,1077,.41],
 [3,627,303,937,151,.393],[321,629,603,937,458,.400],[609,629,934,937,801,.419],[955,624,1243,937,1110,.401],
 [8,943,288,1254,156,.404],[331,935,610,1254,466,.380],[625,940,919,1254,782,.393],[941,990,1253,1254,1094,.409]
]
const charge=[]
const bladePins=[
 [182,127,270,8],[454,186,588,235],[727,172,614,186],[1058,176,943,194],
 [139,468,284,406],[531,444,649,418],[791,378,895,470],[1155,431,1158,305],
 [152,843,291,823],[543,758,654,724],[710,790,599,808],[1134,750,1229,677],
 [177,1021,235,935],[471,1052,604,1028],[792,1133,879,1204],[1075,1181,1224,1205]
]
const points=[]
const rgb=(r,g,b)=>((r>>3)<<11)|((g>>2)<<5)|(b>>3)
function cut(file,rows,scale,anchors){
  const img=PNG.sync.read(fs.readFileSync('art/'+file+'.png'))
  const cols=file==='solar-fist'?1:(file==='locals'||file==='shion-still')?3:4
  for(let i=file==='cast'?10:0;i<cols*(rows.length-1);i++){
    const j=Math.floor(i/cols),k=i%cols
    const [dx,sy,ex,ey,pivot,z]=file==='shion-blade'?blade[i]:file==='shion-arc'?arcs[i]:file==='ryo-energy'?palms[i]:
      file==='ryo-break'?windup[i]:file==='quartet'?quartet[i]:[
      Math.round(k*img.width/cols),rows[j],Math.round((k+1)*img.width/cols),rows[j+1],(anchors[i]||156)+Math.round(k*img.width/cols),scale[j]]
    const w=Math.floor((ex-dx)*z),h=Math.floor((ey-sy)*z)
    let pixels=new Uint16Array(w*h)
    for(let y=0;y<h;y++)for(let x=0;x<w;x++){
      let r=0,g=0,b=0,a=0
      for(let v=0;v<4;v++)for(let u=0;u<4;u++){
        const sx=dx+Math.floor((x+(u+.5)/4)/z),py=sy+Math.floor((y+(v+.5)/4)/z)
        const offset=4*(py*img.width+sx),alpha=img.data[offset+3]
        r+=img.data[offset]*alpha;g+=img.data[offset+1]*alpha
        b+=img.data[offset+2]*alpha;a+=alpha
      }
      if(a>16*119)pixels[y*w+x]=rgb(r/a,g/a,b/a)||1
    }
    // Only keep the sprite in this cell (discard isolated fringe pixels).
    let mask=new Uint8Array(w*h),main=[]
    for(let p=0;p<w*h;p++){
      if(mask[p]||!pixels[p])continue
      let island=[p];mask[p]=1
      for(let v=0;v<island.length;v++){
        let q=island[v]
        for(let a of [q-1,q+1,q+w,q-w])if(pixels[a]&&!mask[a]&&Math.abs(q%w-a%w)<2){
          mask[a]=1;island.push(a)
        }
      }
      if(island.length>main.length)main=island
    }
    let body=new Uint16Array(w*h)
    for(let p of main)body[p]=pixels[p]
    let lo=Math.floor(main.reduce((a,b)=>Math.min(a,b))/w)
    let hi=Math.floor(main.reduce((a,b)=>Math.max(a,b))/w)
    let buf=[Math.round((pivot-dx)*z),hi-lo+1]
    if(file==='shion-arc'||file==='shion-blade'){
      const [ax,ay,bx,by]=file==='shion-arc'?arcs[i].slice(6):bladePins[i]
      // Snap measured endpoints to an opaque texel after downsampling.
      function pin(x,y){
        x=Math.floor((x-dx)*z);y=Math.floor((y-sy)*z)
        let best=100,where
        for(let a=x-5;a<=x+5;a++)for(let b=y-5;b<=y+5;b++){
          let r=(a-x)**2+(b-y)**2
          if(a>=0&&a<w&&body[b*w+a]&&r<best){where=[a-buf[0],hi+1-b];best=r}
        }
        if(!where||best>16)throw Error('Missing endpoint '+file+' '+i)
        return where
      }
      points.push('    {'+[cells.length,...pin(ax,ay),...pin(bx,by)].join(',')+'},')
    }
    if(file==='ryo-energy'){
      const [, , , , , ,a,b]=palms[i]
      charge.push('    {'+[cells.length,Math.round((a-dx)*z)-buf[0],hi+1-Math.round((b-sy)*z)].join(',')+'},')
    }
    if(file==='hina'&&tips[i]){
      const p=tips[i].map(([x,y])=>[Math.floor((x-dx)*z)-buf[0],hi+1-Math.floor((y-sy)*z)])
      ports.push('    ['+i+'] = {'+p.map(pair=>'{'+pair.join(',')+'}').join(',')+'},')
    }
    for(let y=lo;y<=hi;y++){
      let x=0
      while(x<w){
        if(!body[y*w+x]){x++;continue}
        let start=x
        while(x<w&&body[y*w+x])x++
        buf.push(start<<8|(x-start))
        for(let a=start;a<x;a++)buf.push(body[y*w+a])
      }
      buf.push(65535)
    }
    if(w>255||hi-lo+1>168)throw Error('pose bounds')
    if(main.length<1300)throw Error('empty sprite')
    cells.push(buf)
  }
}
cut('rei',[0,306,620,917,1254],[.425,.425,.425,.425],
[150,140,151,152,130,132,131,139,145,140,154,184,130,123,142,157])
cut('rivals',[0,311,597,939,1254],[.385,.475,.376,.377],
[152,155,161,133,155,151,169,153,152,141,173,153,148,144,158,148])
cut('cast',[0,314,628,941,1254],[0,0,.485,.485],[])
cut('ryo',[0,310,630,939,1254],[.413,.413,.413,.413],
[148,150,151,156,137,140,115,152,153,134,156,179,146,134,154,165])
cut('saku',[0,310,628,924,1254],[.415,.415,.415,.415],
[149,146,149,151,145,136,124,155,151,141,156,179,139,135,146,157])
cut('gang',[0,311,619,935,1254],[.40,.40,.40,.44],
[157,154,192,148,153,154,157,151,144,137,165,145,146,135,168,154])
cut('locals',[0,509,1024],[.225,.225],Array(6).fill(256))
cut('shion-blade',[0,1,2,3,4],[],[])
cut('hina',[0,309,630,926,1254],[.407,.402,.415,.396],
[154,135,146,146,112,137,121,135,139,140,155,158,122,123,145,154])
cut('shion-arc',[0,1,2,3],[],[])
fs.writeFileSync('src/shion_points.h',[
  '// Generated by tools/fights.cjs. Coordinates are relative to the stance pivot.',
  '#pragma once','static const SwordCel swords[]={',...points,'};',''].join('\n'))
cut('ryo-energy',[0,1,2,3],[],[])
fs.writeFileSync('src/palms.h',['// Generated by tools/fights.cjs. Hand centers in sprite space.',
  '#pragma once','static const struct {int cell,x,z;} palms[]={',...charge,'};',''].join('\n'))
if(cells.length!==148)throw Error('Check ultimate atlas base')
cut('ryo-break',[0,1,2,3],[],[])
cut('quartet',[0,1,2,3,4],[],[])
for(const scale of [.063,.103,.161])cut('solar-fist',[0,1024],[scale],[768])
if(cells.length!==179)throw Error('Check scabbard atlas base')
cut('shion-still',[0,509,1024],[.254,.254],[326,235,217,289,257,236])
let words=Array(cells.length).fill(0)
for(let i=0;i<cells.length;i++){words[i]=words.length;words.push(...cells[i])}
const hdr=Buffer.alloc(4*cells.length),buf=Buffer.from(new Uint16Array(words.slice(cells.length)).buffer)
for(let i=0;i<cells.length;i++)hdr.writeUInt32LE(words[i]+cells.length,i*4)
const out=Buffer.concat([hdr,buf])
fs.writeFileSync('res/fight.bin',out)
fs.writeFileSync('src/atlas.h','#define ATLAS_BYTES '+out.length+'u\n#define ATLAS_COUNT '+cells.length+'\n')
fs.writeFileSync('src/ports.h',['// Generated by tools/fights.cjs from the shooting poses and foot pivots.',
  '#pragma once','#include "app.h"','typedef struct {int8_t x,z;} Port;',
  'static const Port hina_ports[16][2]={',...ports,'};',''].join('\n'))
console.log('Packed:',out.length)
