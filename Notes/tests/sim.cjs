// SPDX-License-Identifier: GPL-3.0-or-later
// Run the packaged notes guest in the ABI 5 simulator. A catalog entry
// stands in for the IME so the client can also be tested in isolation.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const sim = path.resolve(process.argv[2], 'src');
const {Host} = require(path.join(sim, 'host'));
const {MemoryFS} = require(path.join(sim, 'memory-fs'));
const {loadPackage} = require(path.join(sim, 'package'));
const {takeLaunch} = require(path.join(sim, 'launch'));
const {operations} = require(path.join(sim, 'sdk-compat.json'));
const out = path.resolve(__dirname, '../../build/notes');
const file = path.join(out, 'dist/riscv/aster.notes.ast');
const pkg = loadPackage(file);
assert.equal(pkg.manifest.id, 'aster.notes');
assert.deepEqual([...pkg.manifest.permissions].sort(), ['ime','ipc','kv']);
assert(pkg.hasAot);
assert.deepEqual(WebAssembly.Module.imports(new WebAssembly.Module(pkg.wasm)).map(i => i.name).sort(),
  ['aster_gfx_call','aster_storage_call','aster_sys_call']);
const binary = fs.readFileSync(file);
const icon = binary.readUInt32LE(40);
assert.equal(binary.toString('ascii', icon, icon + 4), 'ASTI');
assert.equal(binary.readUInt32LE(44), 16 + 96 * 96 * 3);
const keyboard = {manifest:{id:'aster.keyboard', name:'简体输入', input_method:true, permissions:['ime']}};
const other = {manifest:{...keyboard.manifest, id:'test.ime', name:'测试输入法'}};
const memory = new MemoryFS();
const defaults = {width:480, height:480, memoryStorage:memory,
  deviceProfile:{board:'osptek-p4-st7102'}, clock:()=>0};
const envelope = (kind, sender, data, props = {}) => ({
  kind, sender, target:pkg.manifest.id, data: Buffer.from(data), ...props
});
const message = text => envelope(2, 'test.sender', text);
const reply = (r, data, attrs = {}) =>
  envelope(4, r.target, data, {token:r.token, limit:r.limit, ...attrs});
let kv;
function start(launch, catalog = [keyboard, other], failKey) {
  const h = new Host(pkg, {...defaults, catalog, launch});
  kv = key => path.join(h.root, 'kv', Buffer.from(key).toString('hex'));
  if (failKey) {
    const imports = h.imports.bind(h);
    h.imports = () => {
      const fns = imports(), storage = fns.aster_storage_call;
      fns.aster_storage_call = (route, a, b, ...rest) =>
        route === operations.aster_kv_set.route && h.string(a, b) === failKey
          ? -11 : storage(route, a, b, ...rest);
      return fns;
    };
  }
  h.start();
  assert(h.presentCount >= 1);
  return h;
}
function tap(h, x = 350, y = 435) {
  for (const action of [1, 3]) h.input({type:'touch', x, y, action});
}
function shot(h, name) {
  fs.writeFileSync(path.join(out,name+'.png'), h.screen.toBuffer('image/png'));
}
function read() {
  return memory.existsSync(kv('text')) ? memory.readFileSync(kv('text')).toString() : null;
}
function marker() { return memory.readFileSync(kv('request.v1')); }
function request(index = 0) {
  const h = start();
  tap(h);
  tap(h, 220, 145 + index * 84);
  const provider = [keyboard,other][index];
  assert.equal(h.switchTo, provider.manifest.id);
  assert.equal(h.exitCode, 0);
  const bytes = marker();
  assert.equal(bytes.length, 68);
  assert.equal(bytes.toString('utf8',4,bytes.indexOf(0,4)), provider.manifest.id);
  h.stop();
  const req = takeLaunch(h,provider);
  assert.equal(req.kind, 3);
  assert.equal(req.limit, 255);
  assert.equal(req.data.length, 0);
  assert.equal(req.token, bytes.readUInt32LE(0));
  assert(req.token > 0);
  return req;
}

// Installation is opt-in and selection is explicit even for one provider.
{
  const h = start(null, []);
  assert.equal(read(), null);
  shot(h, 'empty');
  tap(h); tap(h, 220, 145);
  assert(!h.outgoing && !memory.existsSync(kv('request.v1')));
  h.stop();
}
{
  const h = start(null, [keyboard]);
  tap(h);
  assert(!h.outgoing);
  shot(h, 'picker');
  h.options.catalog.length = 0;
  tap(h, 220, 145);
  assert(!h.outgoing);
  assert.equal(marker()[4], 0);
  h.stop();
}
const first = request();
const initial = '周六去图书馆，带上借书卡。';
{
  const h = start(reply(first,initial));
  assert(h.launchConsumed);
  assert.equal(marker()[4], 0);
  assert.equal(read(), initial);
  shot(h, 'saved');
  h.stop();
}
start(reply(first, 'replayed')).stop();
assert.equal(read(),initial);
{
  const extra = [1,2,3].map(i => ({manifest:{...keyboard.manifest, id:'demo.' + i}}));
  const h = start(null, [...extra,other]);
  tap(h); tap(h); tap(h,220,145);
  assert.equal(h.switchTo, other.manifest.id);
  h.stop();
  const req = takeLaunch(h,other);
  start(reply(req,'')).stop();
  assert.equal(read(),initial);
}
const cancel = request(1);
assert(cancel.token > first.token);
start(reply(cancel, '')).stop();
assert.equal(read(),initial);
for (const bad of [
  r => reply(r,'wrong sender',{sender:'test.ime'}),
  r => reply(r,'stale token',{token:r.token-1}),
  r => reply(r,'wrong limit',{limit:2}),
  r => reply(r,'a'.repeat(256)),
  r => reply(r,Buffer.from([0xe0,0x80,0xaf])),
  r => reply(r,'contains\nnewline'),
  () => undefined
]) {
  const r = request();
  start(bad(r)).stop();
  start(reply(r, 'late result')).stop();
  assert.equal(read(), initial);
}
{
  const r = request(1);
  const max = '文'.repeat(85);
  start(reply(r,max)).stop();
  assert.equal(read(), max);
  start().stop();
  assert.equal(read(), max);
}

