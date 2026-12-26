// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const [sim, file, clips] = process.argv.slice(2).map(arg => path.resolve(arg));
const { Host } = require(path.join(sim, 'src/host'));
const { loadPackage } = require(path.join(sim, 'src/package'));
const pkg = loadPackage(file);
assert.equal(pkg.hasAot, true);
assert.deepEqual(pkg.manifest.file_types, ['h264', '264']);
assert.deepEqual([...pkg.assets.keys()].sort(), ['APACHE-2.0.txt', 'H264BSD-LICENSE.txt']);
assert.equal(pkg.assets.get('H264BSD-LICENSE.txt').toString().replaceAll('\r\n', '\n'),
  fs.readFileSync(path.join(clips, '..', 'h264bsd', 'LICENSE.md'), 'utf8'));
assert.deepEqual(WebAssembly.Module.imports(new WebAssembly.Module(pkg.wasm))
  .map(x => x.name).sort(), ['aster_gfx_call', 'aster_media_call', 'aster_storage_call', 'aster_sys_call']);
assert.equal(pkg.manifest.memory.initial, 2097152);
assert.equal(pkg.manifest.memory.max, 3145728);
const clip = name => fs.readFileSync(path.join(clips, name));
{
  const module = new WebAssembly.Module(fs.readFileSync(path.join(clips, '..', 'decoder.wasm')));
  assert.deepEqual(WebAssembly.Module.imports(module), []);
  const {memory, test_buffer, test_decode} = new WebAssembly.Instance(module).exports;
  const probe = (name, part, fault = 0) => {
    const data = clip(name);
    new Uint8Array(memory.buffer, test_buffer(), data.length).set(data);
    return test_decode(data.length, part, fault);
  };
  for (const n of [1, 2, 3, 7, 128, 4096]) assert.equal(probe('bars.h264', n), 12);
  assert.equal(probe('bad.h264', 1), -14);
  assert.equal(probe('cut.h264', 2), -14);
  assert.equal(probe('large.h264', 128), -20);
  assert.equal(probe('bars.h264', 32, 1), -7);
  assert.equal(probe('bars.h264', 32, 2), -7);
  assert.equal(probe('limit.264', 1), 4);
  assert.equal(memory.buffer.byteLength, 2097152);
  console.log('PASS standalone decoder: no imports, split start codes, I/O errors, fixed pool, reopen');
}
const out = name => path.join(clips, '..', name + '.png');
const media = h => [...h.handles.values()].filter(x => ['file', 'pcm', 'dir'].includes(x.kind));
function session(name, sound = false, start = 0, options = {}) {
  let now = start;
  let audio = 0, short = false, retry = false;
  const frames = [];
  const host = new Host(pkg, { width: 480, height: 480, clock: () => now,
    deviceProfile: { board: 'osptek-p4-st7102' }, ...options,
    pcmOutput: b => { assert(b.every(x => x === 0)); audio += b.length / 4; } });
  const sd = path.join(host.shared, 'sd');
  host.storageFs.writeFileSync(path.join(sd, name), clip(name));
  if (sound) host.storageFs.writeFileSync(path.join(sd, 'bars.pcm'),
    Buffer.alloc(typeof sound === 'number' ? sound : 38400));
  const imports = host.imports.bind(host);
  host.imports = () => {
    const calls = imports(), gfx = calls.aster_gfx_call, pcm = calls.aster_media_call;
    const storage = calls.aster_storage_call;
    let sidecar = 0, reads = 0, opens = 0;
    calls.aster_storage_call = (route, a, b, c, d, e) => {
      if (options.split && route === 0x80102 && a === sidecar)
        c = Math.min(c, reads++ % 2 ? 1 : 4095);
      const rc = storage(route, a, b, c, d, e);
      if (!rc && route === 0x80101 && host.string(a, b).endsWith('.pcm'))
        sidecar = host.u32(d);
      return rc;
    };
    calls.aster_gfx_call = (route, a, b, c, d, e) => {
      if (route === 0x9010b) {
        const [handle, ptr, x, y, w, h, pitch] = Array.from({length: 7}, (_, i) => host.u32(b + i * 4));
        assert(handle && w && h && pitch === w && x * 2 + w === 480 && y * 2 + h === 480);
        const buf = host.bytes(ptr, w * h * 2);
        const pixel = (x, y) => buf.readUInt16LE(2 * (y * w + x));
        const bars = Array.from({length: 4}, (_, i) => pixel(w / 8 + i * w / 4, 12));
        frames.push({now: now - start, w, h, bars, block: pixel(6, h - 10)});
      }
      return gfx(route, a, b, c, d, e);
    };
    calls.aster_media_call = (route, a, b, c, d, e) => {
      if (route === 0x20101 && options.busyResume && ++opens > 1) return -5;
      const n = pcm(route, a, b, c, d, e);
      if (route === 0x20102) {
        if (n > 0 && n < c) short = true;
        if (n === -15) retry = true;
      }
      return n;
    };
    return calls;
  };
  host.start();
  const tick = ms => { now = start + ms; host.tick(); };
  const tap = (x, y) => {
    for (const action of [1, 3]) host.input({type:'touch', x, y, action});
  };
  const close = () => {
    host.call('aster_app_stop');
    assert.deepEqual(media(host), []);
    host.call('aster_app_destroy');
    assert.equal(host.handles.size, 0);
    assert.equal(host.memory.buffer.byteLength, pkg.manifest.memory.initial);
    host.stop();
  };
  const shot = name => fs.writeFileSync(out(name), host.screen.toBuffer('image/png'));
  tick(0);
  if (!options.launch) {
    if (name === 'bars.h264' && !sound) shot('list');
    host.input({type:'touch', x:140, y:130, action:3});
    host.input({type:'touch', x:402, y:44, action:1});
    host.input({type:'touch', x:140, y:130, action:3});
    assert.equal(host.exitCode, null);
    assert.deepEqual(media(host), [], 'isolated release or cross-target drag must not select a file');
    tap(140, 130);
    tick(0);
  }
  return { host, frames, tap, tick, close, shot, audio: () => ({audio, short, retry}) };
}

