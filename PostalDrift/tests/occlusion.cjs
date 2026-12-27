// Reproduce the eastbound harbour crossing via ordinary Aster inputs.
// Read only the camera coordinates. No injected position or scene state.
'use strict'
const assert = require('node:assert/strict')
const fs = require('node:fs'), path = require('node:path')
const { app, cartridge, sim } = require('./sim.cjs')
const { observe } = require('./observe.cjs')
const out = path.resolve('build/depth-lab/qa')
fs.mkdirSync(out, {recursive:true})
function shot(a, name) { fs.writeFileSync(path.join(out, name + '.png'), a.png()) }
function enter(a, rush=false) {
  a.tap(45,435)
  a.tap(399,336)
  a.tap(rush ? 95 : 359,440)
}
function hold(a, code, n) {
  a.key(code,true)
  a.tick(n)
  a.key(code,false)
  a.tick(5)
}
function crossing(a, roof) {
  hold(a,30,18)
  hold(a,17,roof ? 38 : 78)
  hold(a,32,26)
}
// Supply --before <archived.ast> to capture the same commands on an older
// package. No old package or previous user save is needed for assertions.
const prior = process.argv.indexOf('--before')
if (prior !== -1) {
  const source = sim('package').loadPackage(path.resolve(process.argv[prior+1]))
  for (const [place, roof] of [['tree',false], ['roof',true]]) {
    const a = app({source})
    try {
      enter(a)
      crossing(a,roof)
      shot(a,place+'-before')
    } finally { a.stop() }
  }
}

const results = []
function probe(place, weather=0, panoramic=false) {
  const a=app(), o=observe(a)
  try {
    const roof=place==='roof', rush=place==='collection'
    enter(a,rush)
    const u=rush ? o.rush() : o.town()
    if (rush) a.tick(86)
    for (let j=0;j<weather;j++) a.tap(268,23)
    const clear = Buffer.from(a.raw)
    crossing(a,roof)
    if (panoramic) a.press(19)
    const x=u.x, y=u.y, label=place+['-after','-sunset','-rain','-snow'][weather]+(panoramic?'-wide':'')
    assert.equal(u.angle,16,'eastbound sprite')
    assert(x>95 && x<152 && Math.abs(y-(roof?684:456))<=24, 'vehicle must stay on road')
    assert.equal(!!u.polaroid,panoramic)
    const crossingPixels=Buffer.from(a.raw)
    shot(a,label)
    // Move the camera along the very same row until the car leaves the
    // scenery patch. The screen shift is the rounded world displacement.
    hold(a,32,20)
    const dx=Math.round(u.x)-Math.round(x)
    assert(dx>90 && dx<156)
    assert(Math.abs(u.y-y)<.05,'did not sample same road')
    if(!weather && !panoramic) shot(a,place+'-reference')
    let covered=0, visible=0, particles=0
    for(let sy=217;sy<=243;sy++) for(let sx=211;sx<=269;sx++){
      const offset=2*(sy*480+sx)
      const car=clear.readUInt16LE(offset), scenery=a.raw.readUInt16LE(offset-2*dx)
      if (car===scenery) continue
      const seen=crossingPixels.readUInt16LE(offset)
      if(seen===scenery) covered++
      else if(seen===car) visible++
      else particles++
    }
    assert(covered>(roof ? 150 : 490),label+' foreground did not mask the car: '+covered)
    assert(visible>205,label+' lost the entire car: '+visible)
    assert(particles<=(weather>=2?100:0),label+' unexpected colours: '+particles)
    results.push({label,covered,visible,particles})
  } finally { a.stop() }
}

function pedestrian() {
  const a=app(), state=observe(a)
  try {
    enter(a)
    const u=state.town()
    hold(a,17,22)
    assert.equal(u.angle,0)
    assert.equal(u.y,907,'a nose pointing north needs more curb clearance')
    a.tick(130)
    const clear=Buffer.from(a.raw)
    // The north-facing bonnet overlaps the feet of a walking pedestrian
    // behind it. Visible upper body motion must not draw over the bonnet.
    let passed=false
    for(let t=0;t<210;t++) {
      a.tick()
      let changed=0
      for(let y=193;y<=199;y++)for(let x=235;x<245;x++){
        const p=(480*y+x)*2
        if(clear.readUInt16LE(p)!==a.raw.readUInt16LE(p))changed++
      }
      if(changed<40)continue
      for(let y=201;y<=204;y++){
        const p=2*(480*y+235)
        assert(a.raw.subarray(p,p+20).equals(clear.subarray(p,p+20)),'pedestrian over car')
      }
      shot(a,'nearer-car')
      passed=true;break
    }
    assert(passed,'pedestrian did not cross behind the car')
    // Sample the footprint at its centre and either side of both axles.
    // Include reversals, a dash, diagonal turns, and blocked steering.
    a.key(57,true)
    for(let k=0;k<30;k++){
      const x=[32,0,30,32,30][k%5],y=[17,31,0,17,0,31,17][k%7]
      if(x)a.key(x,true)
      if(y)a.key(y,true)
      for(let i=0;i<21;i++){
        a.tick()
        const yaw=Math.round(u.angle)*Math.PI/32
        const s=Math.sin(yaw),c=Math.cos(yaw)
        for(const m of [-22,0,22])for(const n of [-12,0,12]){
          const px=u.x+s*m+c*n,py=u.y-c*m+s*n
          assert(px>=-53 && py>=-53 && px<=965 && py<=965,'outer boundary')
          assert(Math.abs(px-228*Math.round(px/228))<=40 ||
                 Math.abs(py-228*Math.round(py/228))<=40,'vehicle entered a block')
        }
      }
      if(x)a.key(x,false)
      if(y)a.key(y,false)
    }
    a.key(57,false)
  } finally {a.stop()}
}
function dome() {
  const a=app({storage:cartridge()}),o=observe(a)
  try{
    a.tap(45,435);a.tap(399,336);a.tap(455,137);a.tap(359,440)
    const u=o.town()
    a.press(1);a.tap(210,223)
    for(let i=0;i<5;i++)a.tap(451,143)
    a.tap(335,445)
    hold(a,32,69);hold(a,17,121);hold(a,32,19)
    assert.equal(u.d,5)
    assert(u.obscured,'observatory should obscure the car')
    function marker(){
      let found=0
      for(let y=167;y<192;y++)for(let x=228;x<253;x++)
        if(a.raw.readUInt16LE((y*480+x)*2)===0xfe47)found++
      return found
    }
    shot(a,'observatory')
    assert(marker()>125,'driver direction missing behind a tall building')
    a.press(19)
    assert(marker()<50,'locator should be off in panorama')
    shot(a,'observatory-wide')
    hold(a,32,26)
    assert(!u.obscured,'locator must disappear on exit')
  }finally{a.stop()}
}
for(let weather=0;weather<4;weather++){
  probe('tree',weather)
  probe('roof',weather)
}
probe('tree',0,true)
probe('collection')
pedestrian()
dome()
fs.writeFileSync(path.join(out,'layers.json'),JSON.stringify(results,null,2)+'\n')
console.table(results)
console.log('Passed tree, roof, foreground car, moving pedestrian, weather, panorama, collection, wall and turn checks')
