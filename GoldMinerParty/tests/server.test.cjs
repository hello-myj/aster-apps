// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';

const assert = require('node:assert/strict');
const { once } = require('node:events');
const test = require('node:test');
const { WebSocket } = require('../server/node_modules/ws');
const game = require('../server/game.cjs');
const { createService, snapshot, VERSION, ACTION, ERROR } = require('../server/index.cjs');

function advanceTo(room, phase) {
  for (let i = 0; room.phase !== phase && i < 1000; i++) game.advance(room);
  assert.equal(room.phase, phase);
}

test('two hooks compete for a single ore and only a completed return scores', () => {
  const room = game.roomFor('0000');
  const left = game.addPlayer(room), right = game.addPlayer(room);
  game.startMatch(room);
  advanceTo(room, game.PHASE.PLAY);
  room.ores = [{ cx: 160, cy: 130, kind: 8, points: 600, pull: 4.8, available: true }];
  const angle = Math.atan2(80, 130 - game.ANCHOR_Y);
  for (const [player, direction] of [[left, angle], [right, -angle]]) {
    assert.equal(game.fire(room, player, room.round, room.tick), true);
    player.angle = direction;
  }
  for (let i = 0; i < 32; i++) game.advance(room);
  const winners = [left, right].filter(player => player.ore);
  assert.equal(winners.length, 1);
  assert.equal(left.score + right.score, 0);
  assert.equal(room.ores[0].available, false);
  for (let i = 0; i < 45; i++) game.advance(room);
  assert.equal(winners[0].score, 600);
  assert.equal(left.score + right.score, 600);
});

test('three rounds, rotated seats, stale aim rejection and rematch', () => {
  const room = game.roomFor('0042');
  const a = game.addPlayer(room);
  assert.equal(game.startMatch(room), false);
  const b = game.addPlayer(room);
  game.addPlayer(room);
  assert.equal(game.startMatch(room), true);
  const anchors = [];
  for (let n = 1; n <= 3; n++) {
    assert.equal(room.round, n);
    anchors.push(a.anchor);
    assert.equal(game.fire(room, a, n, 0), false);
    advanceTo(room, game.PHASE.PLAY);
    const before = room.timer;
    for (let i = 0; i < 15; i++) game.advance(room);
    assert.equal(before - room.timer, 15);
    assert.equal(game.fire(room, a, n, 0), false);
    assert.equal(game.fire(room, a, n, room.tick + 1), false);
    assert.equal(game.fire(room, a, n - 1, room.tick), false);
    assert.equal(game.fire(room, a, n, room.tick), true);
    assert.equal(game.fire(room, a, n, room.tick), false);
    if (n < 3) advanceTo(room, game.PHASE.COUNTDOWN);
    else advanceTo(room, game.PHASE.FINAL);
  }
  assert.equal(new Set(anchors).size, 3);
  game.removePlayer(room, b);
  assert.equal(snapshot(room, a.id)[15 + 15 * b.id], 3, 'Keep finished players in the ranking');
  a.score = 42;
  assert.equal(game.startMatch(room), true);
  assert.equal(a.score, 0);
  assert.equal(a.finished, false);
  assert.equal(room.round, 1);
});

test('dropping a player restores their carried ore and transfers the host', () => {
  const room = game.roomFor('0042');
  const a = game.addPlayer(room), b = game.addPlayer(room), c = game.addPlayer(room);
  game.startMatch(room);
  a.ore = room.ores[0];
  a.ore.available = false;
  game.removePlayer(room, a);
  assert.equal(room.host, b.id);
  assert.equal(room.ores[0].available, true);
  assert.equal(room.phase, game.PHASE.COUNTDOWN);
  game.removePlayer(room, c);
  assert.equal(room.phase, game.PHASE.LOBBY);
  assert.equal(room.interrupted, true);
  assert.equal(game.seated(room).length, 1);
});

test('live server handles four-seat capacity, host-only start and disconnects', { timeout: 8000 },
  async t => {
    const service = createService({ port: 0 });
    t.after(() => service.close());
    await once(service.wss, 'listening');
    const port = service.wss.address().port;
    async function client() {
      const socket = new WebSocket('ws://127.0.0.1:' + port + '/mine');
      const messages = [];
      socket.on('message', data => messages.push(data));
      await once(socket, 'open');
      return { socket, messages, send: (action, suffix = []) =>
        socket.send(Buffer.from([VERSION, action, ...suffix])) };
    }
    async function find(client, predicate) {
      for (let i = 0; i < 120; i++) {
        const at = client.messages.findIndex(predicate);
        if (at >= 0) return client.messages.splice(0, at + 1).at(-1);
        await new Promise(resolve => setTimeout(resolve, 10));
      }
      assert.fail('Expected server message');
    }
    const seats = (msg, count) =>
      msg[1] === 1 && [15, 30, 45, 60].filter(at => msg[at] === 1).length === count;
    const error = (msg, code) => msg[1] === 2 && msg[2] === code;
    const host = await client();
    host.send(ACTION.CREATE);
    const initial = await find(host, data => seats(data, 1));
    const code = initial.subarray(6, 10);
    host.send(ACTION.START);
    await find(host, data => error(data, ERROR.NEED_TWO));
    const guest = await client();
    guest.send(ACTION.JOIN, [...code].map(x => x === 48 ? 49 : 48));
    await find(guest, data => error(data, ERROR.MISSING));
    guest.send(ACTION.JOIN, code);
    await find(guest, data => seats(data, 2));
    guest.send(ACTION.START);
    await find(guest, data => error(data, ERROR.HOST));
    const third = await client(), fourth = await client(), spare = await client();
    third.send(ACTION.JOIN, code);
    fourth.send(ACTION.JOIN, code);
    await find(host, data => seats(data, 4));
    spare.send(ACTION.JOIN, code);
    await find(spare, data => error(data, ERROR.FULL));
    host.send(ACTION.START);
    await find(guest, data => seats(data, 4) && data[4] === game.PHASE.COUNTDOWN);
    spare.send(ACTION.JOIN, code);
    await find(spare, data => error(data, ERROR.BUSY));
    third.socket.close();
    fourth.socket.close();
    await find(guest, data => seats(data, 2));
    host.socket.close();
    await find(guest, data => seats(data, 1) && data[2] === data[3] && (data[14] & 1) === 1);
    spare.send(ACTION.JOIN, code);
    await find(spare, data => seats(data, 2));
    guest.send(ACTION.START);
    await find(spare, data => seats(data, 2) && data[4] === game.PHASE.COUNTDOWN);
  });
