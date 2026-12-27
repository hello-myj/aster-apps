// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';

const assert = require('node:assert/strict');
const { once } = require('node:events');
const test = require('node:test');
const { WebSocket } = require('../server/node_modules/ws');
const { Room, PHASE, PLAYERS } = require('../server/game.cjs');
const { createService, VERSION, ACTION, ERROR } = require('../server/index.cjs');

const { CREATE, JOIN, START, FIRE, LOBBY, CONFIG, READY, BOT, TOOL, REEL, BOMB, REJOIN } = ACTION;
const RULE = { MODE: 0, ROUNDS: 1, TIME: 2, SKILL: 3, PAIRS: 4 };
const [EMPTY, HUMAN, ROBOT, RELIEF, FINISHED] = [0, 1, 2, 3, 4];

// Decode the public wire format independently of the C engine (src/party.h).
// Never write the room's memory or assume it is safe to send all of it.
function decode(data) {
  assert.equal(VERSION, 5);
  assert.deepEqual([...data.subarray(0, 2)], [VERSION, 1]);
  const count = data[22];
  assert.ok(count <= 36);
  assert.equal(data.length, 32 + 44 * PLAYERS + 4 * count + 8);
  assert.match(data.toString('ascii', 6, 10), /^\d{4}$/);
  assert.equal(data[10], 0);
  const seats = Array.from({ length: PLAYERS }, (_, id) => {
    const i = 32 + id * 44;
    return {
      score: data.readUInt32LE(i), roundScore: data.readUInt32LE(i + 4),
      anchor: data.readUInt16LE(i + 8), status: data[i + 18], hook: data[i + 20],
      carried: data[i + 21], bombs: data[i + 24], gear: data[i + 25], choice: data[i + 26],
      ready: data[i + 27], exposed: data[i + 35], steals: data.readUInt16LE(i + 36),
      raid: data[i + 38], raidAge: data[i + 39], reserved: data[i + 40],
      hint: [...data.subarray(i + 41, i + 44)], x: data.readUInt16LE(i + 10), y: data[i + 19]
    };
  });
  for (let i = 0; i < count; ++i) {
    const offset = 208 + 4 * i;
    assert.ok(data.readUInt16LE(offset) < 320);
    assert.ok(data[offset + 2] >= 40 && data[offset + 2] < 240);
    assert.ok(data[offset + 3] <= 14);
  }
  assert.equal(seats[data[2]]?.status, HUMAN);
  assert.equal(seats[data[3]]?.status, HUMAN);
  return {
    you: data[2], host: data[3], phase: data[4], round: data[5],
    code: data.subarray(6, 10), timer: data.readUInt16LE(12), tick: data.readUInt16LE(14),
    mode: data[16], rounds: data[17], duration: data[18], skill: data[19],
    bg: data[20], stage: data[21], count, target: data[23], teams: data[27],
    goal: data.readUInt16LE(28), serial: data.readUInt16LE(30),
    seats, status: seats.map(p => p.status), ticket: data.subarray(-8)
  };
}

function event(emitter, name) {
  return once(emitter, name, { signal: AbortSignal.timeout(4000) });
}

async function network(t, seed) {
  const service = createService({ host: '127.0.0.1', port: 0, seed });
  t.after(() => service.close());
  await event(service.wss, 'listening');
  const url = 'ws://127.0.0.1:' + service.wss.address().port + '/mine';

  async function connect(id) {
    const socket = new WebSocket(url);
    await event(socket, 'open');
    const send = (...command) => socket.send(Buffer.from([VERSION, ...command]));
    async function reject(code, ...command) {
      const received = event(socket, 'message');
      send(...command);
      const [data, binary] = await received;
      assert.ok(binary);
      assert.deepEqual([...data], [VERSION, 2, code]);
    }
    return { socket, id, send, reject };
  }

  let elapsed = 0;
  function step(peers, ticks) {
    // A large logical time step can send a keepalive. Wait for the actual
    // localhost pong before advancing another ten seconds of logical time.
    const pongs = Math.floor(elapsed / 250) !== Math.floor((elapsed + ticks) / 250)
      ? [...service.wss.clients].map(socket => event(socket, 'pong')) : [];
    elapsed += ticks;
    const frame = broadcast(peers, () => service.step(ticks));
    return Promise.all([frame, ...pongs]).then(([state]) => state);
  }
  return { connect, step };
}

