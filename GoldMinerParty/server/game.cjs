// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';

// The small freestanding module is built from the same C rules as the app.
// It has no WASI imports and one fixed 64 KiB memory page per room.
const { readFileSync } = require('node:fs');
const { join } = require('node:path');
const { randomInt, randomBytes } = require('node:crypto');
const moduleData = new WebAssembly.Module(readFileSync(join(__dirname, 'party.wasm')));
const PLAYERS = 4, TICK_MS = 40, VERSION = 5, TICKET = 8;
const PHASE = { LOBBY: 0, COUNTDOWN: 1, PLAY: 2, BREAK: 3, FINAL: 4, HAUL: 5 };
const ACTION = { CREATE: 1, JOIN: 2, START: 3, FIRE: 4, LOBBY: 5, CONFIG: 6,
  READY: 7, BOT: 8, TOOL: 9, REEL: 10, BOMB: 11, REJOIN: 12 };
const ERROR = { PROTOCOL: 1, MISSING: 2, FULL: 3, BUSY: 4, HOST: 5, NEED_TWO: 6,
  LIMIT: 7, NOT_READY: 8, NEED_FOUR: 9, SEAT_LOST: 10, RULE_CHANGED: 11 };

class Room {
  constructor(code, seed = randomInt(0x100000000)) {
    this.code = code;
    this.engine = new WebAssembly.Instance(moduleData).exports;
    const base = this.engine.init(Number(code), seed);
    this.data = Buffer.from(this.engine.memory.buffer, base, 352);
    if (this.data[0] !== VERSION || this.engine.size() !== 208) throw Error('Room version mismatch');
    this.sockets = Array(PLAYERS).fill(null);
    this.tickets = Array(PLAYERS).fill(null);
    this.expiry = Array(PLAYERS).fill(0);
  }

  get host() { return this.data[3]; }
  get phase() { return this.data[4]; }
  get round() { return this.data[5]; }

  join(socket) {
    const id = this.engine.join();
    if (id === -1) return -1;
    this.sockets[id] = socket;
    this.tickets[id] = randomBytes(TICKET);
    this.expiry[id] = 0;
    return id;
  }

  resume(ticket, socket, now) {
    const id = this.tickets.findIndex(value => value?.equals(ticket));
    if (id < 0 || this.phase === PHASE.LOBBY) return -1;
    const old = this.sockets[id];
    if (!old && (now >= this.expiry[id] || !this.engine.resume(id))) return -1;
    this.sockets[id] = socket;
    this.expiry[id] = 0;
    // A Wi-Fi reconnect can beat the timeout of the old TCP connection.
    // Its close handler must not remove the newly attached client.
    if (old) old.terminate();
    return id;
  }

  leave(id, now) {
    this.sockets[id] = null;
    this.engine.leave(id);
    if (this.phase === PHASE.LOBBY) this.tickets[id] = null;
    else this.expiry[id] = now + 25_000;
  }

  vacant(now) {
    return !this.sockets.some(Boolean) &&
      (this.phase === PHASE.LOBBY || !this.expiry.some(time => time > now));
  }

  command(id, action, arg = 0, seen = 0) {
    const result = this.engine.command(id, action, arg, seen);
    if (!result && (action === ACTION.LOBBY || action === ACTION.START)) {
      for (let i = 0; i < PLAYERS; ++i) {
        if (!this.sockets[i]) {
          this.tickets[i] = null;
          this.expiry[i] = 0;
        }
      }
    }
    return result;
  }

  step(ticks = 1) {
    if (this.phase === PHASE.LOBBY || this.phase === PHASE.FINAL) return;
    for (let i = 0; i < ticks; ++i) this.engine.tick();
  }

  snapshot(id) {
    const length = this.engine.size();
    const out = Buffer.alloc(length + TICKET);
    this.data.copy(out, 0, 0, length);
    out[2] = id;
    this.tickets[id].copy(out, length);
    return out;
  }
}

module.exports = { Room, PHASE, PLAYERS, TICK_MS, VERSION, ACTION, ERROR };
