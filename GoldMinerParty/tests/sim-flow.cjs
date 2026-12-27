// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const assert = require('node:assert/strict');
const { once } = require('node:events');
const { setTimeout: pause } = require('node:timers/promises');
const { runClient, simulator, waitFor, keypad, join } = require('./sim-lib.cjs');

if (process.argv[2] === 'client') {
  runClient();
} else {
  const { createService } = require('../server/index.cjs');

  async function address(c, port) {
    await c.tap(70, 184);
    await c.tap(230, 83); // Select the separate computer-hosted WebSocket mode.
    await c.tap(120, 116);
    await c.tap(250, 90);
    for (const char of '127.0.0.1:' + port) await c.tap(...keypad[char]);
    await c.shot('address');
    await c.tap(250, 184);
  }

  async function run() {
    const service = createService({ port: 0, seed: 15 });
    const members = [];
    const group = (fn) => Promise.all(members.map(fn));
    const all = (text, n = 1) => members.every(c => c.count(text) >= n);
    const ready = async c => {
      await c.tap(160, 208);
      await waitFor(() => c.last().includes('ready=1'), c.prefix + ' ready');
    };
    let clock;
    try {
      await once(service.wss, 'listening');
      const port = service.wss.address().port;
      const a = await simulator('xtensa', 'xtensa-net');
      members.push(a);
      const b = await simulator('riscv', 'riscv-net');
      members.push(b);
      clock = setInterval(() => service.step(), 40);
      await group(c => address(c, port));
      await a.tap(64, 153);
      const state = await waitFor(() => a.logs.find(s => s.includes('phase=0 round=0')), 'room creator');
      const code = state.slice(-4);
      assert.match(code, /^\d{4}$/);
      await join(b, code);
      await waitFor(() => a.last().includes('count=2'), 'both players');
      await ready(b);
      await group(c => c.shot('lobby'));
      clearInterval(clock);
      await a.tap(160, 207);
      await waitFor(() => all('phase=1 round=1'), 'ready for deterministic two-player raid');
      service.step(75 + 55);
      await waitFor(() => all('phase=2 round=1'), 'start');
      await group(c => c.shot('mine'));
      // Real touch DOWN/UP on real clients, with the server clock stopped
      // between points of interest. No simulation state is injected.
      const connections = [...service.wss.clients];
      async function shoot(c, who, tick) {
        const wire = once(connections[who], 'message', { signal: AbortSignal.timeout(3500) });
        await c.tap(147, 147);
        const [packet] = await wire;
        assert.equal(packet[1], 4);
        assert.equal(packet.readUInt16LE(3), tick, 'Fire at the angle actually displayed');
      }
      async function capture(steps, label) {
        service.step(steps);
        await pause(146);
        await group(c => c.shot(label));
      }
      await shoot(a, 0, 55);
      await capture(19, 'outgoing');
      await capture(29, 'grab');
      await capture(2, 'reel');
      await capture(7, 'vulnerable');
      await capture(50, 'before-red');
      await capture(23, 'red');
      await shoot(b, 1, 185);
      await capture(5, 'intercept');
      await capture(5, 'stolen');
      assert.ok(a.count('raid=2 seat=0') && b.count('raid=1 seat=1 steals=1'));
      assert.equal(a.count('MineParty score=') + b.count('MineParty score='), 0);
      await capture(51, 'delivered');
      assert.equal(a.count('MineParty score='), 0);
      assert.equal(b.count('MineParty score=500 seat=1'), 1);
      await capture(5, 'next');
      await shoot(a, 0, 251);
      await capture(90, 'returned');
      assert.ok(a.count('MineParty score=50 seat=0'));
      console.log('P1 hooked big gold, P2 intercepted its moving load, only P2 received the 500.');
      assert.equal(connections.length, 2);
      connections[1].terminate();
      await waitFor(() => b.count('phase=2 round=1 seat=1') >= 2, 'automatic token rejoin');
      await b.shot('rejoined');
      clearInterval(clock);
      await a.tap(160, 20);
      await a.shot('pause');
      assert.equal(service.wss.clients.size, 2, 'Menu alone never leaves the room');
      await a.tap(200, 165);
      // Speed up authoritative ticks only. Inputs and packets still travel over real sockets.
      for (let batch = 0; batch < 96 && !all('phase=3 round=1'); ++batch) {
        service.step(14);
        await pause(44);
      }
      assert.ok(all('phase=3 round=1'));
      await a.tap(44, 166);
      await b.tap(195, 167);
      await waitFor(() => a.last().includes('kit=1') && b.last().includes('kit=3'), 'shop selections');
      await group(c => c.shot('shop'));
      for (let batch = 0; batch < 156 && !all('phase=4 round=3'); ++batch) {
        service.step(22);
        await pause(38);
      }
      assert.ok(all('phase=4 round=3'));
      await group(c => c.shot('final'));
      await a.tap(63, 208);
      await waitFor(() => all('phase=0 round=0', 2), 'return from match');
      for (const [target, prefix] of [['riscv', 'guest-3'], ['xtensa', 'guest-4']]) {
        const c = await simulator(target, prefix);
        members.push(c);
        await address(c, port);
        await join(c, code);
      }
      await waitFor(() => members.every(c => c.last().includes('count=4')), 'four devices');
      await a.tap(41, 139);
      await waitFor(() => members.every(c => c.last().includes('mode=1')), 'shared goal');
      await a.tap(41, 139);
      await waitFor(() => members.every(c => c.last().includes('mode=2')), 'team rules');
      await Promise.all(members.slice(1).map(ready));
      await group(c => c.shot('teams'));
      await a.tap(160, 207);
      await waitFor(() => members.every(c => c.last().includes('kit=0')), 'four-player countdown');
      service.step(75);
      await waitFor(() => members.slice(2).every(c => c.count('phase=2 round=1')), 'four players running');
      service.step(16);
      await pause(140);
      await group(c => c.tap(133, 150));
      await pause(100);
      service.step(15);
      await pause(200);
      await group(c => c.shot('four'));
      await a.tap(160, 23);
      await a.tap(73, 161);
      await waitFor(() => service.wss.clients.size === 3 && b.last().includes('host=1'), 'host transfer');
      await b.shot('takeover');
      console.log('Aster simulator, real WS: two clients scored, rejoined, picked tools, finished and returned.');
      console.log('Four clients then joined the same room, chose teams, launched hooks and transferred the host.');
    } catch (err) {
      console.error(members.map(c => [c.prefix, c.logs.slice(-18)]));
      throw err;
    } finally {
      clearInterval(clock);
      await Promise.allSettled(members.map(c => c.stop())).then(results => {
        for (const result of results) if (result.status === 'rejected') {
          console.error(result.reason);
          process.exitCode = 1;
        }
      });
      await service.close();
    }
  }

  run().catch(err => { console.error(err); process.exitCode = 1; });
}