async function broadcast(peers, trigger) {
  const pending = peers.map(peer => event(peer.socket, 'message'));
  trigger?.();
  const frames = await Promise.all(pending);
  const tickets = new Set();
  for (const [i, [data, binary]] of frames.entries()) {
    assert.ok(binary);
    const peer = peers[i], view = decode(data);
    peer.revision = view.serial;
    assert.equal(view.you, peer.id, 'each client gets its own seat');
    if (peer.ticket) assert.deepEqual(view.ticket, peer.ticket);
    else peer.ticket = view.ticket;
    tickets.add(view.ticket.toString('hex'));
    // Only byte 2 and the private trailing ticket may differ between peers.
    assert.deepEqual(data.subarray(3, -8), frames[0][0].subarray(3, -8));
  }
  assert.equal(tickets.size, peers.length, 'no two seats share a reconnect ticket');
  return decode(frames[0][0]);
}

const command = (peers, sender, ...args) => {
  if (args.length === 1 && args[0] === READY)
    args.push(1, sender.revision & 255, sender.revision >> 8);
  return broadcast(peers, () => sender.send(...args));
};

async function pair(connect) {
  const host = await connect(0), guest = await connect(1);
  const peers = [host, guest];
  const { code } = await command([host], host, CREATE);
  await command(peers, guest, JOIN, ...code);
  await command(peers, guest, READY);
  return { host, guest, peers, code };
}

test('invalid wire inputs are rejected without occupying a seat or dropping the socket', async t => {
  const { connect } = await network(t);
  const player = await connect(0);
  for (const data of ['not binary', Buffer.from([2, CREATE]), Buffer.from([VERSION])]) {
    const received = event(player.socket, 'message');
    player.socket.send(data);
    assert.deepEqual([...(await received)[0]], [VERSION, 2, ERROR.PROTOCOL]);
  }
  await player.reject(ERROR.PROTOCOL, JOIN, 48, 48, 48);
  await player.reject(ERROR.PROTOCOL, REJOIN, 48, 48, 48, 48);
  await player.reject(ERROR.PROTOCOL, START);
  await player.reject(ERROR.MISSING, JOIN, 48, 48, 48, 48);
  const state = await command([player], player, CREATE);
  assert.deepEqual(state.status, [HUMAN, EMPTY, EMPTY, EMPTY]);
  await player.reject(ERROR.PROTOCOL, CREATE);
  await player.reject(ERROR.PROTOCOL, FIRE, 1, 0);
  await player.reject(ERROR.PROTOCOL, 255);
  await player.reject(ERROR.NEED_TWO, START);
  await player.reject(ERROR.BUSY, BOT, 0);
  await player.reject(ERROR.BUSY, TOOL, 255, 0);
  await player.reject(ERROR.BUSY, CONFIG, 255);
});

