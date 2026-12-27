// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';
const assert = require('node:assert/strict');
const { setTimeout: pause } = require('node:timers/promises');
const { runClient, simulator, waitFor, join } = require('./sim-lib.cjs');

// Only the test child sees a synthetic network interface. Keep real UDP sockets,
// kernel-assigned ports and the simulator's ordinary queue and I/O limits.
function loopback() {
  const address = '127.0.0.1';
  require('node:os').networkInterfaces = () => ({ lo: [{ family: 'IPv4', address, internal: true }] });
  const dgram = require('node:dgram');
  const create = dgram.createSocket;
  const JOIN = 1, STATE = 5, HEADER = 20;
  let open = 0, latest = {}, blocked = false;
  dgram.createSocket = (...args) => {
    const socket = create(...args);
    const bind = socket.bind.bind(socket), send = socket.send.bind(socket);
    const stats = latest = { joins: 0, duplicates: 0, hooks: 0, snapshots: 0 };
    open++;
    socket.on('close', () => open--);
    socket.bind = port => bind(port, address);
    socket.send = (data, port, ip, callback) => {
      assert.equal(ip, address);
      if (blocked) {
        setImmediate(() => callback(null));
        return;
      }
      // Duplicate the actual initial request from the same socket. Both copies
      // must use one seat even if the transport receives them on separate ticks.
      if (data[3] === JOIN && !stats.duplicates) {
        send(data, port, ip);
        stats.duplicates++;
      }
      return send(data, port, ip, callback);
    };
    socket.on('message', (data, peer) => {
      assert.equal(peer.address, address);
      assert.ok(data.length >= HEADER && data.length <= 1200);
      assert.equal(data.toString('ascii', 0, 2), 'GM');
      assert.equal(data[2], 1);
      if (data[3] === JOIN) stats.joins++;
      if (data[3] !== STATE) return;
      // Inspect the public v5 snapshot only; never log private header values.
      const state = data.subarray(HEADER);
      assert.equal(state.length, 208 + 4 * state[22]);
      assert.equal(state[0], 5);
      stats.snapshots++;
      stats.seat = state[2];
      stats.rounds = state[17];
      stats.seconds = state[18];
      if (state[4] === 2) {
        for (let seat = 0; seat < 4; seat++)
          if (state[32 + 44 * seat + 20]) stats.hooks |= 1 << seat;
      }
    });
    return socket;
  };
  return (host, options) => {
    if (typeof options.blocked === 'boolean') blocked = options.blocked;
    assert.equal(host.ws.slots.size, 0, 'Direct mode may not open a WebSocket');
    return { ...latest, open, slots: host.network.slots.size };
  };
}

async function createRoom(c) {
  const mark = c.logs.length;
  await c.tap(64, 153);
  const code = await waitFor(() => c.logs.slice(mark).join('\n')
    .match(/MineParty direct code=(\d{8})\b/)?.[1], c.prefix + ' eight-digit code');
  assert.match(code, /^001\d{5}$/, 'Loopback address must retain its leading zeroes');
  await waitFor(() => c.logs.slice(mark).some(s => s.includes('phase=0 round=0 seat=0')),
    c.prefix + ' fresh host seat');
  assert.equal((await c.inspect()).open, 1);
  return code;
}

async function closed(c) {
  await waitFor(async () => {
    const state = await c.inspect();
    return state.open === 0 && state.slots === 0;
  }, c.prefix + ' released its UDP port and simulator handle', 9000);
}

