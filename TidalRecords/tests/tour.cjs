// Only input events change the game. The player reads the two on-disk saves to
// choose adjacent paths. Rendering, audio, and the installed WASM stay active.
const fs=require('node:fs'),assert=require('node:assert/strict'),sim=require('./sim.cjs')
const around=(a,b)=>a!==b&&Math.abs(a%6-b%6)<2&&Math.abs(Math.floor(a/6)-Math.floor(b/6))<2
const neighbors=Array.from({length:36},(_,i)=>Array.from({length:36},(_,j)=>j).filter(j=>around(i,j)))
const levelData=[[6],[1,2],[8,6],[7,6],[7,3],[7,8],[5,6],[5,0],[5,7],[9,6],[9,2],[9,5],[4,8],[4,7],[5,6],[8,9],[5,7],[9,6]]
function choose(save,l){
  const base=44+l*84,tile=Array.from(save.subarray(base+8,base+44)),foam=save.subarray(base+44,base+80)
  const wants=type=>levelData[l].includes(type)&&save[base+80+levelData[l].indexOf(type)]>0
  let value=-1,answer=[],budget=0
  function visit(path){
    if(++budget>210)return
    const end=path.at(-1),color=tile[end]
    if(path.length>=3){
      for(const loop of [false,true]){
        if(loop&&!(path.length>=4&&around(end,path[0])))continue
        const hit=new Set(path)
        if(loop)tile.forEach((t,i)=>{if(t===color)hit.add(i)})
        else if(path.length>=6)path.forEach(k=>neighbors[k].forEach(j=>{
          if(tile[j]!==5&&(j%6===k%6||Math.abs(k-j)===1))hit.add(j)
        }))
        let score=hit.size*.8+5*(+wants(8))*(path.length>=5)+55*(+wants(9))*loop
        const bubbles=new Set()
        for(const i of hit){
          if(wants(tile[i]))score+=4
          if(foam[i])bubbles.add(i)
          for(const j of neighbors[i])if(foam[j]&&(j%6===i%6||Math.abs(i-j)===1))bubbles.add(j)
          for(let k=i-6;k>=0;k-=6)if(tile[k]===5)score+=12
        }
        score+=10*bubbles.size
        if(score>value){value=score;answer=loop?[...path,path[0]]:path}
      }
    }
    if(path.length>=8)return
    for(const j of neighbors[end])if(tile[j]===color&&!path.includes(j))visit([...path,j])
  }
  for(let i=0;i<36;i++)if(tile[i]!==5){budget=0;visit([i])}
  assert(answer.length>=3)
  return answer
}
function run(width){
  const a=sim(width),{drag,tick,tap,save,host}=a
  const png=host.screen.toBuffer.bind(host.screen)
  host.screen.toBuffer=()=>null
  const shot=n=>{if(width===460)fs.writeFileSync('docs/'+n+'.png',png('image/png'))}
  tap(91,410)
  const rows=[]
  for(let l=0;l<18;l++){
    const base=44+84*l
    let moves=0
    if([4,8,9,13,16].includes(l))shot('stage'+(l+1))
    while(!save()[12+l]){
      const before=save()
      let path=choose(before,l)
      if(l===0&&moves===0)path=[1,2,3]
      const needLoop=[9,10,11,15,17].includes(l)&&before[base+80+levelData[l].indexOf(9)]>0
      if(needLoop&&path[0]!==path.at(-1))tap(42,433,15)
      else drag(path)
      assert.equal(save().readUInt32LE(base+4),++moves,'level '+(l+1)+' '+path)
      assert(moves<60,'unwinnable level '+l)
    }
    assert.equal(save()[base+80]+save()[base+81],0)
    assert(!host.diagnostics().trap)
    rows.push({level:l+1,moves,stars:save()[12+l]})
    if(l%3===2)shot('island'+(1+(l/3|0)))
    tap(366,419)
  }
  tap(33,32)
  tap(185,401)
  tap(33,35)
  tap(280,410)
  shot('collection')
  tap(385,307);tap(421,422);tap(421,422);shot('lastPage')
  const diag=host.diagnostics(),music=[...new Set(a.audio.filter(m=>m.op==='start').map(m=>m.data.length))]
  assert.equal(music.length,9)
  const report={width,frames:a.frames,actions:a.events.length,music:music.length,fx:a.audio.filter(m=>m.op==='effect').length,peakBytes:diag.guestPeakBytes,rows}
  console.log(JSON.stringify(report))
  fs.writeFileSync('docs/report'+width+'.json',JSON.stringify(report,null,2))
  fs.writeFileSync('build/replay'+width+'.json',JSON.stringify({version:1,frames:a.frames,step_ms:34,seed:12,events:a.events}))
  host.stop()
}
if(require.main===module){run(460);run(480)}
module.exports=choose