test('two live players intercept one moving big gold and only the final owner scores', async t => {
  const { connect, step } = await network(t, 15);
  const { host, guest, peers } = await pair(connect);
  await command(peers, host, START);
  await step(peers, 75 + 55);
  host.send(FIRE, 1, 55, 0);
  await host.reject(ERROR.BUSY, START);
  const grabbed = (await step(peers, 103 - 55)).seats[0];
  assert.equal(grabbed.carried, 4);
  assert.equal(grabbed.reserved, 0);
  const moving = (await step(peers, 2)).seats[0];
  assert.equal(moving.carried, 4);
  assert.ok(moving.x < grabbed.x && moving.y < grabbed.y, 'first network update shows retraction');
  const held = await step(peers, 185 - 105);
  assert.deepEqual(held.seats[1].hint, [1, 1, 1]);
  assert.deepEqual(held.seats.slice(0, 2).map(p => p.carried), [4, 0]);
  assert.equal(held.seats[0].exposed, 1);
  guest.send(FIRE, 1, 185, 0);
  await guest.reject(ERROR.HOST, START);
  const hit = await step(peers, 10);
  assert.equal(hit.seats[1].reserved, 0);
  assert.deepEqual(hit.seats.slice(0, 2).map(p => [p.carried, p.steals, p.raid, p.score]),
    [[0, 0, 2, 0], [4, 1, 1, 0]]);
  assert.equal(hit.seats[1].exposed, 0);
  const paid = await step(peers, 50);
  assert.deepEqual(paid.seats.slice(0, 2).map(p => [p.score, p.roundScore]), [[0, 0], [500, 500]]);
});

test('a boost immediately retires earlier red claw angles even while cargo is still exposed', () => {
  const room = new Room('0030', 15);
  room.join({});
  room.join({});
  assert.equal(room.command(1, READY, 1, 0), 0);
  assert.equal(room.command(0, START), 0);
  room.step(75 + 55);
  assert.equal(room.command(0, FIRE, 1, 55), 0);
  room.step(182 - 55);
  assert.equal(decode(room.snapshot(1)).seats[1].hint[0], 1);
  assert.equal(room.command(0, REEL, 1, 182), 0);
  assert.equal(decode(room.snapshot(1)).seats[1].hint[0], 0);
  room.step(2);
  const state = decode(room.snapshot(1));
  assert.equal(state.seats[0].exposed, 1);
  assert.deepEqual(state.seats[1].hint, [0, 0, 0]);
});

test('ready is idempotent and cannot confirm an unseen ruleset', async t => {
  const { connect } = await network(t);
  const { host, guest, peers } = await pair(connect);
  const initial = guest.revision;
  await command(peers, host, CONFIG, RULE.MODE);
  await guest.reject(ERROR.RULE_CHANGED, READY, 0, initial & 255, initial >> 8);
  await guest.reject(ERROR.RULE_CHANGED, READY, 1, initial & 255, initial >> 8);
  await host.reject(ERROR.NOT_READY, START);
  for (let i = 0; i < 2; ++i)
    assert.equal((await command(peers, guest, READY)).seats[1].ready, 1);
  const cancel = [READY, 0, guest.revision & 255, guest.revision >> 8];
  for (let i = 0; i < 2; ++i)
    assert.equal((await command(peers, guest, ...cancel)).seats[1].ready, 0);
  await host.reject(ERROR.NOT_READY, START);
});

