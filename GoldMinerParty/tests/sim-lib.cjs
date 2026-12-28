// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const { once } = require('node:events');
const { fork } = require('node:child_process');
const { setTimeout: pause } = require('node:timers/promises');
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
// Run each networked player in its own process, with an independent device
// budget, storage and wall clock. IPC carries UI inputs and observations only.
function runClient(inspect) {
  const c = client(process.argv[3], { network: true, prefix: process.argv[4],
    log: log => process.send({ log }) });
  let clock = setInterval(c.tick, 30);
  process.on('disconnect', () => {
    clearInterval(clock);
    c.host.stop();
  });
  process.on('message', msg => {
    // Only change how often the device receives FRAME, never the game clock.
    if (msg.frameMs) {
      clearInterval(clock);
      clock = setInterval(c.tick, msg.frameMs);
    }
    if (msg.tap) c.tap(...msg.tap);
    if (msg.shot) c.shot(msg.shot);
    if (msg.stop) {
      clearInterval(clock);
      c.clean();
      process.disconnect();
      return;
    }
    process.send({ reply: msg.id, state: msg.inspect ? inspect(c.host, msg.inspect) : undefined });
  });
  process.send({ ready: true });
}

async function waitFor(condition, label, timeout = 6000) {
  const deadline = Date.now() + timeout;
  while (Date.now() < deadline) {
    const ok = await condition();
    if (ok) return ok;
    await pause(20);
  }
  assert.fail('Timed out waiting for ' + label);
}

async function simulator(target, prefix) {
  const child = fork(require.main.filename, ['client', target, prefix]);
  const logs = [], replies = new Map();
  let ready = false, id = 0;
  child.on('message', msg => {
    if (msg.ready) ready = true;
    if (msg.log) logs.push(msg.log);
    if (msg.reply) replies.set(msg.reply, msg.state);
  });
  try { await waitFor(() => ready, prefix + ' startup'); }
  catch (e) { child.kill(); throw e; }
  async function send(data) {
    const request = ++id;
    assert.ok(child.connected, prefix + ' is running');
    child.send({ ...data, id: request });
    await waitFor(() => replies.has(request), prefix + ' input');
    const reply = replies.get(request);
    replies.delete(request);
    return reply;
  }
  return {
    logs, prefix, tap: (x, y) => send({ tap: [x, y] }), shot: shot => send({ shot }),
    inspect: (options = true) => send({ inspect: options }),
    framePeriod: frameMs => send({ frameMs }),
    count: text => logs.filter(s => s.includes(text)).length,
    last: () => logs.findLast(s => s.includes('MineParty host=')) || '',
    stop: async () => {
      if (child.exitCode !== null || child.signalCode !== null) {
        assert.equal(child.exitCode, 0, prefix + ' exited unexpectedly');
        return;
      }
      const exited = once(child, 'exit', { signal: AbortSignal.timeout(5000) });
      if (child.connected) child.send({ stop: true });
      try { assert.equal((await exited)[0], 0, prefix + ' clean shutdown'); }
      finally { if (child.exitCode === null) child.kill(); }
    }
  };
}

const keypad = { 0: [118, 183], '.': [180, 183], ':': [250, 152] };
for (let i = 1; i <= 9; i++)
  keypad[i] = [55 + ((i - 1) % 3) * 62, 90 + Math.floor((i - 1) / 3) * 31];

async function join(c, code) {
  const before = c.count('phase=0 round=0');
  await c.tap(230, 151);
  for (const char of code) await c.tap(...keypad[char]);
  await c.shot('entry');
  await c.tap(250, 184);
  await waitFor(() => c.count('phase=0 round=0') > before, c.prefix + ' lobby');
}

module.exports = { client, runClient, simulator, waitFor, keypad, join };
