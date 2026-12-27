'use strict'
const fs=require('node:fs'),path=require('node:path')
const {render,W,H}=require('./voxel.cjs')
const {palette}=require('./paint.cjs')
const {build}=require('./models.cjs')
const {roadStack,anchor,header}=require('./chase.cjs')
const assert=require('node:assert/strict')
const {createHash}=require('node:crypto')

const root=path.resolve(__dirname,'../..')
const output=path.join(root,'build/motors')
const file=path.join(root,'res/motors.bin')
const anchors=path.join(__dirname,'anchors.h')
const stride=4*512+64*W*H
function pnglib(){
  for(const dir of [process.env.ASTER_SIM_ROOT,'../../aster-sim'].filter(Boolean)){
    const lib=path.resolve(root,dir,'node_modules/pngjs')
    if(fs.existsSync(lib))return require(lib).PNG
  }
  return require('pngjs').PNG
}
function sheet(name,cells,nx,zoom=2,cellH=H) {
  const PNG=pnglib()
  const png=new PNG({width:W*nx*zoom,height:cellH*Math.ceil(cells.length/nx)*zoom})
  const buf=png.data
  cells.forEach(({frame,pal},idx)=>{
    const clip=(H-cellH)/2
    const sx=idx%nx*W,sy=Math.floor(idx/nx)*cellH-clip
    for(let i=clip*W;i<frame.length-clip*W;i++){
      const x=sx+i%W,y=sy+Math.floor(i/W),c=pal[frame[i]]
      const r=c?Math.round((c>>11)*255/31):99
      const g=c?Math.round(((c>>5)&63)*255/63):126
      const b=c?Math.round((c&31)*255/31):154
      for(let j=0;j<zoom;j++)for(let k=0;k<zoom;k++){
        const at=((y*zoom+j)*png.width+x*zoom+k)*4
        buf[at]=r;buf[at+1]=g;buf[at+2]=b;buf[at+3]=255
      }
    }
  })
  fs.mkdirSync(output,{recursive:true})
  fs.writeFileSync(path.join(output,name+'.png'),PNG.sync.write(png))
}
function geometry(id){
  const car=build(id)
  const town=car.shell()
  return [roadStack(car,id),town]
}
function preview(id){
  const pts=geometry(id),pal=palette(id,0),views=[]
  for(let bank=0;bank<2;bank++)for(let a=0;a<64;a+=8){
    views.push({pal,frame:render(pts[bank],bank,a)})
  }
  sheet('car'+id,views,4,2)
}

