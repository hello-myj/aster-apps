// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const project = path.resolve(__dirname, '..');
const sim = path.resolve(process.env.ASTER_SIM_ROOT || (process.env.ASTER_SIM_HOME
  ? path.join(process.env.ASTER_SIM_HOME, '_internal') : path.join(project, '../../aster-sim')));
const profiles = require(path.join(sim, 'src/profiles.json'));
const { Host } = require(path.join(sim, 'src/host'));
const { loadPackage } = require(path.join(sim, 'src/package'));
const output = path.resolve(project, 'artifacts/sim');
fs.mkdirSync(output, { recursive: true });

function client(target, { network = false, storage, prefix = target, log } = {}) {
  const deviceProfile = profiles[target === 'riscv' ? 'osptek-p4' : 'lckfb-s3'];
  assert.equal(deviceProfile.target, target);
  const { width, height } = deviceProfile;
  const size = [Math.max(width, height), Math.min(width, height)];
  const scale = size[0] / 320;
  const top = (size[1] - scale * 240) / 2;
  const program = 'aster.goldminer.party.ast';
  const native = process.env.PARTY_TEST_NATIVE === '1';
  const pkg = loadPackage(path.join(project, native ? 'dist' : 'build/sim/standalone', target, program));
  if (native) {
    const base = path.join(project, 'dist', target, 'resources');
    for (const name of fs.readdirSync(base, { recursive: true })) {
      const full = path.join(base, name);
      if (fs.statSync(full).isFile())
        pkg.assets.set(name.split(path.sep).join('/'), fs.readFileSync(full));
    }
  }
  let time = 0;
  const logs = [], audio = [];
  const host = new Host(pkg, {
    deviceProfile, width: size[0], height: size[1], network, clock: network ? undefined : () => time,
    rgb565Frames: true, memoryStorage: storage,
    log: item => { logs.push(item.message); log?.(item.message); },
    send: data => {
      if (data.type === 'audio') audio.push({ op: data.op, size: data.data?.length, handle: data.handle });
    }
  }).start();
  function tick(ms = 0) {
    time += ms;
    host.tick();
    assert.equal(host.exitCode, null);
    assert.equal(host.lastTrap ?? null, null);
  }
  function touch(action, x, y, slot = 0) {
    host.input({ type: 'touch', action, slot, x: Math.floor(x * scale), y: Math.floor(top + y * scale) });
  }
  function tap(x, y, slot = 0) {
    touch(1, x, y, slot);
    touch(3, x, y, slot);
  }
  function key(code) {
    for (const pressed of [true, false]) host.input({ type: 'key', code, pressed });
  }
  function shot(name) {
    tick();
    fs.writeFileSync(path.join(output, prefix + '-' + name + '.png'), host.screen.toBuffer('image/png'));
  }
  function advance(ms) {
    while (ms > 0) {
      const n = Math.min(ms, 400);
      tick(n);
      ms -= n;
    }
  }
  function phase(n, round) {
    return logs.filter(message => message.includes('phase=' + n + ' round=' + round)).length;
  }
  function clean() {
    assert.deepEqual(logs.filter(s => /Missing sprite|profile save failed|effect error|music file=|trap/i.test(s)), []);
    host.stop();
    assert.equal(host.handles.size, 0, 'All resources released');
  }
  tick();
  return { host, logs, audio, pkg, tick, advance, key, touch, tap, shot, phase, clean };
}
module.exports = { client };
