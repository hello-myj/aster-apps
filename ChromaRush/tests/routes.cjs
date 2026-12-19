const assert=require('node:assert/strict')
const {execFileSync}=require('node:child_process')
const fs=require('node:fs'),path=require('node:path')
process.chdir(path.resolve(__dirname,'..'))
const windows=process.platform==='win32'
const clang=windows?'clang.exe':'clang'
const sdk=process.env.ASTER_WASI_SDK
const candidates=[]
if(process.arch==='x64'&&(windows||process.platform==='linux')){
  const host=windows?'windows':'linux'
  candidates.push(path.join('../../aster-sdk/toolchain','wasi-sdk-24.0-x86_64-'+host,'bin',clang))
}
candidates.push(windows?'../../aster-sdk/build/windows-downloads/wasi-sdk-app/bin/clang.exe':'/opt/wasi-sdk/bin/clang')
const cc=sdk?path.join(sdk,'bin',clang):candidates.find(p=>fs.existsSync(p))||clang
fs.mkdirSync('build',{recursive:true})
execFileSync(cc,['--target=wasm32-unknown-unknown','-O3','-mbulk-memory','-ffreestanding','-nostdlib','-Wl,--no-entry','-Wl,--allow-undefined','-Wl,--export-all','-I../../aster-sdk/include','-I../../aster-sdk/lib/aster','src/rules.c','src/city.c','tests/driver.c','-o','build/driver.wasm'])
const driver=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('build/driver.wasm')),{env:{aster_app_exit(){throw Error('unexpected exit')}}}).exports
const out=new Int32Array(driver.memory.buffer,driver.state(),32)
const state=()=>{driver.state();return [...out.slice(0,15)]}
let events=[],frames=0,marks={},record=false,step=68
function tick(n=1){for(let i=0;i<n;i++){driver.update(step);frames++}}
function press(action,x,y){
  driver.input(action,x,y)
  if(record)events.push({frame:frames,type:'touch',action,x,y})
}
function tap(x,y,n=5){press(1,x,y);tick();press(3,x,y);tick(n-1)}
function mark(name){if(record)marks[frames-1]=name}
function play(cap,boost,verbose){
  let count=0
  while(count++<140){
    const [scene,d,room,hp,energy,turn,turns,hurt,phase,won]=state()
    if(phase&&scene===4){tick();continue}
    if(scene===3){mark('scene-'+d+'-'+room);tap(242,267);continue}
    if(scene===10){mark('cards-'+d+'-'+room);tap(242,172+99*driver.favor());continue}
    if(scene===11){mark('result-'+d);return {won,turns,hurt,hp}}
    assert.equal(scene,4)
    if(turn===0)mark('stage-'+d+'-'+room)
    if(energy===8&&boost){tap(413,452);mark('boost-'+d+'-'+room)}
    const n=driver.plan(energy===8&&boost?6:cap)
    assert(n>0)
    const pts=[...out.slice(0,n*2)]
    for(let i=0;i<n;i++){press(i?2:1,pts[2*i],pts[2*i+1]);tick()}
    if(verbose)console.log('area',d+1,room+1,'hp',hp,'energy',energy,'stroke',pts.join(','))
    if(!turn&&room===4)mark('attack-'+d)
    press(3,...pts.slice(-2));tick()
    assert.equal(state()[8],1)
    while(state()[8]&&state()[0]===4)tick()
    tick(6)
  }
  throw Error('stuck '+state())
}
function balance(){
  for(const [cap,boost] of [[2,false],[3,true],[5,true]]){
    for(const hard of [0,1]){
      let records=[]
      for(let d=0;d<6;d++){
        let wins=0,min=100,max=0,moves=0,tries=0
        for(let h=0;h<=Math.min(d,5);h++){
          for(let s=0;s<3;s++){
            driver.testStart(d,h,hard,s*3);tick(6)
            const r=play(cap,boost)
            if(r.won)wins++
            min=Math.min(min,r.hurt);max=Math.max(max,r.hurt)
            moves+=r.turns;tries++
          }
        }
        records.push(wins+'/'+tries+' hp-'+min+'~'+max+' t'+Math.round(moves/tries))
      }
      console.log({cap,boost,hard,records})
    }
  }
}
function tour(hard,verbose){
  driver.init();record=true;frames=0;events=[];marks={}
  tick(6);tap(241,340)
  for(let round=0;round<=hard;round++)for(let d=0;d<6;d++){
    if(d===0&&round){tap(222,234);tick(12);tap(240,330);tap(243,351)}
    tap(45+d*75,354)
    if(round)tap(72,431)
    tap(283,429)
    tap(45+d*75,356)
    tap(247,439)
    assert.equal(state()[1],d)
    const r=play(5,true,verbose)
    console.log('zone',d+1,round,r)
    assert(r.won)
    tap(335,431)
  }
  tap(230,266);tick(14);mark('finale')
  fs.writeFileSync('build/tour.json',JSON.stringify({version:1,seed:17,step_ms:step,frames,events}))
  fs.writeFileSync('build/marks.json',JSON.stringify(marks))
  console.log('frames',frames,'events',events.length)
}
if(process.argv.includes('--balance'))balance()
tour(process.argv.includes('--hard')?1:0,process.argv.includes('--verbose'))