function checkFrame(t, w, h) {
  const f = t.frames[0];
  assert(f, JSON.stringify(t.host.logs));
  assert.deepEqual([f.w, f.h], [w, h]);
  const expected = [[235,42,14], [22,208,63], [22,58,236], [255,221,63]];
  f.bars.forEach((pixel, i) => {
    const rgb = [pixel >> 11 << 3, (pixel >> 5 & 63) << 2, (pixel & 31) << 3];
    assert(rgb.every((c, j) => Math.abs(c - expected[i][j]) <= 12), JSON.stringify(rgb));
  });
  assert.equal(f.block, 65535);
}

{
  const t = session('bars.h264', false, 0xffffffb0);
  checkFrame(t, 160, 90);
  t.shot('play');
  t.tick(99); assert.equal(t.frames.length, 1);
  t.tick(100); assert.equal(t.frames[1].block, 0);
  t.tap(60, 447);
  t.tick(580); assert.equal(t.frames.length, 2);
  t.host.setPaused(true); t.host.setPaused(false);
  t.tick(610); assert.equal(t.frames.length, 2);
  t.tap(60, 447); t.tick(709); assert.equal(t.frames.length, 2);
  for (let i = 2; i <= 12; ++i) t.tick(510 + 100 * i);
  assert.deepEqual(t.frames.map(x => x.now), [0,100,710,810,910,1010,1110,1210,1310,1410,1510,1610]);
  assert.deepEqual(media(t.host), []);
  assert(t.host.logs.some(x => x.message.includes('ended frames=12')));
  t.tap(40, 442); t.tick(1740); assert.equal(t.frames.length, 13);
  t.tap(418, 448); t.tick(1770); assert.deepEqual(media(t.host), []);
  t.tap(130, 125); t.tick(1800); assert.equal(t.frames.length, 14);
  t.close();
}
{
  const t = session('limit.264');
  checkFrame(t, 480, 320);
  t.shot('limit');
  for (let ms = 1; ms <= 270; ms++) t.tick(ms);
  assert.deepEqual(t.frames.map(x => x.now), [0,66,133,200]);
  assert.deepEqual(media(t.host), []);
  t.close();
}
{
  const t = session('fraction.h264');
  for (let ms = 1; ms <= 1002; ms++) t.tick(ms);
  assert.deepEqual(t.frames.map(x => x.now), Array.from({length:30}, (_, i) => Math.floor(i * 1001 / 30)));
  assert.deepEqual(media(t.host), []);
  t.close();
}
{
  const t = session('bars.h264', true);
  checkFrame(t, 160, 90);
  t.tick(0); t.tick(0); t.tick(20);
  t.tick(100);
  assert.equal(t.frames.length, 2);
  t.host.setPaused(true);
  assert(!t.host.pcm);
  t.tick(500); t.host.setPaused(false);
  for (let ms = 500; ms <= 1650; ms += 10) t.tick(ms);
  assert.equal(t.frames.length, 12);
  assert.deepEqual(media(t.host), []);
  const {audio, short, retry} = t.audio();
  assert(short && retry && audio === 57600, JSON.stringify({audio, short, retry}));
  t.close();
}
for (const [name, code] of [['bad.h264',-14], ['cut.h264',-14], ['main.h264',-3],
                             ['wide.h264',-3], ['large.h264',-20]]) {
  const t = session(name);
  for (let ms = 10; ms <= 100; ms += 10) t.tick(ms);
  assert.deepEqual(t.frames, []);
  assert.deepEqual(media(t.host), []);
  assert(t.host.logs.some(x => x.message.includes('code=' + code)), name + JSON.stringify(t.host.logs));
  t.close();
}
{
  // An unavailable optional PCM route must still allow silent playback.
  const t = session('bars.h264', true, 0, {deviceProfile: {board: 'aster.simulator'}});
  checkFrame(t, 160, 90);
  assert(!t.host.pcm);
  t.close();
}
for (const bytes of [3200, 64000]) {
  // A shorter sidecar drains and hands off to wall time. A longer one
  // must stop when the last video frame expires.
  const t = session('bars.h264', bytes);
  for (let ms = 10; ms <= 1300; ms += 10) t.tick(ms);
  assert.deepEqual(t.frames.map(x => x.now), Array.from({length:12}, (_, i) => i * 100));
  assert.equal(t.audio().audio, Math.min(38400, bytes) * 3 / 2);
  assert.deepEqual(media(t.host), []);
  t.close();
}
{
  const t = session('bars.h264', 4095);
  t.tick(10);
  assert(t.host.logs.some(x => x.message.includes('code=-14')));
  assert.deepEqual(media(t.host), []);
  t.close();
}
{
  const t = session('bars.h264', 4096, 0, {split: true});
  for (let ms = 10; ms <= 1300; ms += 10) t.tick(ms);
  assert.equal(t.frames.length, 12);
  assert.equal(t.audio().audio, 6144);
  assert.deepEqual(media(t.host), []);
  t.close();
}
{
  const t = session('bars.h264', true, 0, {busyResume: true});
  t.tick(20);
  t.host.input({type:'touch', x:418, y:448, action:1});
  t.host.setPaused(true);
  t.host.setPaused(false);
  t.host.input({type:'touch', x:418, y:448, action:3});
  assert(!t.host.pcm);
  for (let ms=30; ms<=1300; ms+=10) t.tick(ms);
  assert.equal(t.frames.length,12, 'audio busy on resume must preserve the video session');
  assert.deepEqual(media(t.host), []);
  t.close();
}
{
  // Open the second page, descend into a UTF-8 folder, stop and go up.
  const t = session('bars.h264');
  const sd = path.join(t.host.shared, 'sd'), mem = t.host.storageFs;
  for (let i = 0; i < 20; ++i) mem.writeFileSync(path.join(sd, 'skip-' + i + '.txt'), '');
  for (let i = 0; i < 4; ++i) mem.writeFileSync(path.join(sd, 'clip-' + i + '.264'), clip('bars.h264'));
  mem.mkdirSync(path.join(sd, '本地'));
  mem.writeFileSync(path.join(sd, '本地', '色条.H264'), clip('limit.264'));
  t.tap(420, 440); t.tick(1); t.tick(2);
  t.tap(406, 440); t.tick(3); t.tick(4);
  t.tap(132, 126); t.tick(5);
  t.tap(132, 126); t.tick(6);
  assert.equal(t.frames[1].w, 480);
  t.tap(420, 440); t.tick(7);
  t.tap(401, 40); t.tick(8); t.tick(9);
  assert.deepEqual(media(t.host), []);
  t.close();
}
{
  const launch = { kind: 1, sender: 'aster.files', target: 'aster.video', data: Buffer.from('/sd/bars.h264') };
  const t = session('bars.h264', false, 0, {launch});
  checkFrame(t, 160, 90);
  assert(t.host.launchConsumed);
  t.close();
  console.log('PASS file launch');
}
console.log('PASS ABI 5 video: RGB565, crop, max dimensions, fractional PTS, clock wrap, pause, PCM, replay, limits, cleanup');
