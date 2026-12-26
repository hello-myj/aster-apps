// SPDX-License-Identifier: GPL-3.0-or-later
// No ROM files are written. Only CRCs, counters and timings leave the guest.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {createHash} = require('node:crypto');
const {crc32} = require('node:zlib');
const sim = path.resolve(process.argv[2], 'src');
const {Host} = require(path.join(sim,'host'));
const {loadPackage} = require(path.join(sim,'package'));
const {operations} = require(path.join(sim,'sdk-compat.json'));
const root = path.resolve(__dirname, '../../build/gba-rom-lab');
const file = path.join(root,'dist/riscv/lab.gba.ast');
const pkg = loadPackage(file);
const bytes = fs.readFileSync(process.argv[3]);
const digest = b => createHash('sha256').update(b).digest('hex');
assert.equal(bytes.length,827676);
assert.equal(digest(bytes),'9522f3e7a89640616c5397cf259785a85839692df9099a6caf73cc8a422a80ec');
assert.equal(pkg.assets.size,0);
assert.deepEqual(WebAssembly.Module.imports(new WebAssembly.Module(pkg.wasm)).map(i=>i.name).sort(),
                 ['aster_gfx_call','aster_storage_call','aster_sys_call']);
const keys = [44,45,14,28,106,105,103,108,17,16];
function held(i) {
  if (i>=120 && i<130) return 8; // Start
  if ((i>=170 && i<180) || (i>=210 && i<220)) return 1; // A
  if (i>=250 && i<540) return 1 | (i>=300 && i<340 ? 16 : 0) | (i%18<7 ? 2 : 0);
  return 0;
}
function run(withInput) {
  let now=0, mask=0, graphicsMs=0;
  const h=new Host(pkg, {deviceProfile:{board:'osptek-p4-st7102'},width:480,height:480,clock:()=>now});
  h.storageFs.writeFileSync(path.join(h.shared,'sd','voxelburg.gba'),bytes);
  const frames=[], imports=h.imports.bind(h);
  h.imports=()=>{
    const calls=imports(), gfx=calls.aster_gfx_call;
    calls.aster_gfx_call=(route,a,b,c,d,e)=>{
      if (route!==operations.aster_surface_flush.route) return gfx(route,a,b,c,d,e);
      const start=performance.now();
      const [,p,x,y,w,height,pitch]=Array.from({length:7},(_,i)=>h.u32(b+4*i));
      assert.deepEqual([x,y,w,height,pitch],[0,0,240,160,240]);
      const sum=crc32(h.bytes(p,76800));
      const rc=gfx(route,a,b,c,d,e);
      assert.equal(rc,0);
      frames.push(sum);
      graphicsMs+=performance.now()-start;
      return rc;
    };
    return calls;
  };
  h.start();
  assert.equal([...h.handles.values()].filter(x=>x.kind==='file').length,0);
  for(let i=0;i<600;i++) {
    now=Math.floor(i*1000/60);
    const next=withInput ? held(i) : 0;
    keys.forEach((code,bit)=>{
      const changed=(mask^next)&(1<<bit);
      if(changed)h.input({type:'key', code, pressed:!!(next&changed)});
    });
    mask=next;
    h.tick();
    assert.equal(h.exitCode,null,'failure at frame '+i);
    assert.equal(frames.length,i+1);
  }
  assert.equal(h.presentCount,600);
  const memory=h.memory.buffer.byteLength;
  assert.equal(memory,pkg.manifest.memory.initial);
  const base=Number(h.instance.exports.__heap_base.value);
  h.stop();
  assert.equal(h.handles.size,0);
  const pools=h.logs.map(x=>x.message);
  console.log(JSON.stringify({withInput, memory, base, pools, totalFrameMs:Math.round(h.metrics.frameTotalMs),
    graphicsAndChecksMs:Math.round(graphicsMs), distinct:new Set(frames).size}));
  return frames;
}
const a=run(true), b=run(true), idle=run(false);
assert.deepEqual(a,b);
const affected=a.filter((v,i)=>v!==idle[i]).length;
const changed=a.slice(1).filter((v,i)=>v!==a[i]).length;
assert.deepEqual(a.slice(0,120),idle.slice(0,120));
assert(changed>30 && affected>30);
const hex=n=>n.toString(16).padStart(8,'0');
function sequence(frames) {
  const data=Buffer.alloc(frames.length*4);
  frames.forEach((n,i)=>data.writeUInt32LE(n,4*i));
  return digest(data);
}
const result={frames:600, replay:true, affected, changed, distinct:new Set(a).size,
  inputSha256:sequence(a), idleSha256:sequence(idle),
  first:hex(a[0]), last:hex(a[599]), idleLast:hex(idle[599]), packageSha256:digest(fs.readFileSync(file))};
console.log(JSON.stringify(result));
fs.writeFileSync(path.join(root,'wasm-results.json'),JSON.stringify({result,input:a,idle}));
