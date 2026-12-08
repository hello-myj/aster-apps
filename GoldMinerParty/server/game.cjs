// SPDX-License-Identifier: GPL-3.0-or-later
'use strict';

const resources = require('./layouts.json');
const PLAYERS = 4;
const ROUNDS = 3;
const TICK_MS = 40;
const ROUND_TICKS = 35_000 / TICK_MS;
const COUNTDOWN_TICKS = 3_000 / TICK_MS;
const BREAK_TICKS = 4_000 / TICK_MS;
const ANCHOR_Y = 30;
// Leave room between the miners for the clock and menu in the top strip.
const ANCHORS = { 2: [80, 240], 3: [54, 113, 240], 4: [45, 113, 194, 262] };
const REST = 14;
const EXTEND_STEP = 4;
const MAX_AIM_AGE = 12;

const PHASE = { LOBBY: 0, COUNTDOWN: 1, PLAY: 2, BREAK: 3, FINAL: 4 };
const HOOK = { AIM: 0, OUT: 1, BACK: 2 };
const POINTS = [50, 100, 250, 500, 11, 20, 100, 600, 50, 2, 602, 20, 7, 2];
const MASSES = [2, 3.5, 5, 7, 5.5, 7, 10, 1.5, 1, 1.5, 1.5, 2, 3, 1];
const ORE = [null, ...resources.sizes.map(([w, h], i) => ({
  w, h, points: POINTS[i], radius: (w + h) / 4, pull: 7.2 / MASSES[i]
}))];

function roomFor(code) {
  return { code, players: Array(PLAYERS).fill(null), host: -1, phase: PHASE.LOBBY,
    timer: 0, tick: 0, round: 0, bg: 0, ores: [], interrupted: false };
}

function seated(room) {
  return room.players.filter(player => player?.online);
}

function addPlayer(room) {
  const id = room.players.findIndex(player => !player);
  if (id < 0) return null;
  const player = { id, online: true, score: 0, roundScore: 0, lastPoints: 0,
    scoreTick: -1000, anchor: 0, x: 0, y: 0, state: HOOK.AIM, ore: null };
  room.players[id] = player;
  if (room.host < 0) room.host = id;
  room.interrupted = false;
  return player;
}

function resetLobby(room, interrupted = false) {
  room.phase = PHASE.LOBBY;
  room.timer = room.round = room.tick = 0;
  room.ores = [];
  room.interrupted = interrupted;
  room.players = room.players.map(player => player?.online ? player : null);
}

function removePlayer(room, player) {
  player.online = false;
  if (player.ore) {
    player.ore.available = true;
    player.ore = null;
  }
  const remaining = seated(room);
  if (room.host === player.id) room.host = remaining[0]?.id ?? -1;
  if (room.phase === PHASE.LOBBY) room.players[player.id] = null;
  else if (room.phase !== PHASE.FINAL && remaining.length < 2) resetLobby(room, true);
}

function makeOres(round, random) {
  return resources.layouts[round - 1].seeds.map(([type, x, y]) => {
    const kind = type + 1;
    const def = ORE[kind];
    const bag = type === 8;
    return { x, y, kind, available: true, points: bag ? (1 + Math.floor(random() * 16)) * 50 : def.points,
      pull: bag ? 7.2 / (1 + Math.floor(random() * 9)) : def.pull,
      cx: x + def.w / 2, cy: y + def.h / 2 };
  });
}

function aimAngle(player, tick, round) {
  const wave = (tick * 2.6 + 75 - (round - 1) * 15) % 300;
  return (wave < 150 ? wave - 75 : 225 - wave) * Math.PI / 180 * player.side;
}

function placeTip(player, angle) {
  player.x = player.anchor + Math.sin(angle) * player.length;
  player.y = ANCHOR_Y + Math.cos(angle) * player.length;
}

function aim(player, tick, round) {
  player.state = HOOK.AIM;
  player.length = REST;
  placeTip(player, aimAngle(player, tick, round));
}

function prepareRound(room, random) {
  room.phase = PHASE.COUNTDOWN;
  room.timer = COUNTDOWN_TICKS;
  room.tick = 0;
  room.bg = resources.layouts[room.round - 1].bg;
  room.ores = makeOres(room.round, random);
  for (const player of room.players) {
    if (!player) continue;
    player.roundScore = player.lastPoints = 0;
    player.scoreTick = -1000;
  }
  const active = seated(room);
  active.forEach((player, seat) => {
    const index = (seat + room.round - 1) % active.length;
    player.anchor = ANCHORS[active.length][index];
    player.side = player.anchor < 160 ? 1 : -1;
    player.ore = null;
    player.idleSince = 0;
    aim(player, 0, room.round);
  });
}

