// Independent lossless graphics pages. The output is a little-endian P4Z1
// directory followed by LZ commands; offsets refer only to the current page.
'use strict'
const fs = require('node:fs')
const path = require('node:path')
const assert = require('node:assert/strict')
const root = path.resolve(__dirname,'..')
const load = name => fs.readFileSync(path.join(root,'res',name+'.bin'))

function split(bytes, sizes) {
  let offset = 0
  const parts = sizes.map(n => bytes.subarray(offset,(offset+=n)))
  assert.equal(offset,bytes.length)
  return parts
}
function banks() {
  const step = load('stride')
  const offsets = Array.from({length:6},(_,i)=>step.readUInt32LE(i*4))
  assert.equal(offsets[0],24)
  assert.equal(offsets.at(-1),step.length)
  for(let i=1;i<=5;i++) {
    const n = offsets[i]-offsets[i-1]
    assert(n>=128 && n<=480*480*2 && !(n&1))
  }
  const boss=load('boss')
  const bosses=Array.from({length:6},(_,i)=>boss.subarray(boss.readUInt32LE(4+i*4),boss.readUInt32LE(8+i*4)))
  // The 300 finisher uses only the eye and gauntlet inserts, not the old full-screen panels.
  const inserts=load('daybreak').subarray(0,2*(512+480*120))
  return {
    encore:[...bosses,...split(load('paths'),Array(6).fill(480*320+512)),inserts],
    book: split(load('city'),Array.from({length:27},(_,i)=>384+(i<9?172800:i<21?115200:57600))),
    actors:[load('fight'),...offsets.slice(1).map((end,i)=>step.subarray(offsets[i],end))],
    prints:[...split(load('roads'),Array(6).fill(480*480+512)),
            ...split(load('memories'),Array(6).fill(480*320+512))]
  }
}

// A literal uses 1+n bytes, a local back-reference uses 2 bytes and a distant
// one uses 3. Choose the cheapest parse, not necessarily the longest match.
function encode(b) {
  const n=b.length
  const head=new Int32Array(1<<18).fill(-1), prev=new Int32Array(n)
  for(let i=0;i<n-2;i++) {
    const key=b[i]|b[i+1]<<8|b[i+2]<<16
    const h=Math.imul(key,0x9e3779b1)>>>14
    prev[i]=head[h];head[h]=i
  }
  const cost=new Uint32Array(n+1), size=new Uint8Array(n), dist=new Uint16Array(n)
  for(let i=n-1;i>=0;i--) {
    let best=2+cost[i+1], len=1, off=0
    const literals=Math.min(64,n-i)
    for(let j=2;j<=literals;j++) {
      const c=1+j+cost[i+j]
      if(c<=best){best=c;len=j}
    }
    const limit=Math.min(67,n-i)
    if(limit>=3) {
      let found=2, remaining=88
      for(let q=prev[i];q>=0 && i-q<=65535 && remaining--;q=prev[q]) {
        if(b[q+found]!==b[i+found] || b[q]!==b[i] || b[q+1]!==b[i+1] || b[q+2]!==b[i+2])continue
        let k=3
        while(k<limit && b[q+k]===b[i+k])k++
        for(let j=found+1;j<=k;j++) {
          const fee=(i-q<=4096 && j<=10)?2:3
          if(j<=fee)continue
          const c=fee+cost[i+j]
          if(c<=best){best=c;len=j;off=i-q}
        }
        found=Math.max(found,k)
        if(found===limit)break
      }
    }
    cost[i]=best;size[i]=len;dist[i]=off
  }
  const packed=Buffer.alloc(cost[0])
  let w=0
  for(let i=0;i<n;i+=size[i]) {
    const len=size[i],d=dist[i]
    if(!d) {
      packed[w++]=len-1
      b.copy(packed,w,i,i+len);w+=len
    } else if(d<=4096 && len<=10) {
      packed[w++]=64+((len-3)<<4)+((d-1)>>8)
      packed[w++]=d-1
    } else {
      packed[w++]=192+len-4
      packed.writeUInt16LE(d,w);w+=2
    }
  }
  assert.equal(w,packed.length)
  return packed.length<n?packed:b
}

module.exports={banks,encode}

function checksum(b) {
  let h=2166136261, p=0
  for(;p+4<=b.length;p+=4)h=Math.imul(h^b.readUInt32LE(p),16777619)
  for(;p<b.length;p++)h=Math.imul(h^b[p],16777619)
  return h>>>0
}

