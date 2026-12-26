// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { execFileSync } = require('node:child_process');
const sim = path.resolve(process.argv[2]);
const out = path.resolve(__dirname, '../../build/camera');
const { loadPackage } = require(path.join(sim, 'src/package'));
const { Host, E } = require(path.join(sim, 'src/host'));
const { createCanvas } = require(path.join(sim, 'src/graphics'));
const profiles = require(path.join(sim, 'src/profiles.json'));
const sources = ['xtensa', 'riscv'].map(target => {
  const pkg = loadPackage(path.join(out, 'dist', target, 'aster.camera.ast'));
  const raw = fs.readFileSync(pkg.file);
  assert.deepEqual(raw.subarray(raw.readUInt32LE(40), raw.readUInt32LE(40) + raw.readUInt32LE(44)),
    fs.readFileSync(path.resolve(__dirname, '../icon.bin')));
  assert.ok(pkg.hasAot);
  assert.equal(pkg.manifest.target_id, target);
  assert.deepEqual(pkg.manifest.permissions, ['camera']);
  assert.deepEqual(pkg.manifest.optional, ['camera']);
  assert.deepEqual(WebAssembly.Module.imports(new WebAssembly.Module(pkg.wasm))
    .map(({name}) => name).sort(), ['aster_gfx_call', 'aster_hw_call', 'aster_sys_call']);
  return pkg;
});

function bars(w, h) {
  const c = createCanvas(w, h), g = c.getContext('2d');
  ['#ff0000', '#00ff00', '#0000ff', '#ffff00'].forEach((color, i) => {
    g.fillStyle = color;
    g.fillRect(Math.floor(i * w / 4), 0, Math.ceil(w / 4), h);
  });
  return c;
}
const fixture = path.join(out, 'fixture.png');
fs.writeFileSync(fixture, bars(320, 240).toBuffer('image/png'));

function session({ board = 'lckfb-s3', image = true, fault = '', clock = 0 } = {}) {
  const p = profiles[board], pkg = sources[board === 'osptek-p4' ? 1 : 0];
  const host = new Host(pkg, { width: p.width, height: p.height, clock: () => clock,
    deviceProfile: { ...p, platform: 'desktop' }, camera: image ? fixture : undefined });
  if (image && image !== true) host.camera = image;
  const calls = [], imports = host.imports.bind(host);
  let labels = [];
  host.imports = () => {
    const env = imports();
    const gfx = env.aster_gfx_call, hw = env.aster_hw_call, sys = env.aster_sys_call;
    env.aster_sys_call = (route, a, b, c, d, e) => {
      const rc = sys(route, a, b, c, d, e);
      if (fault === 'mask' && route === 0x10101 && host.u32(b) === 17 && !rc)
        host.u32(d + 8, 0x0e); // missing close
      return rc;
    };
    env.aster_hw_call = (route, a, b, c, d, e) => {
      assert.ok([0x70105, 0x110101, 0x110102, 0x110103, 0x110104].includes(route));
      let rc = hw(route, a, b, c, d, e);
      if (route >>> 16 === 17) {
        const op = route & 255;
        if (fault === 'size' && op === 3 && !rc) host.u32(b + 12, 0xffffffff);
        if (fault === 'close' && op === 4 && !rc) rc = E.IO;
        if (op === 2 && !rc) {
          const s = [...host.handles.values()].find(x => x.kind === 'surface');
          assert.equal(s.ptr, b); // actual capture lands directly in the surface
          assert.ok(c <= 320 * 240 * 2);
        }
        calls.push({ op, rc });
      }
      return rc;
    };
    env.aster_gfx_call = (route, a, b, c, d, e) => {
      if (route === 0x90101) {
        labels = [];
        const cmds = host.u32(b + 4), n = host.u32(b + 8), arena = host.u32(b + 12);
        for (let i = 0; i < n; i++) {
          const cmd = cmds + i * 24;
          if ((host.u32(cmd) & 255) === 7)
            labels.push(host.string(arena + host.u32(cmd + 12), host.u32(cmd + 16) & 0xffff));
        }
      }
      const rc = gfx(route, a, b, c, d, e);
      if (fault === 'display' && route === 0x90101 && labels.includes('暂停') &&
          labels.some(s => s.startsWith('丢帧'))) return E.IO;
      return rc;
    };
    return env;
  };
  host.start();
  const count = op => calls.filter(call => call.op === op).length;
  const has = s => assert.ok(labels.includes(s), JSON.stringify(labels));
  const tick = dt => {
    clock += dt;
    const n = count(2);
    host.tick();
    assert.ok(count(2) - n <= 1);
  };
  const tap = (x = 258, y = 207, upX = x, slot = 0) => {
    host.input({type: 'touch', x, y, action: 1, slot});
    host.input({type: 'touch', x: upX, y, action: 3, slot});
  };
  const shot = name => fs.writeFileSync(path.join(out, name + '.png'), host.screen.toBuffer('image/png'));
  const pixel = (x, y) => [...host.screen.getContext('2d').getImageData(x, y, 1, 1).data].slice(0, 3);
  const closed = () => {
    assert.ok(!host.cameraStream);
    assert.ok(![...host.handles.values()].some(x => x.kind === 'camera'));
    const surface = [...host.handles.values()].find(x => x.kind === 'surface');
    if (surface) assert.ok(!host.bytes(surface.ptr, 153600).includes(Buffer.from('00f8'.repeat(20), 'hex')));
    assert.notDeepEqual(pixel(32, 120), [255, 0, 0]);
  };
  const stop = () => {
    const surface = [...host.handles.values()].find(x => x.kind === 'surface');
    host.stop();
    closed();
    assert.equal(host.handles.size, 0);
    assert.ok(host.bytes(surface.ptr, 153600).every(b => b === 0));
  };
  return { host, calls, tick, tap, shot, pixel, has, count, stop, closed };
}