test('host controls, readiness, bot seats and four live team members', async t => {
  const { connect, step } = await network(t);
  const { host, guest, peers, code } = await pair(connect);
  for (const args of [[START], [LOBBY], [CONFIG, RULE.TIME], [BOT, 3]])
    await guest.reject(ERROR.HOST, ...args);

  const send = (...args) => command(peers, host, ...args);
  let state = await send(CONFIG, RULE.TIME);
  assert.equal(state.duration, 55);
  assert.equal(state.seats[1].ready, 0, 'changing rules clears guest readiness');
  await host.reject(ERROR.NOT_READY, START);
  assert.equal((await send(CONFIG, RULE.SKILL)).skill, 2);
  assert.equal((await send(CONFIG, RULE.ROUNDS)).rounds, 5);
  assert.equal((await send(CONFIG, RULE.MODE)).mode, 1);
  state = await send(CONFIG, RULE.MODE);
  assert.equal(state.mode, 2);
  assert.deepEqual(state.status, [HUMAN, HUMAN, ROBOT, ROBOT]);
  const teams = state.teams;
  state = await send(CONFIG, RULE.PAIRS);
  assert.notEqual(state.teams, teams);
  assert.equal(state.teams.toString(2).replaceAll('0', '').length, 2);
  assert.equal((await send(BOT, 2)).status[2], EMPTY);
  await command(peers, guest, READY);
  await host.reject(ERROR.NEED_FOUR, START);
  assert.equal((await send(BOT, 2)).status[2], ROBOT);
  for (const id of [2, 3]) {
    const player = await connect(id);
    peers.push(player);
    state = await command(peers, player, JOIN, ...code);
    assert.equal(state.status[id], HUMAN, 'late join replaces a bot in a full lobby');
    assert.equal(state.seats[id].ready, 0);
    await host.reject(ERROR.NOT_READY, START);
    await command(peers, player, READY);
  }
  assert.deepEqual(state.status, [HUMAN, HUMAN, HUMAN, HUMAN]);
  const spare = await connect(0);
  await spare.reject(ERROR.FULL, JOIN, ...code);
  state = await send(START);
  assert.equal(state.phase, PHASE.COUNTDOWN);
  assert.equal(new Set(state.seats.map(p => p.anchor)).size, 4);
  await spare.reject(ERROR.BUSY, JOIN, ...code);
  await host.reject(ERROR.BUSY, CONFIG, RULE.SKILL);
  await host.reject(ERROR.BUSY, START);

  // All four clients see the same five-round team game on a non-default clock.
  const order = state.teams;
  for (let round = 1; round <= 5; ++round) {
    assert.equal(state.phase, PHASE.COUNTDOWN);
    assert.equal(state.round, round);
    assert.equal(state.teams, order);
    state = await step(peers, state.timer);
    assert.equal(state.phase, PHASE.PLAY);
    assert.equal(state.timer, 55 * 25);
    if (round === 1) {
      state = await step(peers, 300);
      const last = peers[3];
      last.send(FIRE, round, state.tick & 255, state.tick >> 8);
      await last.reject(ERROR.HOST, START);
      state = await step(peers, 2);
      assert.equal(state.seats[3].hook, 1, 'ticks beyond 255 decode as little endian');
    }
    state = await step(peers, state.timer);
    assert.equal(state.phase, PHASE.HAUL);
    state = await step(peers, 1);
    if (round < 5) {
      assert.equal(state.phase, PHASE.BREAK);
      state = await step(peers, state.timer);
    }
  }
  assert.equal(state.phase, PHASE.FINAL);
});