async function lobby(host, guests, four) {
  const code = await createRoom(host);
  await Promise.all(guests.map(c => join(c, code)));
  const group = [host, ...guests];
  await waitFor(() => group.every(c => c.last().includes('host=0 count=' + group.length)),
    'all devices agree on room size');
  await waitFor(async () => (await host.inspect()).joins >= 2 * guests.length,
    'host received duplicate joins');
  const states = await Promise.all(guests.map(c => c.inspect()));
  assert.ok(states.every(s => s.duplicates === 1 && s.snapshots > 0 && s.open === 1));
  assert.deepEqual(states.map(s => s.seat).sort(), guests.map((_, i) => i + 1));
  if (!four) {
    // Lose traffic in both directions until the host frees the guest's
    // lobby seat. The guest must rejoin without a second manual code entry.
    await Promise.all(group.map(c => c.inspect({ blocked: true })));
    await waitFor(() => host.last().includes('host=0 count=1'), 'missing guest removed', 7500);
    const previousJoins = (await host.inspect()).joins;
    await Promise.all(group.map(c => c.inspect({ blocked: false })));
    await waitFor(async () => (await host.inspect()).joins > previousJoins &&
      host.last().includes('host=0 count=2'), 'guest rejoined the same lobby');
    // Use the room controls to choose one 25-second round. Let the authoritative
    // game clock run in real time, including countdown and any final haul.
    for (const x of [120, 120, 180, 180]) await host.tap(x, 139);
    await waitFor(async () => {
      const state = await guests[0].inspect();
      return state.rounds === 1 && state.seconds === 25;
    }, 'guest received round settings');
    // Observe the guest applying a later rule change before it taps Ready.
    // A packet seen by the OS may still be in the simulator's receive queue.
    await host.tap(41, 139);
    await waitFor(() => group.every(c => c.last().includes('mode=1')), 'shared goal applied');
  }
  await Promise.all(guests.map(c => c.tap(160, 208)));
  await waitFor(() => guests.every(c => c.last().includes('ready=1')), 'guests ready');
  await Promise.all(group.map(c => c.shot(four ? 'four-lobby' : 'lobby')));
  const marks = group.map(c => c.logs.length);
  const reached = phase => group.every((c, i) =>
    c.logs.slice(marks[i]).some(s => s.includes('phase=' + phase + ' round=1')));
  await host.tap(160, 208);
  await waitFor(() => reached(1), 'all players in countdown');
  await waitFor(() => reached(2), 'all players in mine', 9500);
  await pause(350);
  await Promise.all(group.map(c => c.tap(147, 147)));
  await waitFor(async () => {
    const received = await Promise.all(guests.map(c => c.inspect()));
    return received.every(s => s.hooks === (1 << group.length) - 1);
  }, 'host and guest hooks moved in authoritative snapshots');
  await Promise.all(group.map(c => c.shot(four ? 'four-mine' : 'mine')));
  if (!four) {
    await waitFor(() => reached(4), 'both devices completed one round', 45000);
    await Promise.all(group.map(c => c.shot('final')));
  }
}

async function run() {
  const members = [];
  async function add(target, label) {
    const c = await simulator(target, label);
    members.push(c);
    await c.tap(70, 184);
    await c.shot('network');
    return c;
  }
  try {
    const a = await add('riscv', 'riscv-direct');
    const b = await add('xtensa', 'xtensa-direct');
    // Exercise default direct hosting and the explicit mode selector.
    await b.tap(230, 83);
    await b.tap(80, 83);
    await lobby(a, [b], false);
    await b.tap(284, 18);
    await closed(b);
    await a.tap(284, 18);
    await closed(a);
    console.log('P4C5 hosted, S3 joined. Both devices played a full round and released their ports.');

    const c = await add('xtensa', 'xtensa-direct-3');
    const d = await add('riscv', 'riscv-direct-4');
    await lobby(b, [a, c, d], true);
    await b.tap(160, 20);
    await b.shot('host-menu');
    await b.tap(73, 161);
    await Promise.all(members.map(closed));
    console.log('S3 hosted four clients. Duplicate joins, controls and host dissolution passed.');

    for (const host of [a, b]) {
      await createRoom(host);
      await host.tap(284, 18);
      await closed(host);
    }
    console.log('Both previous hosts could recreate and dissolve a fresh room without restarting.');
  } catch (error) {
    console.error(members.map(c => [c.prefix, c.logs.filter(s => /MineParty (phase|host)=/.test(s)).slice(-6)]));
    throw error;
  } finally {
    const results = await Promise.allSettled(members.map(c => c.stop()));
    for (const r of results) if (r.status === 'rejected') {
      console.error(r.reason);
      process.exitCode = 1;
    }
  }
}

if (process.argv[2] === 'client') runClient(loopback());
else run().catch(err => { console.error(err); process.exitCode = 1; });