function pack(pages) {
  const dir=Buffer.alloc(8+32*16)
  dir.write('P4Z1')
  dir.writeUInt32LE(pages.length,4)
  const chunks=[dir]
  let offset=dir.length
  assert(pages.length>0 && pages.length<=32)
  for(const [i,page] of pages.entries()) {
    assert(page.length>0)
    const block=encode(page)
    const fields=[offset,block.length,page.length,checksum(page)]
    fields.forEach((v,j)=>dir.writeUInt32LE(v,8+16*i+4*j))
    chunks.push(block)
    offset+=block.length
  }
  assert(offset<=16*1024*1024)
  return Buffer.concat(chunks)
}

// --check compiles just the actual freestanding decoder into memory. Its only
// import is the same read_file contract used by device.c. No app build needed.
function verifier() {
  const sdk=process.env.ASTER_WASI_SDK || path.resolve(root,'../../aster-sdk/build/windows-downloads/wasi-sdk-app')
  const cc=process.env.CLANG || path.join(sdk,'bin',process.platform==='win32'?'clang.exe':'clang')
  const wasm=require('node:child_process').execFileSync(cc,[
    '--target=wasm32-unknown-unknown','-O3','-mbulk-memory','-Wall','-Wextra','-Werror',
    '-ffreestanding','-nostdlib','-Wl,--no-entry','-Wl,--allow-undefined',
    '-Wl,--export=unpack_asset','-Wl,--export=unpack_length','-Wl,--export=__heap_base',
    'src/unpack.c','-o','-'
  ],{cwd:root,windowsHide:true})
  let source,mem
  const api=new WebAssembly.Instance(new WebAssembly.Module(wasm),{env:{
    read_file(file,offset,p,n) {
      assert(file!==0 && offset>=0 && n>=0 && p>=0 && p+n<=mem.length)
      if(offset+n>source.length)return 0
      source.copy(mem,p,offset,offset+n)
      return 1
    }
  }}).exports
  const base=api.__heap_base.value, dst=base+32
  function run(pages,data) {
    source=data
    const need=dst+Math.max(...pages.map(p=>p.length))+32
    const grow=Math.ceil((need-api.memory.buffer.byteLength)/65536)
    if(grow>0)api.memory.grow(grow)
    mem=Buffer.from(api.memory.buffer)
    mem.write('graphics.bin\0',base)
    assert.equal(api.unpack_length(base,-1),0)
    assert.equal(api.unpack_length(base,pages.length),0)
    for(const [i,page] of pages.entries()){
      const n=page.length
      assert.equal(api.unpack_length(base,i),n)
      mem.fill(0xa5,dst-16,dst+n+16)
      assert.equal(api.unpack_asset(base,i,dst,n-1),0)
      assert.equal(api.unpack_asset(base,i,dst,n+1),0)
      assert.equal(api.unpack_asset(base,i,dst,n),1,'Decode failed, page '+i)
      assert(mem.subarray(dst,dst+n).equals(page),'Mismatch, page '+i)
      assert(mem.subarray(dst-16,dst).every(b=>b===0xa5))
      assert(mem.subarray(dst+n,dst+n+16).every(b=>b===0xa5))
    }
    // Missing bytes and a corrupted page must both be rejected.
    source=data.subarray(0,-1)
    assert.equal(api.unpack_asset(base,pages.length-1,dst,pages.at(-1).length),0)
    source=Buffer.from(data)
    source[source.readUInt32LE(8)]^=128
    assert.equal(api.unpack_asset(base,0,dst,pages[0].length),0)
  }
  const test=[Buffer.from([42]),Buffer.alloc(130000,0x59),
              Buffer.from('abcdefg'.repeat(15000)),Buffer.from('abcababcab'.repeat(19000))]
  run(test,pack(test))
  return run
}

function main() {
  const check=process.argv.includes('--check')
  const verify=check?verifier():null
  let total=0, count=0
  for(const [file,pages] of Object.entries(banks())) {
    const output=pack(pages)
    const raw=pages.reduce((sum,p)=>sum+p.length,0)+(file==='actors'?24:0)
    if(check) {
      const stored=load(file)
      assert(stored.equals(output),'Stale asset: '+file+'.bin')
      verify(pages,stored)
    } else {
      fs.writeFileSync(path.join(root,'res',file+'.bin'),output)
    }
    console.log(file+'.bin',pages.length,'pages',raw,'->',output.length,'saved',raw-output.length)
    total+=raw-output.length;count+=pages.length
  }
  console.log(check?'Verified in WASM':'Packed',count,'pages. Saved',total,'bytes.')
}
if(require.main===module)main()
