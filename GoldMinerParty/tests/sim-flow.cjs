// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';

const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { fork } = require('node:child_process');
const { once } = require('node:events');
const { setTimeout: pause } = require('node:timers/promises');
const project = path.resolve(__dirname, '..');
const output = path.join(project, 'artifacts', 'sim');

if (process.argv[2] === 'client') {
  const { Host } = require('../../../aster-sim/src/host');
  const { loadPackage } = require('../../../aster-sim/src/package');
  const [, , , target, width, height] = process.argv;
  const pkg = loadPackage(path.join(project, 'dist', target, 'aster.goldminer.party.ast'));
  const root = path.join(project, 'dist', target, 'resources');
  function addAssets(dir) {
    for (const ent of fs.readdirSync(dir, { withFileTypes: true })) {
      const file = path.join(dir, ent.name);
      if (ent.isDirectory()) addAssets(file);
      else pkg.assets.set(path.relative(root, file).split(path.sep).join('/'), fs.readFileSync(file));
    }
  }
  addAssets(root);
  const h = new Host(pkg, { width: +width, height: +height, network: true }).start();
  const scale = Math.min(+width / 320, +height / 240);
  const top = (+height - scale * 240) / 2;
  let messages = 0;
  const timer = setInterval(() => {
    h.tick();
    if (h.exitCode !== null) throw Error('Client exit=' + h.exitCode);
    for (const row of h.logs.slice(messages)) process.send({ log: row.message });
    messages = h.logs.length;
  }, 24);
  process.on('message', message => {
    if (message.shot) {
      const result = path.join(output, target + '-' + message.shot + '.png');
      fs.writeFileSync(result, h.screen.toBuffer('image/png'));
    }
    if (message.tap) {
      const [x, y] = message.tap;
      for (const action of [1, 3]) h.input({ type: 'touch', action, slot: 0,
        x: Math.floor(x * scale), y: Math.floor(top + y * scale) });
    }
    if (message.stop) {
      clearInterval(timer);
      h.stop();
      process.disconnect();
    }
    if (message.id) process.send({ reply: message.id });
  });
  h.tick();
  process.send({ ready: true });
} else {
  const { WebSocket } = require('../server/node_modules/ws');
  const { createService, VERSION, ACTION } = require('../server/index.cjs');

  async function waitFor(predicate, label, timeout = 5000) {
    const deadline = Date.now() + timeout;
    while (Date.now() < deadline) {
      const value = predicate();
      if (value) return value;
      await pause(24);
    }
    assert.fail('Timed out waiting for ' + label);
  }

  async function simulator(target, width, height) {
    const child = fork(__filename, ['client', target, width, height]);
    const logs = [];
    const replies = new Set();
    let ready = false, id = 0;
    child.on('message', row => {
      if (row.ready) ready = true;
      if (row.log) logs.push(row.log);
      if (row.reply) replies.add(row.reply);
    });
    try {
      await waitFor(() => ready, target + ' startup');
    } catch (error) {
      child.kill();
      throw error;
    }
    async function message(body) {
      const request = ++id;
      child.send({ ...body, id: request });
      await waitFor(() => replies.delete(request), target + ' client input');
    }
    return { child, logs, message, tap: (x, y) => message({ tap: [x, y] }),
      shot: shot => message({ shot }),
      state: (phase, round) => logs.find(row => row.includes('phase=' + phase + ' round=' + round)),
      stop: async () => {
        if (child.connected) {
          child.send({ stop: true });
          await once(child, 'exit');
        }
      }
    };
  }

  const keypad = { 0: [118, 183], '.': [180, 183], ':': [250, 152] };
  for (let i = 1; i <= 9; i++)
    keypad[i] = [55 + ((i - 1) % 3) * 62, 90 + Math.floor((i - 1) / 3) * 31];

  async function address(client, port) {
    await client.tap(190, 166);
    await client.tap(250, 90);
    for (const char of '127.0.0.1:' + port) await client.tap(...keypad[char]);
    await client.tap(250, 184);
  }

  async function run() {
    fs.mkdirSync(output, { recursive: true });
    const service = createService({ port: 0 });
    let a, b, clock;
    try {
      await once(service.wss, 'listening');
      const port = service.wss.address().port;
      clock = setInterval(service.step, 40);
      a = await simulator('xtensa', 320, 240);
      b = await simulator('riscv', 480, 480);
      await Promise.all([a.shot('original-menu'), b.shot('original-menu')]);
      await b.tap(70, 155);
      await waitFor(() => b.logs.some(row => row.includes('GoldMiner scene=GOAL')), 'original single-player start');
      await b.tap(280, 15);
      await b.tap(110, 126);
      await waitFor(() => b.logs.filter(row => row.includes('GoldMiner scene=MENU')).length >= 2,
        'return from original game');
      await Promise.all([a.tap(70, 199), b.tap(70, 199)]);
      await pause(65);
      await Promise.all([a.shot('home'), b.shot('home')]);
      await Promise.all([address(a, port), address(b, port)]);
      await a.tap(80, 128);
      const state = await waitFor(() => a.state(0, 0), 'creator to enter the lobby');
      await b.tap(237, 128);
      for (const char of state.slice(-4)) await b.tap(...keypad[char]);
      await b.tap(250, 184);
      await waitFor(() => b.state(0, 0), 'guest to enter the lobby');
      await Promise.all([a.shot('lobby'), b.shot('lobby')]);
      await a.tap(150, 191);
      await waitFor(() => a.state(2, 1) && b.state(2, 1), 'both players to enter round one');
      await Promise.all([a.shot('mine'), b.shot('mine')]);
      const scored = player => player.logs.some(row => row.startsWith('MineParty score='));
      const until = Date.now() + 22000;
      while ((!scored(a) || !scored(b)) && Date.now() < until) {
        await Promise.all([a.tap(150, 220), b.tap(150, 220)]);
        await pause(139);
      }
      assert.ok(scored(a) && scored(b), 'Both real clients should score');
      clearInterval(clock);
      for (let batch = 0; batch < 340 && !(a.state(4, 3) && b.state(4, 3)); batch++) {
        service.step(10);
        await pause(35);
      }
      await waitFor(() => a.state(4, 3) && b.state(4, 3), 'both players to see the final results');
      await Promise.all([a.shot('final'), b.shot('final')]);
      await a.tap(63, 191);
      await waitFor(() => a.logs.filter(row => row.includes('phase=0 round=0')).length === 2 &&
        b.logs.filter(row => row.includes('phase=0 round=0')).length === 2, 'return to lobby');
      const roomCode = Buffer.from(state.slice(-4), 'ascii');
      const guests = [];
      for (let i = 0; i < 2; i++) {
        const guest = new WebSocket('ws://127.0.0.1:' + port + '/mine');
        await once(guest, 'open', { signal: AbortSignal.timeout(5000) });
        const joined = once(guest, 'message', { signal: AbortSignal.timeout(5000) });
        guest.send(Buffer.from([VERSION, ACTION.JOIN, ...roomCode]));
        const [reply] = await joined;
        assert.deepEqual([...reply.subarray(0, 3)], [VERSION, 1, i + 2]);
        guests.push(guest);
      }
      await a.tap(150, 191);
      await waitFor(() => a.logs.filter(row => row.includes('phase=1 round=1')).length === 2,
        'countdown with four players');
      service.step(75);
      await waitFor(() => b.logs.filter(row => row.includes('phase=2 round=1')).length === 2,
        'round with four players');
      await Promise.all([a.shot('mine-four'), b.shot('mine-four')]);
      const hostLeft = once(guests[1], 'message', { signal: AbortSignal.timeout(5000) });
      await a.tap(160, 27);
      const [reply] = await hostLeft;
      assert.equal(reply[3], 1, 'The centered menu still leaves the room and transfers the host');
      console.log('Two real simulator clients created and joined one room, scored, completed all rounds, and returned to the lobby.');
      console.log('Four-player layout captured and its centered menu verified.');
    } catch (error) {
      console.error({ xtensa: a?.logs, riscv: b?.logs });
      throw error;
    } finally {
      clearInterval(clock);
      await Promise.all([a?.stop(), b?.stop()]);
      await service.close();
    }
  }

  run().catch(error => {
    console.error(error);
    process.exitCode = 1;
  });
}