test('three full network rounds, stale tap rejection, equipment, rematch and return to lobby',
  async t => {
    const { connect, step } = await network(t);
    const { host, guest, peers, code } = await pair(connect);
    const send = (...args) => command(peers, host, ...args);
    await command(peers, guest, TOOL, 4, 0);
    let state = await send(START);
    const firstMatch = state.serial;
    const stages = new Set(), anchors = [];
    for (let round = 1; round <= 3; ++round) {
      assert.equal(state.phase, PHASE.COUNTDOWN);
      assert.equal(state.round, round);
      assert.equal(state.timer, 75);
      assert.equal(state.seats[1].gear, 5 - round);
      assert.equal(state.seats[1].bombs, round === 1 ? 3 : 1);
      assert.equal(state.seats[1].choice, 0);
      stages.add(state.stage);
      anchors.push(state.seats[0].anchor);
      state = await step(peers, state.timer);
      assert.equal(state.phase, PHASE.PLAY);
      assert.equal(state.timer, state.duration * 25);
      if (round === 1) {
        state = await step(peers, 16);
        // Gameplay actions are not individually acknowledged. A subsequent
        // ordered host-only request is a barrier before stepping the clock.
        guest.send(FIRE, round, 0, 0);
        guest.send(FIRE, round, 17, 0);
        guest.send(FIRE, round + 1, 16, 0);
        await guest.reject(ERROR.HOST, START);
        state = await step(peers, 2);
        assert.equal(state.seats[1].hook, 0, 'old, future and wrong-round taps ignored');
        guest.send(FIRE, round, state.tick, 0);
        await guest.reject(ERROR.HOST, START);
        state = await step(peers, 2);
        assert.equal(state.seats[1].hook, 1);
        guest.send(BOMB, round, state.tick, 0);
        guest.send(REEL, round, state.tick, 0);
        await guest.reject(ERROR.HOST, START);
        state = await step(peers, 2);
        assert.equal(state.seats[1].hook, 0);
        assert.equal(state.seats[1].bombs, 3, 'no dynamite consumed on an empty hook');
      }
      state = await step(peers, state.timer);
      assert.equal(state.phase, PHASE.HAUL);
      state = await step(peers, 1);
      if (round < 3) {
        assert.equal(state.phase, PHASE.BREAK);
        await guest.reject(ERROR.BUSY, TOOL, 3, round - 1);
        state = await command(peers, guest, TOOL, 4 - round, round);
        assert.equal(state.seats[1].choice, 4 - round);
        state = await step(peers, state.timer);
      }
    }
    assert.equal(stages.size, 3);
    assert.deepEqual(anchors, [80, 240, 80]);
    assert.equal(state.phase, PHASE.FINAL);
    assert.deepEqual(state.code, code);
    state = await send(START);
    assert.equal(state.phase, PHASE.COUNTDOWN);
    assert.equal(state.round, 1);
    assert.notEqual(state.serial, firstMatch);
    assert.deepEqual(state.seats.map(p => p.score), [0, 0, 0, 0]);
    state = await step(peers, 4000);
    assert.equal(state.phase, PHASE.FINAL);
    state = await send(LOBBY);
    assert.equal(state.phase, PHASE.LOBBY);
    assert.equal(state.round, 0);
    assert.equal(state.count, 0);
    assert.equal(state.seats[1].ready, 0);
    await host.reject(ERROR.NOT_READY, START);
    await command(peers, guest, READY);
    assert.equal((await send(START)).phase, PHASE.COUNTDOWN);
  });

test('live tickets survive host transfer, reject impostors, and retire a half-open connection',
  async t => {
    const { connect, step } = await network(t);
    const { host, guest, peers, code } = await pair(connect);
    const returning = await connect(0);
    const rejoin = [REJOIN, ...code, ...host.ticket];
    await returning.reject(ERROR.SEAT_LOST, ...rejoin); // never steal a lobby seat
    await command(peers, host, START);
    await step(peers, 75);
    let state = await broadcast([guest], () => host.socket.close());
    assert.equal(state.host, 1);
    assert.deepEqual(state.status, [RELIEF, HUMAN, EMPTY, EMPTY]);
    state = await step([guest], 400);
    assert.equal(state.phase, PHASE.PLAY);
    const score = state.seats[0].score;
    const invalid = [...rejoin];
    invalid[invalid.length - 1] ^= 1;
    await returning.reject(ERROR.SEAT_LOST, ...invalid);
    state = await command([guest, returning], returning, ...rejoin);
    assert.equal(state.seats[0].score, score, 'the original tally is preserved');
    assert.equal(state.host, 1, 'the acting host remains in control');
    assert.deepEqual(state.status, [HUMAN, HUMAN, EMPTY, EMPTY]);
    await returning.reject(ERROR.HOST, START);

    const replacement = await connect(0);
    const closed = event(returning.socket, 'close');
    const online = [guest, replacement];
    await command(online, replacement, REJOIN, ...code, ...returning.ticket);
    await closed;
    state = await step(online, 2);
    assert.equal(state.status[0], HUMAN, 'closing superseded socket leaves replacement intact');
    state = await step(online, 4000);
    assert.equal(state.phase, PHASE.FINAL);
    const finalScore = state.seats[0].score;
    state = await broadcast([guest], () => replacement.socket.close());
    assert.equal(state.status[0], FINISHED);
    assert.equal(state.seats[0].score, finalScore);
    const finalReturn = await connect(0);
    await command([guest, finalReturn], finalReturn, REJOIN, ...code, ...replacement.ticket);
    await broadcast([guest], () => finalReturn.socket.close());
    state = await command([guest], guest, LOBBY);
    assert.equal(state.status[0], EMPTY);
    const newGuest = await connect(0);
    await command([guest, newGuest], newGuest, JOIN, ...code);
    assert.notDeepEqual(newGuest.ticket, finalReturn.ticket);
    await command([guest, newGuest], newGuest, READY);
    await command([guest, newGuest], guest, START);
    const stale = await connect(0);
    await stale.reject(ERROR.SEAT_LOST, REJOIN, ...code, ...finalReturn.ticket);
  });