{
  const t = session({ clock: 0xffffffc0 });
  assert.deepEqual([t.host.width, t.host.height], [320, 240]);
  t.has('开始预览');
  t.shot('ready');
  t.tick(0);
  t.tap(258, 207, 20);
  t.tap(258, 207, 258, 1);
  for (const [action, y] of [[1, 207], [2, 80], [3, 207]])
    t.host.input({type: 'touch', action, x: 258, y});
  t.tap(155, 112);
  assert.equal(t.calls.length, 0);
  t.tap();
  assert.deepEqual(t.calls.map(c => c.op), [1, 3]);
  const firstHandle = t.host.cameraStream.handle;
  const waiting = t.host.presentCount;
  t.tick(99);
  assert.equal(t.calls.at(-1).rc, E.AGAIN);
  assert.equal(t.host.presentCount, waiting);
  t.tick(1);
  assert.deepEqual([40, 120, 200, 280].map(x => t.pixel(x, 120)),
    [[255, 0, 0], [0, 255, 0], [0, 0, 255], [255, 255, 0]]);
  t.has('模拟预览');
  t.has('丢帧 0');
  t.shot('live');
  t.tick(300);
  t.has('丢帧 2');
  assert.equal(t.count(2), 3);
  t.tap(); t.closed(); t.has('预览已停止'); t.shot('paused');
  t.tick(500);
  assert.equal(t.count(2), 3);
  t.tap();
  assert.notEqual(t.host.cameraStream.handle, firstHandle);
  t.tick(100);
  t.host.setPaused(true);
  t.closed();
  t.host.setPaused(false);
  t.tick(500); t.closed();
  assert.equal(t.count(1), 2);
  t.tap(); t.tick(100);
  assert.equal(t.host.setPermission('aster.camera', 'camera', false), 0);
  assert.ok(!t.host.cameraStream);
  t.tick(1); t.closed(); t.has('请开启相机权限后重试'); t.shot('revoked');
  t.tap(); t.closed();
  assert.equal(t.calls.at(-1).rc, E.PERMISSION);
  assert.equal(t.host.setPermission('aster.camera', 'camera', true), 0);
  t.tick(100); t.closed();
  t.tap(); t.tick(100); t.has('丢帧 0');
  t.tap(54);
  t.closed();
  assert.equal(t.host.exitCode, 0);
  t.stop();
}
{
  const t = session({image: bars(99, 61)});
  t.tap(); t.tick(100);
  assert.deepEqual(t.pixel(110, 89), [255, 0, 0]);
  assert.deepEqual(t.pixel(208, 149), [255, 255, 0]);
  for (const [x, y] of [[109,89], [110,88], [209,149], [208,150]])
    assert.deepEqual(t.pixel(x, y), [0, 0, 0]);
  t.shot('small');
  t.host.camera.width++;
  t.tick(100); t.closed(); t.has('预览中断，请检查相机后重试');
  t.stop();
}
{
  const t = session({image: false});
  t.has('未检测到可用的相机流');
  t.tap(); t.closed();
  t.host.camera = bars(320, 240);
  t.host.features.add(4);
  t.tap(); t.has('开始预览');
  assert.equal(t.calls.length, 0);
  t.tap(); t.tick(100);
  assert.ok(t.host.cameraStream);
  t.stop();
  assert.equal(t.count(4), 1);
}
{
  const t = session({board: 'osptek-p4', image: false});
  t.has('未检测到可用的相机流');
  t.tap(390, 369); t.tick(100);
  assert.equal(t.calls.length, 0);
  t.closed(); t.shot('p4'); t.stop();
}
{
  // Explicit preview fixtures may add a virtual sensor. Board identity
  // cannot substitute for service negotiation or the start button.
  const t = session({board: 'osptek-p4', image: true});
  assert.equal(t.count(1), 0);
  t.tap(390, 369); t.tick(100);
  assert.equal(t.count(1), 1);
  assert.equal(t.count(2), 1);
  t.tap(390, 369);
  t.closed(); t.stop();
}
for (const fault of ['mask', 'size', 'close', 'display']) {
  const t = session({fault});
  t.tap(); t.tick(100);
  if (fault === 'mask') assert.equal(t.calls.length, 0);
  if (fault === 'size') assert.deepEqual(t.calls.map(c => c.op), [1, 3, 4]);
  if (fault === 'close') {
    t.tap(54);
    t.has('已经停止取帧，未能确认断电');
    assert.equal(t.host.exitCode, null);
    t.tap(54);
    assert.equal(t.host.exitCode, 0);
  }
  t.closed();
  t.stop();
}
{
  const image = bars(320, 240);
  const owner = session({image}), other = session({image});
  owner.tap(); other.tap();
  other.has('相机正被使用，请稍后重试');
  other.closed();
  owner.stop();
  other.tap(); other.tick(100); other.has('丢帧 0');
  other.stop();
}
{
  const t = session({clock: 0xffffff00});
  t.tap();
  t.host.cameraStream.start += 5000; // withhold new simulated frames across clock wrap
  t.tick(3999);
  assert.ok(t.host.cameraStream);
  t.tick(1);
  t.has('预览中断，请检查相机后重试');
  t.closed(); t.stop();
}
{
  const t = session({image: bars(321, 240)});
  t.tap();
  assert.equal(t.calls.length, 0);
  t.has('仅支持 320 x 240 以内的 RGB565');
  t.stop();
}
console.log('PASS Camera: consent, 10 fps, RGB565, centered preview, drop count, pause, ' +
  'revocation, retry, exit, malformed status, close failure and unsupported P4');

const diagnostics = path.join(out, 'replay.json');
execFileSync(process.execPath, [path.join(sim, 'src/cli.js'), sources[0].file,
  '--headless', '--profile', 'lckfb-s3', '--camera', fixture,
  '--replay', path.join(__dirname, 'preview.json'), '--diagnostics', diagnostics,
  '--screenshot', path.join(out, 'replay.png')], {stdio: 'inherit'});
const report = JSON.parse(fs.readFileSync(diagnostics, 'utf8'));
assert.equal(report.code, 0);
assert.equal(report.diagnostics.trap, null);
assert.deepEqual(report.state.storage, []);
assert.ok(!report.diagnostics.handles.camera);
const calls = report.diagnostics.abiCalls;
assert.deepEqual(['open', 'status', 'read', 'close'].map(op => calls['aster_cam_stream_' + op]),
  [3, 3, 13, 3]);
console.log('PASS 20-step lckfb-s3 CLI replay, no storage writes or camera handles left');
