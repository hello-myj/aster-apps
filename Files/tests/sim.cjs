// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const sim = path.resolve(process.argv[2]);
const out = path.resolve(__dirname, '../../build/files');
const { Host } = require(path.join(sim, 'src/host'));
const { loadPackage } = require(path.join(sim, 'src/package'));
const { takeLaunch } = require(path.join(sim, 'src/launch'));
const pkg = loadPackage(path.join(out, 'dist/riscv/aster.files.ast'));
const raw = fs.readFileSync(pkg.file);
assert.deepEqual(raw.subarray(raw.readUInt32LE(40), raw.readUInt32LE(40) + raw.readUInt32LE(44)),
  fs.readFileSync(path.resolve(__dirname, '../icon.bin')));
const deviceProfile = { board: 'osptek-p4-st7102' };
assert.equal(pkg.hasAot, true);
assert.equal(pkg.manifest.id, 'aster.files');
assert.deepEqual(pkg.manifest.permissions, ['fs', 'sd']);
assert.deepEqual(WebAssembly.Module.imports(new WebAssembly.Module(pkg.wasm)).map(x => x.name).sort(),
  ['aster_gfx_call', 'aster_storage_call', 'aster_sys_call']);
const app = (id, name, ...file_types) => ({ manifest: { id, name, file_types, permissions: ['fs', 'sd'] } });
const nes = app('aster.nes', 'NES', 'nes');
const video = app('aster.video', 'Aster 视频', 'h264', '264');

function session(catalog, paths) {
  let clock = 0, labels = [];
  const host = new Host(pkg, { width: 480, height: 480, deviceProfile, catalog,
    clock: () => clock });
  const root = path.join(host.shared, 'sd'), sd = host.storageFs;
  for (const rel of paths) {
    const target = path.join(root, rel);
    if (rel.endsWith('/')) sd.mkdirSync(target, {recursive: true});
    else {
      sd.mkdirSync(path.dirname(target), {recursive: true});
      sd.writeFileSync(target, Buffer.alloc(1536));
    }
  }
  const imports = host.imports.bind(host);
  host.imports = () => {
    const env = imports(), gfx = env.aster_gfx_call, storage = env.aster_storage_call;
    env.aster_storage_call = (route, ...args) => {
      // The app uses only stat, directory open/next/close.
      assert.ok([8, 9, 10, 11].includes(route & 255), route.toString(16));
      return storage(route, ...args);
    };
    env.aster_gfx_call = (route, a, b, c, d, e) => {
      if (route === 0x90101) {
        const cmds = host.u32(b + 4), count = host.u32(b + 8), arena = host.u32(b + 12);
        for (let i = 0; i < count; ++i) {
          const cmd = cmds + i * 24, op = host.u32(cmd) & 255;
          if (!op) labels = [];
          if (op === 7) labels.push(host.string(arena + host.u32(cmd + 12), host.u32(cmd + 16) & 0xffff));
        }
      }
      return gfx(route, a, b, c, d, e);
    };
    return env;
  };
  const tick = () => { clock += 50; host.tick(); };
  const has = name => assert.ok(labels.includes(name), JSON.stringify({name, labels}));
  const tap = (x, y, endY = y) => {
    host.input({type: 'touch', x, y, action: 1});
    host.input({type: 'touch', x, y: endY, action: 3});
    tick();
  };
  const shot = name => fs.writeFileSync(path.join(out, name + '.png'), host.screen.toBuffer('image/png'));
  const stop = () => {
    assert.equal(host.memory.buffer.byteLength, 131072);
    assert.ok(![...host.handles.values()].some(h => h.kind === 'file' || h.kind === 'dir'));
    host.stop();
    assert.equal(host.handles.size, 0);
  };
  const checkLaunch = (target, file) => {
    assert.equal(host.switchTo, target.manifest.id);
    stop();
    const launch = takeLaunch(host, target);
    assert.equal(launch.sender, 'aster.files');
    assert.equal(launch.kind, 1);
    assert.equal(launch.data.toString(), file);
    assert.equal(takeLaunch(host, target), undefined);
    return launch;
  };
  host.start();
  tick();
  return { host, sd, root, tick, tap, has, shot, stop, checkLaunch };
}

