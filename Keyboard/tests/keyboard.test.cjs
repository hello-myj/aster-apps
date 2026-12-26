// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const root = path.resolve(__dirname, '../..');
const sim = path.resolve(process.env.ASTER_SIM_ROOT || path.join(root, '../aster-sim-graphics-cli'));
const { Host } = require(path.join(sim, 'src/host'));
const { loadPackage } = require(path.join(sim, 'src/package'));
const { takeLaunch } = require(path.join(sim, 'src/launch'));
const output = path.join(root, 'build/keyboard');
const app = loadPackage(path.join(output, 'dist/riscv/aster.keyboard.ast'));
const sender = 'aster.example.request';
const positions = {
  shift: [40, 369], erase: [440, 369], mode: [42, 433], lang: [122, 433],
  space: [262, 433], done: [420, 433], cancel: [46, 32], close: [240, 330],
  first: [60, 177], second: [174, 177], third: [290, 177], fourth: [406, 177]
};
for (const [keys, x, y] of [['qwertyuiop', 28, 241], ['asdfghjkl', 52, 305], ['zxcvbnm', 99, 369]]) {
  [...keys].forEach((key, i) => positions[key] = [x + 47 * i, y]);
}

function session(t, limit = 64, options = {}, screen = {}) {
  let ms = 0;
  const caller = { manifest: { id: sender, permissions: ['ime'] } };
  const decoy = { manifest: { id: 'aster.example.other', permissions: ['ime'] } };
  const request = { kind: 3, sender, target: app.manifest.id, recipient: app,
    token: 0xf1234567, limit, data: Buffer.alloc(0), ...options };
  const host = new Host(app, {
    width: 480, height: 480, ...screen, maxTouchPoints: 5, clock: () => ms,
    deviceProfile: { board: 'osptek-p4-st7102' },
    launch: limit === null ? undefined : request, catalog: [decoy, caller, app]
  }).start();
  t.after(() => host.stop());
  const tick = () => { ms += 34; host.tick(); };
  const touch = (key, action, slot = 0) => {
    const [x, y] = typeof key === 'string' ? positions[key] : key;
    host.input({ type: 'touch', x, y, action, slot });
  };
  const taps = (...keys) => {
    for (const key of keys) {
      touch(key, 1);
      touch(key, 3);
    }
    tick();
  };
  function screenshot(name) {
    fs.mkdirSync(output, { recursive: true });
    fs.writeFileSync(path.join(output, name + '.png'), host.screen.toBuffer('image/png'));
  }
  function reply(expected) {
    assert.equal(host.exitCode, 0);
    assert.equal(host.switchTo, sender);
    host.stop();
    const result = takeLaunch(host, caller);
    assert.equal(result.kind, 4);
    assert.equal(result.sender, 'aster.keyboard');
    assert.equal(result.target, sender);
    assert.equal(result.token, request.token);
    assert.equal(result.limit, limit);
    assert.deepEqual(result.data, Buffer.from(expected));
    assert.equal(host.imeReply, null);
    assert.equal(host.outgoing, null);
    assert.equal(host.handles.size, 0);
    assert.deepEqual(host.logs, []);
  }
  tick();
  assert.equal(host.exitCode, null);
  assert.ok(host.presentCount > 0);
  return { host, caller, taps, touch, reply, screenshot };
}

test('real package carries AOT, explicit provider role and only the ime permission', () => {
  assert.equal(app.manifest.id, 'aster.keyboard');
  assert.equal(app.hasAot, true);
  assert.equal(app.manifest.input_method, true);
  assert.deepEqual(app.manifest.permissions, ['ime']);
  assert.deepEqual(app.manifest.requires, ['display', 'touch']);
});

test('a scaled portrait canvas maps physical touches back to logical keys', t => {
  const { taps, reply } = session(t, 10, {}, {width:240,height:320});
  taps(...['h', 'i', 'done'].map(key => {
    const [x, y] = positions[key];
    return [Math.floor(x / 2), Math.floor(y / 2) + 40];
  }));
  reply('hi');
});

test('mixed text, shift, digits, both symbol pages, target and token preservation', t => {
  const { host, taps, reply, screenshot } = session(t);
  assert.equal(host.launchConsumed, true);
  screenshot('en');
  taps('shift', 'h', 'i', 'space', 'mode', 'q', 'w', 'p', 'l');
  screenshot('numbers');
  taps('shift', 'q', 'w', 'mode', 'a', 'done');
  reply('Hi 120@[]a');
});

test('whole phrases and multi-byte deletion, Chinese punctuation and choice index', t => {
  const { taps, reply, screenshot } = session(t, 32);
  taps('lang', ...'nihao');
  screenshot('phrase');
  taps('first', [45, 177], ...'shijie', 'space', 'erase', ...'jie', 'first', ...'shi');
  screenshot('choices');
  taps('second', 'done');
  reply('你好，世界时');
});

test('unlisted spelling can be preserved and active spelling backspaces separately', t => {
  const { taps, reply } = session(t);
  taps('lang', ...'xyza', 'erase', 'space', ...'ni', 'shift', 'done');
  reply('xyzni');
});

test('byte limit never splits a UTF-8 phrase or single character', t => {
  const { taps, reply, screenshot } = session(t, 5);
  taps('lang', ...'nihao', 'first');
  screenshot('limit');
  taps('erase', 'erase', 'erase', 'first', 'lang', 'h', 'i', 'x', 'done');
  reply('你hi');
});

test('both byte-limit endpoints and length-preserving scroll', t => {
  for (const limit of [1, 255]) {
    const { taps, reply, screenshot } = session(t, limit, { token: 0 });
    taps(...'w'.repeat(limit + 2));
    if (limit === 255) screenshot('max');
    taps('done');
    reply('w'.repeat(limit));
  }
});

test('cancel and Back return zero bytes even with active composition', t => {
  for (const back of [false, true]) {
    const { host, taps, reply } = session(t);
    taps('a', 'lang', ...'ni');
    if (back) host.input({ type: 'key', code: 1, pressed: true });
    else taps('cancel');
    reply('');
  }
});

test('move off, second finger, pause and an empty confirm cannot submit unintended text', t => {
  const { host, taps, touch, reply } = session(t);
  taps('done');
  assert.equal(host.exitCode, null);
  touch('a', 1);
  touch('s', 2);
  touch('a', 3);
  touch('b', 1);
  touch('cancel', 1, 1);
  touch('cancel', 3, 1);
  touch('b', 3);
  touch('c', 1);
  host.input({ type: 'pause' });
  host.input({ type: 'pause' });
  touch('c', 3);
  taps('done');
  reply('b');
});

test('standalone or invalid launches never act as an IME request', t => {
  for (const [limit, options] of [[null], [0], [256], [1, { kind: 4 }], [5, { data: Buffer.from('x') }]]) {
    const { host, taps, screenshot } = session(t, limit, options);
    if (limit === null) screenshot('standalone');
    taps('h', 'done', 'close');
    assert.equal(host.exitCode, 0);
    assert.ok(!host.outgoing && !host.switchTo);
  }
});

test('permission loss prevents sending, including to another eligible app', t => {
  const { host, caller, taps } = session(t);
  caller.manifest.permissions.length = 0;
  taps('x', 'done');
  assert.equal(host.exitCode, null);
  assert.ok(!host.outgoing);
  taps('cancel');
  assert.equal(host.exitCode, 0);
  assert.ok(!host.switchTo && !host.outgoing);
});