function bake(){
  const raw=Buffer.alloc(14*stride)
  for(let id=0;id<7;id++){
    const pts=geometry(id)
    for(let bank=0;bank<2;bank++){
      const base=(bank*7+id)*stride
      for(let look=0;look<4;look++){
        const pal=palette(id,look)
        pal.forEach((color,i)=>raw.writeUInt16LE(color,base+look*512+i*2))
      }
      for(let a=0;a<64;a++){
        raw.set(render(pts[bank],bank,a),base+2048+a*W*H)
      }
    }
  }
  return raw
}
function extract(raw,bank,id,a,look=0){
  const base=(bank*7+id)*stride
  const i=base+2048+a*W*H
  const frame=raw.subarray(i,i+W*H)
  const pal=Uint16Array.from({length:256},(_,j)=>raw.readUInt16LE(base+look*512+j*2))
  return {frame,pal}
}
function contact(raw){
  const views=[],paints=[],poses=[],pins=[]
  for(let id=0;id<7;id++){
    for(const [b,a] of [[0,0],[0,5],[0,16],[0,40],[1,55],[1,25]])views.push(extract(raw,b,id,a))
    for(let look=0;look<4;look++)paints.push(extract(raw,0,id,40,look))
    for(const yaw of [-7,-4,0,4,7]){
      const clean=extract(raw,0,id,yaw&63)
      poses.push(clean)
      const frame=Uint8Array.from(clean.frame),pal=clean.pal.slice()
      const points=anchor(id,yaw)
      pal.set([0xffa0,0x07ff,0xf814],240)
      for(let i=0;i<12;i+=2){
        const q=(H/2+points[i+1])*W+W/2+points[i]
        for(const d of [-W,0,W])frame.fill(1,q+d-1,q+d+2)
        frame[q]=240+(i>>2)
      }
      pins.push({frame,pal})
    }
  }
  sheet('fleet',views,6)
  sheet('paints',paints,4)
  sheet('rear',poses,5,2,64)
  sheet('anchors',pins,5,2,64)
}
// Every solid pixel, including the mirrors and wing, belongs to one
// component. Negative space between the wing and trunk is intentional.
function connected(frame) {
  const visited = new Uint8Array(frame.length)
  const queue = new Uint16Array(frame.length)
  let at=0, n=0
  function visit(i) {
    if(frame[i]&&!visited[i]){
      visited[i]=1
      queue[n++]=i
    }
  }
  visit(frame.findIndex(x=>x!==0))
  while(at<n){
    const i=queue[at++]
    visit(i+1);visit(i-1);visit(i+W);visit(i-W)
  }
  return n
}
function checkAnchors(frame,id,yaw){
  const points=anchor(id,yaw)
  for(let n=0;n<points.length;n+=2){
    const x=points[n]+W/2,y=points[n+1]+H/2
    // Contact rubber/outline, red lens or amber reflector, exhaust metal.
    // Test against the pixel centers, including where a drift hides a tire.
    let hit=false
    for(let py=y-3;py<=y+2;py++)for(let px=x-3;px<=x+2;px++){
      if((py+.5-y)**2+(px+.5-x)**2>9)continue
      const c=frame[py*W+px]
      if(n<4?(c===1||c>=10&&c<=13):n<8?(c>=22&&c<=30):(c>=1&&c<=6))hit=true
    }
    assert(hit,`Detached anchor ${n/2} for car ${id} at ${yaw}`)
  }
}
function verify(raw){
  assert.equal(raw.length,stride*14)
  const townHash=createHash('sha256').update(raw.subarray(stride*7)).digest('hex')
  assert.equal(townHash,'29b4e45573d17b25ec38e08108be0c56db97ded93e4c7558445dd05e7db4fe45',
    'Town sprites changed from original release')
  const stats=[]
  for(let id=0;id<7;id++){
    for(let bank=0;bank<2;bank++){
      const statsRow={id,bank,xMargin:W,yMargin:H,minArea:W*H,maxArea:0,maxDelta:0}
      let last=extract(raw,bank,id,63).frame
      const colors=[]
      for(let n=0;n<4;n++){
        const row=extract(raw,bank,id,0,n).pal
        assert.equal(row[0],0)
        assert.deepEqual(row,palette(id,n))
        colors.push(row)
      }
      assert.equal(new Set(colors.map(x=>x.join(','))).size,4)
      for(let a=0;a<64;a++){
        const {frame}=extract(raw,bank,id,a)
        const msg='Car '+id+' bank '+bank+' yaw '+a
        let left=W,right=-1,top=H,bottom=-1,area=0,delta=0
        for(let i=0;i<frame.length;i++){
          if(!!frame[i]!==!!last[i])delta++
          if(!frame[i]) continue
          const x=i%W,y=Math.floor(i/W)
          for(const c of colors)assert(c[frame[i]]!==0,msg)
          left=Math.min(x,left);right=Math.max(x,right)
          top=Math.min(y,top);bottom=Math.max(y,bottom)
          area++
        }
        assert(area>(bank?1800:1250),msg+' blank or incomplete frame')
        assert.equal(connected(frame),area,msg+' disconnected pixels')
        if(!bank&&(a<=8||a>=56))checkAnchors(frame,id,a>8?a-64:a)
        if(!bank&&a===0){
          const w=right-left+1,h=bottom-top+1
          assert(w>=50&&w<=56&&h>=34&&h<=41,msg+' rear dimensions')
          statsRow.rear=w+'x'+h
        }
        if(a===0||a===32)assert(right-left<60&&(!bank||bottom-top>right-left),msg+' expected longitudinal view')
        if(a===16||a===48)assert(right-left>80&&bottom-top<right-left,msg+' expected side view')
        statsRow.xMargin=Math.min(statsRow.xMargin,left,W-right-1)
        statsRow.yMargin=Math.min(statsRow.yMargin,top,H-bottom-1)
        assert(statsRow.xMargin>0&&statsRow.yMargin>0,msg+' touching frame border')
        statsRow.minArea=Math.min(statsRow.minArea,area)
        statsRow.maxArea=Math.max(statsRow.maxArea,area)
        statsRow.maxDelta=Math.max(statsRow.maxDelta,Number((delta/area).toFixed(3)))
        assert(delta>0&&delta/area<.4,msg+' invalid rotation')
        last=frame
      }
      stats.push(statsRow)
    }
  }
  console.table(stats)
  console.log(raw.length,'bytes verified')
}
module.exports={file,output,extract}
if(require.main===module){
  const mode=process.argv[2]
  if(mode&&/^[0-6]$/.test(mode))preview(Number(mode))
  else if(mode==='--sheet')contact(fs.readFileSync(file))
  else if(mode==='--check'){
    const saved=fs.readFileSync(file)
    verify(saved)
    assert.equal(fs.readFileSync(anchors,'utf8').replaceAll('\r\n','\n'),header(),'Stale anchors.h')
    if(!saved.equals(bake()))throw Error('Stale res/motors.bin, rebuild with node tools/motors/bake.cjs')
    console.log('Rebuilt all 896 frames, binary matches.')
  }
  else {
    if(mode)throw Error('Usage: node tools/motors/bake.cjs [0..6|--sheet|--check]')
    const raw=bake()
    verify(raw)
    fs.writeFileSync(file,raw)
    fs.writeFileSync(anchors,header())
  }
}