const tree = ['Aster/private.txt', 'video/bars.h264', 'nes/ORBIT.NES', '说明.txt',
  '自制测试卡.nes', '色条.h264'];
{
  const t = session([nes, video], tree);
  t.has('/sd');
  t.has('5 项');
  t.shot('home');
  t.tap(180, 120, 184); // sliding to another row cancels the tap
  t.has('/sd');
  t.tap(180, 120);
  t.has('/sd/nes');
  t.tap(180, 120);
  t.checkLaunch(nes, '/sd/nes/ORBIT.NES');
}
{
  const t = session([nes, video], tree);
  t.tap(180, 184);
  t.has('/sd/video');
  t.tap(180, 120);
  t.checkLaunch(video, '/sd/video/bars.h264');
}
{
  const viewers = Array.from({length: 7}, (_, i) => app('viewer.' + i, '预览器 ' + (i + 1), 'h264'));
  const t = session(viewers, ['本地视频/蓝色海岸.H264']);
  t.tap(180, 120);
  t.tap(180, 120);
  t.has('打开方式');
  t.has('viewer.0');
  t.shot('chooser');
  t.tap(400, 440);
  t.has('viewer.6');
  t.tap(52, 44);
  t.has('/sd/本地视频');
  t.tap(180, 120);
  t.tap(400, 440);
  t.tap(180, 184);
  t.checkLaunch(viewers[6], '/sd/本地视频/蓝色海岸.H264');
}
{
  const viewers = [video, app('preview', '预览', 'h264')];
  const t = session(viewers, ['带空格的 文件.h264']);
  t.tap(180, 120); t.has('打开方式');
  viewers.pop();
  t.tap(180, 184);
  t.has('无法打开文件');
  assert.ok(!t.host.switchTo);
  t.stop();
}
{
  const filename = '长'.repeat(50) + 'a.nes';
  assert.equal(Buffer.byteLength('/sd/' + filename), 159);
  const t = session([nes], [filename]);
  t.tap(180, 120);
  t.checkLaunch(nes, '/sd/' + filename);
}
{
  const folders = Array.from({length: 12}, (_, i) => 'd' + String(i).padStart(2, '0') + '/').reverse();
  const t = session([], folders);
  t.has('1 / 3');
  t.tap(400, 440); t.has('d05');
  t.tap(400, 440); t.has('d11');
  t.tap(50, 440); t.has('d09');
  t.tap(180, 120); t.has('/sd/d05'); t.has('此文件夹为空');
  t.tap(52, 44); t.has('2 / 3'); t.has('d05');
  t.tap(424, 44); t.has('d00');
  t.tap(52, 44);
  assert.equal(t.host.exitCode, 0);
  t.stop();
}
{
  const t = session([], ['1.txt', '2', '3.NES', '长'.repeat(84) + '.a']);
  t.tap(180, 120);
  t.has('没有可用的打开方式');
  t.shot('unknown');
  t.tap(240, 370);
  t.tap(180, 184); t.has('没有可用的打开方式');
  t.tap(52, 44);
  t.tap(180, 312); t.has('路径过长');
  t.tap(52, 44);
  t.host.permissions.delete('sd');
  t.tap(180, 248); t.has('没有读取权限');
  t.tap(424, 44); t.has('无法读取目录');
  t.host.permissions.add('sd');
  t.tap(424, 44); t.has('1.txt');
  assert.ok(!t.host.switchTo);
  t.stop();
}
{
  const paths = Array.from({length: 107}, (_, i) => 'p' + String(i).padStart(3, '0') + '.txt').reverse();
  const t = session([], paths);
  t.has('正在读取');
  t.host.setPaused(true);
  assert.ok(![...t.host.handles.values()].some(h => h.kind === 'dir'));
  t.host.setPaused(false);
  for (let i = 0; i < 5; i++) t.tick();
  t.has('1 / 22'); t.has('p000.txt');
  t.stop();
}
console.log('PASS Files: read-only storage, SD traversal, touch, chooser, paging, UTF-8, errors, cleanup');

if (process.argv[3] && process.argv[4]) {
  const receiver = loadPackage(path.resolve(process.argv[3]));
  const isNes = receiver.manifest.id === 'aster.nes';
  const name = isNes ? 'nes/ORBIT.NES' : 'video/bars.h264';
  const t = session([receiver], tree);
  t.sd.writeFileSync(path.join(t.root, name), fs.readFileSync(process.argv[4]));
  t.tap(180, isNes ? 120 : 184);
  t.tap(180, 120);
  const launch = t.checkLaunch(receiver, '/sd/' + name);
  let ms = 0;
  const child = new Host(receiver, { width: 480, height: 480, deviceProfile, launch,
    memoryStorage: t.sd, clock: () => ms }).start();
  child.tick();
  if (isNes) {
    for (let i = 0; i < 32; i++) { ms += 17; child.tick(); }
    assert.ok(child.pcm && child.presentCount > 10);
  } else {
    const [r, g, b] = child.screen.getContext('2d').getImageData(180, 209, 1, 1).data;
    assert.ok(r > 200 && g < 70 && b < 60);
  }
  assert.ok(child.launchConsumed);
  assert.ok(child.presentCount > 0);
  assert.equal(child.exitCode, null);
  fs.writeFileSync(path.join(out, receiver.manifest.id + '.png'), child.screen.toBuffer('image/png'));
  child.stop();
  console.log('PASS receiver launch', receiver.manifest.id, launch.data.toString());
}
