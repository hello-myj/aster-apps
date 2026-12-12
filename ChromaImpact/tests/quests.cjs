// Interactive solver for the six street diversions. Nothing here is linked
// into the package. Send the returned holds first, then individual key pulses.
const assert=require('node:assert/strict')
const code={left:30,right:32,jump:57,hit:36,leave:37}
const wiring=['121','2112','11221']
const piping=['120010002','210102021','113212121']
const files=[2,0,3]
function moves(area,stage){
  if(area===4)return '>'.repeat(files[stage])+'!'
  return [...(area===1?wiring:piping)[stage]].map(n=>'!'.repeat(+n)).join('>')
}
function solver(){
  let old=-1,previous=-1,next=0,sequence=''
  return function solve(area,q){
    const r={left:false,right:false,jump:false,pulse:[]}
    const [active,t,x,twin,lock,air,ghost,target,wait]=q
    if(!active){old=-1;return r}
    const id=area*3+active
    if(id!==old||t<previous){
      old=id;next=9
      sequence=area===1||area===3||area===4?moves(area,active-1):''
    }
    previous=t
    const steer=diff=>{r.left=diff< -5;r.right=diff>5}
    if(area===0&&!wait){
      steer(target-x);r.jump=true
      if(Math.abs(ghost-target)<14)r.pulse.push(code.hit)
    }
    if(area===2){
      if(twin!==(air===0?0:1))r.pulse.push(code.left)
      if(lock!==(air===2?1:0))r.pulse.push(code.right)
    }
    if(sequence&&t>=next){
      next=t+7
      r.pulse.push(sequence[0]==='!'?code.hit:code.right)
      sequence=sequence.slice(1)
    }
    if(area===5){
      steer((lock?target:480-ghost)-x)
      if(!lock&&Math.abs(twin-ghost)<=12)r.pulse.push(code.hit)
      if(active>1&&!air&&q[10]-x>=16&&q[10]-x<58)r.pulse.push(code.jump)
    }
    return r
  }
}
module.exports={solve:solver(),solver,code}

if(require.main===module){
  const path=require('node:path')
  process.chdir(path.resolve(__dirname,'..'))
  const sdk=process.env.ASTER_WASI_SDK||'../../aster-sdk/build/windows-downloads/wasi-sdk-app'
  const cc=path.join(sdk,'bin',process.platform==='win32'?'clang.exe':'clang')
  const input=`
    #define IMPACT_LOGIC_ONLY
    #include "walk.c"
    Save save;
    View v;
    Fight g;
    int gone;
    // These callbacks are exclusive to combat stops, not the ROAD fixture.
    const char *const city_stops[6][6]={{0}};
    int stash_x(void){__builtin_trap();}
    void stash_get(void){__builtin_trap();}
    void music(int k){(void)k;}
    int theme(void){return 0;}
    void cue(int k,int p){(void)k;(void)p;}
    void step_animation(int x){(void)x;}
    void clear_keys(void){g.press=g.release=g.buttons=0;}
    void depart(void){gone=1;}
    void save_walk(void){
        R.where=P.x;R.hp=P.hp;R.score=g.score;R.meter=g.meter;save.serial++;
    }
    void init(int d){
        gone=0;save=(Save){0};R=(Run){.room=ROAD,.d=d,.mode=STORY,.freewalk=1,.where=70,.hp=60};
        walk_begin();
    }
    void run(int held,int pulse){
        g.press=(held&~g.buttons)|pulse;
        g.release=(g.buttons&~held)|pulse;g.buttons=held;
        if(g.talk&&(pulse&(1<<ATTACK)))walk_action();
        ++g.step;walk_step();
    }
    int values[30];
    int inspect(void){
        for(int i=0;i<14;i++)values[i]=g.questLive[i];
        values[14]=P.x;values[15]=g.local;values[16]=R.notes;values[17]=g.talk;
        values[18]=R.spoken;values[19]=R.favor;values[20]=gone;values[21]=save.album;
        values[22]=P.hp;values[23]=g.score;values[24]=g.meter;values[25]=g.gate;
        return (int)(uintptr_t)values;
    }
  `
  const wasm=require('node:child_process').execFileSync(cc,['--target=wasm32-unknown-unknown','-mbulk-memory',
    '-O2','-ffreestanding','-nostdlib','-Wl,--no-entry','-Wl,--allow-undefined','-Wl,--export-all',
    '-I../../aster-sdk/include','-I../../aster-sdk/lib/aster','-Isrc','-x','c','-','-o','-'],{input})
  const mod=new WebAssembly.Module(wasm)
  const sim=new WebAssembly.Instance(mod,{env:{}}).exports
  const now=()=>new Int32Array(sim.memory.buffer,sim.inspect(),26).slice()
  const bit=k=>1<<({30:0,32:1,36:2,37:3,57:4}[k])
  const talk=()=>sim.run(0,bit(code.hit))
  const idle=n=>{for(let i=0;i<n;i++)sim.run(0,0)}
  const go=x=>{
    for(let j=0;j<400;j++){
      const gap=x-now()[14]
      if(Math.abs(gap)<5){sim.run(0,0);return}
      sim.run(gap>0?2:1,0)
    }
    throw Error('could not walk to '+x)
  }
  const finish=()=>{
    go(1386);assert.equal(now()[15],3);idle(75);assert.equal(now()[20],0)
    talk();idle(20);assert.equal(now()[20],1)
  }
  for(const interval of [16,34,50])for(let area=0;area<6;area++){
    sim.init(area);finish();assert.equal(now()[19],0);assert.equal(now()[21],0)
    sim.init(area);go(208)
    for(let i=0;i<4;i++)talk()
    assert.equal(now()[18],1)
    const solve=solver()
    for(let k=0;k<3;k++){
      go(440+306*k);assert.equal(now()[15],4+k)
      talk();idle(6)
      assert.equal(now()[0],k+1)
      sim.run(0,bit(code.leave));assert.equal(now()[0],0)
      talk()
      let ms=0
      for(let step=0;step<2000&&now()[0];step++){
        const a=solve(area,now())
        const held=+a.left+2*a.right+16*a.jump
        sim.run(held,a.pulse.reduce((v,b)=>v|bit(b),0))
        ms+=interval-16
        while(ms>=16){sim.run(held,0);ms-=16}
      }
      assert.equal(now()[16],(1<<(k+1))-1,'area '+area+', phase '+k+', state '+now())
      assert.equal(now()[17],1)
      talk();talk();assert.equal(now()[17],0)
      sim.walk_begin()
      assert.equal(now()[16],(1<<(k+1))-1)
    }
    go(1225);talk();talk();talk()
    assert.deepEqual([...now().slice(19,25)],[1,0,1<<area,90,1750,66])
    talk();talk();talk()
    assert.deepEqual([...now().slice(19,25)],[1,0,1<<area,90,1750,66])
    finish()
  }
  console.log('Quest checks OK: six districts, 18 stages at 16/34/50 ms, manual gates, skips, exits, resume and one-time rewards.')
}
