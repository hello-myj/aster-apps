// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';

const { randomInt } = require('node:crypto');
const { networkInterfaces } = require('node:os');
const { WebSocket, WebSocketServer } = require('ws');
const game = require('./game.cjs');

const VERSION = 2;
const ACTION = { CREATE: 1, JOIN: 2, START: 3, FIRE: 4, LOBBY: 5 };
const ERROR = { PROTOCOL: 1, MISSING: 2, FULL: 3, BUSY: 4, HOST: 5, NEED_TWO: 6, LIMIT: 7 };
const HEADER = 15;
const SEAT_SIZE = 15;
const MAX_ROOMS = 32;
const MAX_CLIENTS = 128;

function snapshot(room, you) {
  const ores = room.ores.filter(ore => ore.available);
  const data = Buffer.alloc(HEADER + game.PLAYERS * SEAT_SIZE + 1 + ores.length * 4);
  data.set([VERSION, 1, you, room.host, room.phase, room.round]);
  data.write(room.code, 6, 4, 'ascii');
  data.writeUInt16LE(room.timer, 10);
  data.writeUInt16LE(room.tick, 12);
  data[14] = Number(room.interrupted) | (room.bg << 4);
  let offset = HEADER;
  for (const player of room.players) {
    if (player) {
      data[offset] = player.online ? 1 : room.phase === game.PHASE.FINAL && player.finished ? 3 : 2;
      if (room.phase !== game.PHASE.LOBBY) {
        data.writeUInt16LE(player.anchor, offset + 1);
        data.writeUInt16LE(Math.round(player.x), offset + 3);
        data.set([Math.round(player.y), player.state, player.ore?.kind ?? 0], offset + 5);
        data.writeUInt16LE(player.score, offset + 8);
        data.writeUInt16LE(player.roundScore, offset + 10);
        data.writeUInt16LE(player.lastPoints, offset + 12);
        data[offset + 14] = Math.max(0, Math.min(255, room.tick - player.scoreTick));
      }
    }
    offset += SEAT_SIZE;
  }
  data[offset++] = ores.length;
  for (const ore of ores) {
    data.writeUInt16LE(ore.x, offset);
    data.set([ore.y, ore.kind], offset + 2);
    offset += 4;
  }
  return data;
}

function send(socket, data) {
  if (socket.readyState === WebSocket.OPEN && socket.bufferedAmount < 2048)
    socket.send(data);
}

function createService({ host = '127.0.0.1', port = 17881 } = {}) {
  const wss = new WebSocketServer({ host, port, path: '/mine', maxPayload: 16,
    perMessageDeflate: false });
  const rooms = new Map();
  const clients = new Map();
  let frames = 0;

  function publish(room) {
    for (const player of game.seated(room))
      send(player.socket, snapshot(room, player.id));
  }

  function error(socket, code) {
    send(socket, Buffer.from([VERSION, 2, code]));
  }

  function enter(client, room) {
    const player = game.addPlayer(room);
    if (!player) return error(client.socket, ERROR.FULL);
    client.room = room;
    client.player = player;
    player.socket = client.socket;
    publish(room);
  }

  function handle(client, data, binary) {
    const { socket, room, player } = client;
    if (!binary || data.length < 2 || data[0] !== VERSION)
      return error(socket, ERROR.PROTOCOL);
    const action = data[1];
    if (!room && action === ACTION.CREATE && data.length === 2) {
      if (rooms.size >= MAX_ROOMS) return error(socket, ERROR.LIMIT);
      let code;
      do { code = String(randomInt(10_000)).padStart(4, '0'); } while (rooms.has(code));
      const next = game.roomFor(code);
      rooms.set(code, next);
      enter(client, next);
    } else if (!room && action === ACTION.JOIN && data.length === 6) {
      const next = rooms.get(data.toString('latin1', 2));
      if (!next) return error(socket, ERROR.MISSING);
      if (next.phase !== game.PHASE.LOBBY) return error(socket, ERROR.BUSY);
      enter(client, next);
    } else if (room && action === ACTION.FIRE && data.length === 5) {
      game.fire(room, player, data[2], data.readUInt16LE(3));
    } else if (room && data.length === 2 && [ACTION.START, ACTION.LOBBY].includes(action)) {
      if (room.host !== player.id) return error(socket, ERROR.HOST);
      if (action === ACTION.LOBBY && room.phase === game.PHASE.FINAL)
        game.resetLobby(room);
      else if (action === ACTION.START && [game.PHASE.LOBBY, game.PHASE.FINAL].includes(room.phase)) {
        if (!game.startMatch(room)) return error(socket, ERROR.NEED_TWO);
      } else {
        return error(socket, ERROR.BUSY);
      }
      publish(room);
    } else {
      error(socket, ERROR.PROTOCOL);
    }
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
      if (!client.room) return;
      game.removePlayer(client.room, client.player);
      if (client.room.host < 0) rooms.delete(client.room.code);
      else publish(client.room);
    });
  });

  function step(ticks = 1) {
    const previous = frames;
    frames += ticks;
    for (const room of rooms.values()) {
      const phase = room.phase;
      for (let i = 0; i < ticks; i++) game.advance(room);
      if (room.phase !== phase || Math.floor(previous / 2) !== Math.floor(frames / 2))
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
  const clock = setInterval(step, game.TICK_MS);
  wss.once('error', error => {
    clearInterval(clock);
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
    clearInterval(clock);
    void close();
  }
  process.once('SIGINT', stop);
  process.once('SIGTERM', stop);
}

module.exports = { createService, snapshot, VERSION, ACTION, ERROR };
