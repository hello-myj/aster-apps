// Read-only telemetry for input tests. Obtain field offsets from the SDK's
// compiler, locate game objects by on-screen state, and drive only host.input.
'use strict'
const {execFileSync}=require('node:child_process')
const assert=require('node:assert/strict'),path=require('node:path')
const root=path.resolve(__dirname,'..')
const sdk=process.env.ASTER_SDK||path.resolve(root,'../../aster-sdk')
const wasi=process.env.ASTER_WASI_SDK||path.join(sdk,'build/windows-downloads/wasi-sdk-app')
const cc=process.env.CLANG||path.join(wasi,'bin',process.platform==='win32'?'clang.exe':'clang')
const dump=execFileSync(cc,['--target=wasm32-unknown-unknown','-fsyntax-only','-ffreestanding',
  '-isystem',path.join(sdk,'include'),'-I',path.join(sdk,'lib/aster'),'-Xclang','-fdump-record-layouts',
  'src/race.c','src/town.c','src/porch.c'],{cwd:root,encoding:'utf8',windowsHide:true})
const layouts={}
for(const z of dump.split('*** Dumping AST Record Layout')){
  const m=z.match(/^\s+0 \| (\w+)\s*$/m)
  if(!m)continue
  let size=+(z.match(/\[sizeof=(\d+)/)||[])[1]
  const fields={}
  for(const a of z.matchAll(/^\s+(\d+) \|   ([\w]+)(?:\[(\d+)\])?(?:\[\d+\])? (\w+)$/gm))
    fields[a[4]]={at:+a[1],type:a[2],length:+a[3]||0}
  layouts[m[1]]={size,fields}
}
for(const key of ['View','Town','Prop','Section','Race','Save','Button','Visit'])assert(layouts[key],key)
function read(mem,type,at){
  const fields=layouts[type].fields,obj={}
  for(const [key,q] of Object.entries(fields)){
    const p=at+q.at
    if(q.length&&layouts[q.type]){
      obj[key]=Array.from({length:q.length},(_,i)=>read(mem,q.type,p+i*layouts[q.type].size))
    }else if(q.length&&q.type==='int'){
      const values=[]
      for(let i=0;i<q.length;i++)Object.defineProperty(values,i,{get:()=>mem.readInt32LE(p+i*4),enumerable:true})
      obj[key]=values
    }else {
      const getter=q.type==='float'?'readFloatLE':q.type==='uint32_t'?'readUInt32LE':
        q.type==='_Bool'?'readUInt8':'readInt32LE'
      Object.defineProperty(obj,key,{get:()=>mem[getter](p),enumerable:true})
    }
  }
  return obj
}
function locate(mem,base,type,field,pattern){
  const needle=Buffer.from(Int32Array.from(pattern).buffer)
  for(let i=0;i<base;){
    const at=mem.indexOf(needle,i)
    if(at<0||at>=base)break
    if(!(at%4))return read(mem,type,at-layouts[type].fields[field].at)
    i=at+1
  }
  throw Error('Cannot locate '+type+'.'+field)
}
function observe(a){
  const host=a.host,mem=Buffer.from(host.memory.buffer)
  const base=host.instance.exports.__heap_base.value
  const view=locate(mem,base,'View','focus',[-1,1,4,8,419,104,53])
  assert.equal(view.scene,0)
  return {view,
    first(){return locate(mem,base,'Race','arc',[0,144,0,3,144,264])},
    town(){return locate(mem,base,'Town','job',[0,14,570,899])},
    rush(){return locate(mem,base,'Town','rush',[1,0,4,0,0,23,14,1,10])},
    visit(){return locate(mem,base,'Visit','d',[0,0,0,-1,-1000])},
    race(n){
      // Full routes contain up to four sectors. Garage and relay use the first sector.
      for(let i=0;i<base-layouts.Race.size;i+=4){
        if(mem.readInt32LE(i)!==n)continue
        let c=mem.readInt32LE(i+layouts.Race.fields.count.at)
        if(c<7||c>96)continue
        if(mem.readInt32LE(i+layouts.Race.fields.arc.at)!==0)continue
        if(mem.readInt32LE(i+layouts.Race.fields.arc.at+4)<96)continue
        let end=mem.readInt32LE(i+layouts.Race.fields.end.at)
        if(end<800||end>11000||end%24)continue
        if(mem.readInt32LE(i+layouts.Race.fields.arc.at+(c-1)*16+4)===end)return read(mem,'Race',i)
      }
      throw Error('No active course '+n)
    }}
}
module.exports={observe,layouts}