const before = read();
const incoming = message('下班后取包裹，记得带伞。');
{
  const h = start(incoming);
  assert.equal(read(), before);
  const slide = (x, action) => h.input({type: 'touch', x, y: 435, action});
  slide(187, 1); slide(202, 3);
  slide(210, 1); slide(187, 2); slide(210, 3);
  assert.equal(read(), before, 'crossing from cancel to replace cannot approve the preview');
  shot(h, 'incoming');
  const alternate = start({...incoming, sender:'another.sender'});
  assert(!h.screen.toBuffer('image/png').equals(alternate.screen.toBuffer('image/png')));
  alternate.stop();
  tap(h,90,435);
  assert.equal(read(), before);
  tap(h,90,435);
  slide(187, 1); slide(202, 3);
  assert.equal(read(), before, 'crossing buttons cannot confirm erase');
  h.stop();
}
for (const bad of [
  Buffer.from([0xc0,0xaf]), Buffer.from([0xe0,0x80,0xaf]), Buffer.from([0xf4,0x90,0x80,0x80]),
  Buffer.from([0xed,0xa0,0x80]), Buffer.from([0xf0,0x9f]), Buffer.from([0x80]),
  'bad\0tail','a\rb','a\nb','a\tb','\x7f','\u0085','abc\u202edef','u\u2068v','\ufeff',
  '', 'x'.repeat(257)
]) {
  const h = start(message(bad));
  tap(h);
  assert.equal(read(), before);
  h.stop();
}
{
  const h = start(incoming);
  tap(h);
  assert.equal(read(), incoming.data.toString());
  h.stop();
}
{
  const long = 'W'.repeat(256);
  const h = start(message(long));
  tap(h);
  assert.equal(read(), incoming.data.toString());
  for (let i=0; i<4 && read()!==long; ++i) tap(h);
  assert.equal(read(), long);
  h.stop();
}
{
  const h = start(incoming, [], 'text');
  tap(h);
  assert.equal(read(), 'W'.repeat(256));
  h.stop();
}
{
  const h = start(null, [keyboard], 'request.v1');
  tap(h); tap(h,220,145);
  assert(!h.outgoing);
  h.stop();
}
{
  const r = request();
  start(reply(r,'must not save'), [], 'request.v1').stop();
  assert.equal(read(), 'W'.repeat(256));
  start().stop(); // Clear metadata once storage is available again.
  assert.equal(marker()[4], 0);
}
{
  const h = start();
  tap(h,90,435); tap(h,90,435);
  assert.equal(read(), 'W'.repeat(256));
  tap(h,90,435); tap(h);
  assert.equal(read(), null);
  h.stop();
}
{
  // A stale or damaged saved value must not be silently replaced.
  memory.writeFileSync(kv('text'),Buffer.alloc(257,65));
  const h = start(incoming);
  tap(h); tap(h,220,145);
  assert(!h.outgoing);
  assert.equal(read(),'A'.repeat(257));
  h.stop();
  memory.unlinkSync(kv('text'));
}
console.log('PASS notes: minimal imports, icon, user selection, reply binding, cancellation, replay, UTF-8, IPC consent, KV failures');

// Optional full round-trip through an installed Aster Keyboard package.
if (process.argv[3]) {
  const ime = loadPackage(path.resolve(process.argv[3]));
  assert.equal(ime.manifest.id, 'aster.keyboard');
  for (const cancel of [false, true]) {
    let h = start(null,[ime]);
    tap(h); tap(h,220,145);
    h.stop();
    const launch = takeLaunch(h,ime);
    assert.equal(launch.data.length,0);
    const k = new Host(ime,{...defaults, catalog:[pkg,ime],launch}).start();
    k.tick();
    if (cancel) {
      tap(k,28,242); // Type a different letter, then discard.
      tap(k,42,32);
    } else {
      for (const [x,y] of [[333,370],[404,242],[216,242],[122,242]]) tap(k,x,y);
      k.tick();
      shot(k,'typing');
      tap(k,420,435);
    }
    k.stop();
    const result = takeLaunch(k,pkg);
    assert.equal(result.token,launch.token);
    assert.equal(result.data.toString(),cancel ? '' : 'note');
    h = start(result,[ime]);
    assert.equal(read(),'note');
    assert.equal(marker()[4],0);
    h.stop();
  }
  console.log('PASS notes -> keyboard -> notes: commit and cancel');
}