function startMatch(room, random = Math.random) {
  if (![PHASE.LOBBY, PHASE.FINAL].includes(room.phase) || seated(room).length < 2)
    return false;
  room.players = room.players.map(player => player?.online ? player : null);
  for (const player of seated(room)) {
    player.score = 0;
    player.finished = false;
  }
  room.round = 1;
  room.interrupted = false;
  prepareRound(room, random);
  return true;
}

function fire(room, player, round, seenTick) {
  if (room.phase !== PHASE.PLAY || room.round !== round || player.state !== HOOK.AIM ||
      seenTick < player.idleSince || seenTick > room.tick || room.tick - seenTick > MAX_AIM_AGE)
    return false;
  player.angle = aimAngle(player, seenTick, round);
  player.state = HOOK.OUT;
  placeTip(player, player.angle);
  return true;
}

function advanceReturn(room, player) {
  player.length -= player.ore?.pull ?? EXTEND_STEP;
  if (player.length > REST) {
    placeTip(player, player.angle);
    return;
  }
  if (player.ore) {
    player.lastPoints = player.ore.points;
    player.score += player.lastPoints;
    player.roundScore += player.lastPoints;
    player.scoreTick = room.tick;
    player.ore = null;
  }
  player.idleSince = room.tick;
  aim(player, room.tick, room.round);
}

function extensionLimit(player) {
  const dx = Math.sin(player.angle), dy = Math.cos(player.angle);
  const side = dx > 0 ? (318 - player.anchor) / dx : dx < 0 ? (2 - player.anchor) / dx : Infinity;
  return Math.min(side, (237 - ANCHOR_Y) / dy);
}

function advanceHooks(room) {
  const extensions = new Map();
  const hits = [];
  for (const player of seated(room)) {
    if (player.state === HOOK.AIM) {
      aim(player, room.tick, room.round);
    } else if (player.state === HOOK.BACK) {
      advanceReturn(room, player);
    } else {
      const from = player.length;
      const limit = extensionLimit(player);
      const to = Math.min(limit, from + EXTEND_STEP);
      const dx = Math.sin(player.angle), dy = Math.cos(player.angle);
      extensions.set(player, { to, limit });
      for (const ore of room.ores) {
        if (!ore.available) continue;
        const ox = ore.cx - player.anchor, oy = ore.cy - ANCHOR_Y;
        const along = ox * dx + oy * dy, side = ox * dy - oy * dx;
        const radius = ORE[ore.kind].radius + 2;
        if (Math.abs(side) >= radius) continue;
        const chord = Math.sqrt(radius * radius - side * side);
        const at = Math.max(from, along - chord);
        if (at <= to && along + chord >= from) hits.push({ player, ore, at, distance: at - from });
      }
    }
  }

  const priority = player => (player.id + PLAYERS - room.tick % PLAYERS) % PLAYERS;
  hits.sort((a, b) => a.distance - b.distance || priority(a.player) - priority(b.player));
  for (const { player, ore, at } of hits) {
    if (player.state !== HOOK.OUT || !ore.available) continue;
    ore.available = false;
    player.ore = ore;
    player.state = HOOK.BACK;
    player.length = at;
    placeTip(player, player.angle);
  }
  for (const [player, { to, limit }] of extensions) {
    if (player.state !== HOOK.OUT) continue;
    player.length = to;
    placeTip(player, player.angle);
    if (to === limit) player.state = HOOK.BACK;
  }
}

function advance(room, random = Math.random) {
  if (room.phase === PHASE.PLAY) {
    ++room.tick;
    advanceHooks(room);
    if (--room.timer !== 0) return;
    if (room.round < ROUNDS) {
      room.phase = PHASE.BREAK;
      room.timer = BREAK_TICKS;
    } else {
      room.phase = PHASE.FINAL;
      for (const player of seated(room)) player.finished = true;
    }
  } else if (room.phase === PHASE.COUNTDOWN && --room.timer === 0) {
    room.phase = PHASE.PLAY;
    room.timer = ROUND_TICKS;
  } else if (room.phase === PHASE.BREAK && --room.timer === 0) {
    ++room.round;
    prepareRound(room, random);
  }
}

module.exports = { PLAYERS, ROUNDS, TICK_MS, ANCHOR_Y, PHASE, HOOK, ORE, roomFor, seated,
  addPlayer, removePlayer, resetLobby, startMatch, fire, advance };
