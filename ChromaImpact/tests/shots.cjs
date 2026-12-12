// Validate the point where each shot is born, independently of hand effects.
const {d,now}=require('./route.cjs')
const assert=require('node:assert/strict')
const points={4:[[63,91],[15,75]],5:[[62,87],[39,87]],6:[[59,84],[54,58]],
  7:[[49,93],[46,123]],9:[[64,72],[43,64]],13:[[62,45],[38,55]],14:[[30,47],[11,45]]}
const tick=()=>d.update(16)
function hit(n){d.input(n,1);d.input(n,0)}
let count=0
for(const side of [-1,1]){
  for(const dx of [-1,0,1]){
    d.shootTest(side,0)
    if(dx)d.input(dx<0?30:32,1)
    hit(37);tick()
    assert.equal(now()[7],7)
    assert.equal(now()[90],side,'facing changed')
    assert.equal(now()[5],432-14*side,'wrong direction')
    for(let i=1;i<14;i++)tick()
    assert.equal(now()[5],432-148*side)
    assert.equal(now()[6],0)
  }
  const seen=new Set(),moves=new Set()
  for(const pattern of ['combo','charged','step','normal','side','jump','air','ultimate']){
    d.shootTest(side,0)
    for(let t=0;t<160;t++){
      if(t===0){
        if(pattern==='charged')d.input(36,1)
        if(pattern==='step')hit(37)
        if(pattern==='normal')hit(22)
        if(pattern==='side'){d.input(side>0?30:32,1);hit(22)}
        if(pattern==='jump'||pattern==='air')hit(57)
        if(pattern==='ultimate')hit(38)
      }
      if(pattern==='combo'&&t%10===0)hit(36)
      if(pattern==='step'&&t===5)hit(36)
      if(pattern==='charged'&&t===31)d.input(36,0)
      if(pattern==='jump'&&t===8)hit(22)
      if(pattern==='air'&&(t===5||t===17))hit(36)
      tick()
      const [pose,hand,act,ttl,x,z,vx]=Array.from({length:7},(_,i)=>d.emission(i))
      if(ttl!==4||x<0)continue
      const s=now(),[a,b]=points[pose][hand]
      assert.equal(x,s[5]+s[90]*a-(s[90]<0?1:0),'origin X '+pattern)
      assert.equal(z,s[6]+b,'origin height '+pattern)
      assert.equal(Math.sign(vx),s[90],'direction '+pattern)
      seen.add(pose);moves.add(act);count++
    }
  }
  console.log('face',side,[...seen],[...moves])
  assert.equal(seen.size,7)
  for(const act of [1,2,3,4,5,6,8,10,12,15,16,17])assert(moves.has(act),'missing action '+act)
}
console.log('Verified',count,'emission samples and six backsteps')
