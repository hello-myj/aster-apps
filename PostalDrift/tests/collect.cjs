// The route is planned once from the visible minimap, then driven with
// cardinal keyboard input. Check both the one-minute limit and gold times.
const assert=require('node:assert/strict'),fs=require('node:fs')
const {app,cartridge,out}=require('./sim.cjs'),{observe}=require('./observe.cjs')
const a=app({storage:cartridge()}),o=observe(a),v=o.view
let u
const stops=[[23,14,1,10],[20,5,2,14,18],[3,0,21,19,12],[22,8,10,4,16,0],[9,20,23,11,2,4],[24,15,11,2,0,9,18]]
const {tick,tap,press,key,shot}=a
function itinerary(ids,x0,y0){
  let best=Infinity,list
  function visit(x,y,remaining,km,prior){
    if(km>best)return
    if(!remaining.length){
      km+=Math.abs(x0-x)+Math.abs(y0-y)
      if(km<best){best=km;list=prior}
      return
    }
    for(const i of remaining){
      let u=i%5*228,t=Math.floor(i/5)*228
      visit(u,t,remaining.filter(j=>i!==j),km+Math.abs(u-x)+Math.abs(t-y),[...prior,i])
    }
  }
  visit(x0,y0,ids,0,[])
  return list
}
function to(dim,target){
  if(v.scene!==17)return
  const dir=target>u[dim]?1:-1
  const k=dim==='x'?(dir>0?32:30):(dir>0?31:17)
  let time=180
  if(Math.abs(target-u[dim])<13)return
  const brisk=Math.abs(target-u[dim])>174
  if(brisk)key(57,true)
  key(k,true)
  let lead=brisk?(u.d===4?30:19):8
  while((target-u[dim])*dir>lead&&v.scene===17&&time--){
    tick()
    if(u.frame>=371&&u.frame<=372)shot('city'+u.d)
  }
  key(k,false);if(brisk)key(57,false)
  tick(u.d===4?8:5)
  if(time<=0)throw Error('Missed turn '+[u.d,u.x,u.y,u.angle,dim,target])
}
function city(d){
  tap(93,443)
  assert.equal(v.scene,17)
  if(!u)u=o.rush()
  assert(u.rush&&u.d===d)
  const route=itinerary(stops[d],u.gx,u.gy)
  shot('brief'+d)
  tick(54)
  for(const dest of route){
    to('x',dest%5*228)
    to('y',Math.floor(dest/5)*228)
  }
  to('y',u.gy);to('x',u.gx)
  tick(12)
  shot('return'+d)
  console.log(d,route.join(','),u.picked,u.quota,u.time,u.rank,v.scene)
  assert.equal(v.scene,18)
  assert.equal(u.picked,u.quota)
  assert.equal(u.rank,3)
  assert.equal(a.save()[153+d],u.time)
  press(1);assert.equal(v.scene,23)
}
try{
  tap(60,430);tap(411,340);tap(449,143)
  for(let j=0;j<6;j++){
    if(j)tap(449,143)
    city(j)
  }
  if(process.argv.includes('--record'))fs.writeFileSync(out+'/collection.json',JSON.stringify({frames:a.frame,events:a.events}))
}finally{a.stop()}
