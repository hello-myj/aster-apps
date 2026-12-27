// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';

const { randomInt } = require('node:crypto');
const { networkInterfaces } = require('node:os');
const { WebSocket, WebSocketServer } = require('ws');
const game = require('./game.cjs');

const { VERSION, ACTION, ERROR, PHASE, Room, TICK_MS } = game;
const MAX_ROOMS = 32, MAX_CLIENTS = 128;
const MAX_CATCHUP_TICKS = 5;
const commands = new Map([
  [ACTION.START, 2], [ACTION.LOBBY, 2], [ACTION.CONFIG, 3], [ACTION.READY, 5],
  [ACTION.BOT, 3], [ACTION.TOOL, 4], [ACTION.FIRE, 5], [ACTION.REEL, 5], [ACTION.BOMB, 5]
]);

function send(socket, data) {
  if (socket.readyState === WebSocket.OPEN && socket.bufferedAmount < 2048)
    socket.send(data);
}

// Keep deadlines on the original 25 Hz timeline. On Windows a 40 ms interval
// often wakes after 46 ms, so advancing just once per wake would slow matches.
function startClock(step, { now = () => performance.now(), schedule = setTimeout,
                           cancel = clearTimeout } = {}) {
  let deadline = now() + TICK_MS;
  let timer = schedule(wake, TICK_MS);

  function wake() {
    if (timer === null) return;
    const late = now() - deadline;
    if (late >= 0) {
      const ticks = 1 + Math.floor(late / TICK_MS);
      // Discard excess debt after suspend instead of fast-forwarding a match.
      deadline += ticks * TICK_MS;
      step(Math.min(ticks, MAX_CATCHUP_TICKS));
    }
    if (timer !== null) timer = schedule(wake, Math.max(1, Math.ceil(deadline - now())));
  }

  return () => {
    if (timer !== null) cancel(timer);
    timer = null;
  };
}

function createService({ host = '127.0.0.1', port = 17881, seed } = {}) {
  const wss = new WebSocketServer({ host, port, path: '/mine', maxPayload: 16,
    perMessageDeflate: false });
  const rooms = new Map();
  const clients = new Map();
  let frames = 0;

  function publish(room) {
    room.sockets.forEach((socket, id) => {
      if (socket) send(socket, room.snapshot(id));
    });
  }

  function error(socket, code) {
    send(socket, Buffer.from([VERSION, 2, code]));
  }

  function enter(client, room, ticket) {
    const id = ticket ? room.resume(ticket, client.socket, Date.now()) : room.join(client.socket);
    if (id < 0) return error(client.socket, ticket ? ERROR.SEAT_LOST : ERROR.FULL);
    client.room = room;
    client.id = id;
    publish(room);
  }

  function handle(client, data, binary) {
    const { socket, room, id } = client;
    if (!binary || data.length < 2 || data[0] !== VERSION)
      return error(socket, ERROR.PROTOCOL);
    const action = data[1];
    if (!room && action === ACTION.CREATE && data.length === 2) {
      if (rooms.size >= MAX_ROOMS) return error(socket, ERROR.LIMIT);
      let code;
      do { code = String(randomInt(10_000)).padStart(4, '0'); } while (rooms.has(code));
      const next = new Room(code, seed);
      rooms.set(code, next);
      return enter(client, next);
    }
    if (!room && ((action === ACTION.JOIN && data.length === 6) ||
                  (action === ACTION.REJOIN && data.length === 14))) {
      const next = rooms.get(data.toString('latin1', 2, 6));
      if (!next) return error(socket, ERROR.MISSING);
      if (action === ACTION.REJOIN) return enter(client, next, data.subarray(6));
      if (next.phase !== PHASE.LOBBY) return error(socket, ERROR.BUSY);
      return enter(client, next);
    }
    if (!room || room.sockets[id] !== socket || data.length !== commands.get(action))
      return error(socket, ERROR.PROTOCOL);
    const seen = data.length === 5 ? data.readUInt16LE(3) : data[3];
    const result = room.command(id, action, data[2], seen);
    // A stale tap has no effect. Avoid popping up a dialog over the mine.
    if (action === ACTION.FIRE || action === ACTION.REEL || action === ACTION.BOMB) return;
    if (result) return error(socket, result);
    publish(room);
  }

  wss.on('connection', socket => {
    socket.on('error', () => socket.terminate());
    if (clients.size >= MAX_CLIENTS) {
      error(socket, ERROR.LIMIT);
      socket.close(1013);
      return;
    }
    const client = { socket, alive: true, joinedAt: Date.now(), window: 0, messages: 0 };
    clients.set(socket, client);
    socket.on('pong', () => { client.alive = true; });
    socket.on('message', (data, binary) => {
      const now = Date.now();
      if (now - client.window >= 1000) {
        client.window = now;
        client.messages = 0;
      }
      if (++client.messages > 32) socket.close(1008);
      else handle(client, data, binary);
    });
    socket.on('close', () => {
      clients.delete(socket);
      const { room, id } = client;
      if (!room || room.sockets[id] !== socket) return;
      room.leave(id, Date.now());
      if (room.vacant(Date.now())) rooms.delete(room.code);
      else publish(room);
    });
  });

  function step(ticks = 1) {
    const previous = frames;
    frames += ticks;
    const now = Date.now();
    for (const room of rooms.values()) {
      if (room.vacant(now)) {
        rooms.delete(room.code);
        continue;
      }
      const phase = room.phase;
      room.step(ticks);
      const cadence = phase === PHASE.LOBBY || phase === PHASE.FINAL ? 25 : 2;
      if (room.phase !== phase || Math.floor(previous / cadence) !== Math.floor(frames / cadence))
        publish(room);
    }
    if (Math.floor(previous / 250) === Math.floor(frames / 250)) return;
    for (const client of clients.values()) {
      if (!client.alive || (!client.room && Date.now() - client.joinedAt > 30_000)) {
        client.socket.terminate();
      } else if (client.socket.readyState === WebSocket.OPEN) {
        client.alive = false;
        client.socket.ping();
      }
    }
  }

  function close() {
    for (const socket of wss.clients) socket.terminate();
    return new Promise(resolve => wss.close(resolve));
  }

  return { wss, step, close };
}

if (require.main === module) {
  const host = process.env.MINEPARTY_HOST || '0.0.0.0';
  const port = Number(process.env.MINEPARTY_PORT || 17881);
  if (!Number.isInteger(port) || port < 1 || port > 65535) {
    console.error('MINEPARTY_PORT must be between 1 and 65535');
    process.exit(1);
  }
  const { wss, step, close } = createService({ host, port });
  const stopClock = startClock(step);
  wss.once('error', error => {
    stopClock();
    console.error(error.message);
    process.exitCode = 1;
  });
  wss.once('listening', () => {
    console.log('Mine Party listening on TCP ' + port);
    const addresses = Object.values(networkInterfaces()).flat()
      .filter(row => row.family === 'IPv4' && !row.internal).map(row => row.address);
    for (const address of host === '0.0.0.0' ? ['127.0.0.1', ...addresses] : [host])
      console.log('Enter in the app: ' + address + (port === 17881 ? '' : ':' + port));
  });
  function stop() {
    stopClock();
    void close();
  }
  process.once('SIGINT', stop);
  process.once('SIGTERM', stop);
}

module.exports = { createService, startClock, VERSION, ACTION, ERROR };