test('two simultaneous rooms keep their own rules, snapshots and reconnect tickets', async t => {
  const { connect, step } = await network(t);
  const a = await pair(connect), b = await pair(connect);
  assert.notDeepEqual(a.code, b.code);
  await command(a.peers, a.host, CONFIG, RULE.TIME);
  await command(a.peers, a.guest, READY);
  await command(a.peers, a.host, START);
  await command(b.peers, b.host, START);
  const spare = await connect(0);
  await spare.reject(ERROR.SEAT_LOST, REJOIN, ...a.code, ...b.host.ticket);
  await spare.reject(ERROR.SEAT_LOST, REJOIN, ...b.code, ...a.guest.ticket);
  const [second, first] = await Promise.all([broadcast(b.peers), step(a.peers, 75)]);
  assert.deepEqual(first.code, a.code);
  assert.deepEqual(second.code, b.code);
  assert.equal(first.timer, 55 * 25);
  assert.equal(second.timer, 35 * 25);
});

test('last human gets a finite window to recover a room held by bots', () => {
  const room = new Room('0007', 5), now = 1000;
  assert.equal(room.join({}), 0);
  assert.equal(room.command(0, BOT, 1), 0);
  assert.equal(room.command(0, START), 0);
  const { code, ticket } = decode(room.snapshot(0));
  assert.equal(code.toString(), '0007');
  room.leave(0, now);
  assert.equal(room.vacant(now + 24_999), false);
  assert.equal(room.resume(ticket, {}, now + 24_999), 0);
  assert.equal(room.host, 0);
  room.leave(0, now + 30_000);
  assert.equal(room.vacant(now + 55_000), true);
  assert.equal(room.resume(ticket, {}, now + 55_000), -1);
});

test('shared room module produces varied valid maps, active AI and mode-specific targets', () => {
  const stages = new Set(), backgrounds = new Set();
  for (let seed = 1; seed <= 64; ++seed) {
    const room = new Room('0000', seed);
    room.join({});
    const mode = seed % 4;
    room.command(0, BOT, 1);
    for (let i = 0; i < mode; ++i) room.command(0, CONFIG, RULE.MODE);
    assert.equal(room.command(0, START), 0);
    const current = new Set();
    for (let round = 1; round <= 3; round++) {
      const view = decode(room.snapshot(0));
      assert.equal(view.mode, mode);
      assert.equal(view.round, round);
      assert.ok(view.stage >= 1 && view.stage <= 30);
      assert.ok(view.bg < 5 && view.count > 0);
      if (mode === 1) assert.ok(view.goal > 0);
      if (mode === 3) assert.ok(view.target < view.count);
      else assert.equal(view.target, 255);
      stages.add(view.stage);
      backgrounds.add(view.bg);
      current.add(view.stage);
      room.step(view.timer + view.duration * 25);
      assert.equal(room.phase, PHASE.HAUL);
      for (let i = 0; i < 40 && room.phase === PHASE.HAUL; i++) room.step();
      if (round < 3) {
        assert.equal(room.phase, PHASE.BREAK);
        room.step(decode(room.snapshot(0)).timer);
      }
    }
    assert.equal(room.phase, PHASE.FINAL);
    assert.equal(current.size, 3);
    assert.ok(decode(room.snapshot(0)).seats[1].score > 0);
  }
  assert.equal(backgrounds.size, 5);
  assert.equal(stages.size, 30);
});
