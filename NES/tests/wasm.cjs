// Exercise the actual SDK-built WASM offline. Only Aster's ABI boundary is mocked.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const workspace = path.resolve(process.argv[2] || path.join(__dirname, '..', '..', 'build', 'nes'));
const wasm = path.join('build', 'riscv', 'aster.nes', 'app.wasm');
function hash(view) {
  let h = 2166136261;
  for (const b of view) h = Math.imul(h ^ b, 16777619);
  return h >>> 0;
}

// A tiny independently constructed external test ROM, looping on JMP $8000.
const valid = Buffer.alloc(16400);
valid.set([78, 69, 83, 26, 1]);
valid.set([76, 0, 128], 16);
valid.writeUInt16LE(0x8000, valid.length - 4);
const illegal = Buffer.from(valid);
illegal[16] = 2;
const files = new Map([
  ['not-a-rom.txt', null], ['../escape.nes', null], ['short.nes', valid.subarray(0, 8)],
  ['mapper.nes', Buffer.from([...valid.subarray(0, 6), 16, ...valid.subarray(7)])],
  ['bad-code.nes', illegal], ['oversize.nes', Buffer.alloc(41489)], ['blank.nes', Buffer.alloc(16)],
  ['user.NES', valid], ['本地测试.nes', valid],
]);

function runtime(root, handoff) {
  let mem, canvas, event, tick = 0, cursor, disk, offset, stream = false;
  const viewport = Buffer.alloc(256 * 240 * 2);
  // The P4 direct flush path does not update the acquired backing buffer.
  const display = Buffer.alloc(480 * 960);
  let frozen;
  const state = { logs: [], exits: [], opens: [], closes: 0, dirs: 0, audio: [], writes: [],
                  maxBytes: 4096, replies: [-15, 100],
                  flushes: 0, presents: 0, padFlushes: 0, busy: false, stalled: false };
  const put = (p, ...data) => data.forEach((d, i) => mem.writeUInt32LE(d, p + 4 * i));
  const u32 = p => mem.readUInt32LE(p);
  const str = (p, n) => mem.toString('utf8', p, p + n);
  const viewportCopy = (p, stride) => {
    for (let i = 0; i < 240; i++)
      mem.copy(viewport, i * 512, p + i * stride, p + i * stride + 512);
    state.hash = hash(viewport);
  };
  function aster_sys_call(route, a, b, c, d) {
    switch (route) {
      case 0x10101: assert.equal(u32(b), 2); put(d, 1, 0, 62, state.maxBytes); return 0;
      case 0x10102: return tick;
      case 0x10103: state.logs.push(str(b, c)); return 0;
      case 0x10104: state.exits.push(mem.readInt32LE(b)); return 0;
      case 0x30105: assert.equal(a, 60); return 0;
      case 0x100101: {
        assert.equal(b, 336);
        if (!handoff) return -6;
        mem.fill(0, a, a + b);
        put(a, 1, Buffer.byteLength(handoff));
        mem.write(handoff, a + 80);
        handoff = null;
        return 0;
      }
      default: throw Error('unhandled sys ' + route);
    }
  }
  function aster_gfx_call(route, a, b, c) {
    switch (route & 255) {
      case 1: {
        const count = u32(b + 8), commands = u32(b + 4), arena = u32(b + 12);
        for (let i = 0; i < count; ++i) {
          const cmd = commands + i * 24;
          if (u32(cmd) === 7) state.lastLabel = str(arena + u32(cmd + 12), u32(cmd + 16));
        }
        return count;
      }
      case 2: return [...str(b, c)].length * 20;
      case 3: return 0;
      case 6: put(b + 44, 480, 480); return 0;
      case 7: assert.equal(u32(a + 16), 0x1002); put(c, 1); return 0;
      case 8: return 0;
      case 9: put(b + 8, canvas, 480, 480, 960, 0x1002, 0); return 0;
      case 10:
        viewportCopy(canvas + 44 * 960 + 224, 960);
        if (!frozen) mem.copy(display, 0, canvas, canvas + display.length);
        ++state.presents;
        return 0;
      case 11: {
        const [surf, p, x, y, w, h, pitch] = Array.from({length: 7}, (_, i) => u32(b + i * 4));
        assert.equal(surf, 1);
        if (pitch === 480) {
          assert.equal(p, canvas + 2 * (y * pitch + x));
          assert.deepEqual([x, y, x + w, y + h], [32, 44, 464, 452]);
          viewportCopy(canvas + 44 * 960 + 224, 960);
          ++state.padFlushes;
        } else {
          assert.deepEqual([x, w, h, pitch], [112, 256, 240, 256]);
          assert([44, 120].includes(y));
          viewportCopy(p, 512);
        }
        for (let i = 0; !frozen && i < h; ++i) {
          const src = p + i * pitch * 2;
          mem.copy(display, (y + i) * 960 + x * 2, src, src + w * 2);
        }
        ++state.flushes;
        return 0;
      }
      default: throw Error('unhandled gfx ' + route);
    }
  }
  function aster_media_call(route, a, b, c, d) {
    switch (route & 255) {
      case 1:
        assert(!stream);
        if (state.busy) return -5;
        assert.equal(u32(b), 24000);
        assert.equal(u32(b + 4), 1);
        stream = true;
        put(d, 5);
        return 0;
      case 2: {
        assert(stream && a === 5 && c > 0 && c <= Math.min(state.maxBytes, 2400) && c % 2 === 0);
        state.writes.push([b, c]);
        if (state.stalled) return -15;
        const accepted = state.replies.shift() ?? c;
        if (accepted <= 0 || accepted > c || accepted % 2) return accepted;
        state.audio.push(Buffer.from(mem.subarray(b, b + accepted)));
        return accepted;
      }
      case 5: assert(stream && a === 5); stream = false; return 0;
      default: throw Error('unhandled media ' + route);
    }
  }
  function aster_storage_call(route, a, b, c, d) {
    switch (route & 255) {
      case 9:
        assert.equal(str(a, b), '/sd/nes');
        if (state.missing) return -6;
        cursor = files.keys(); state.dirs++; put(c, 6); return 0;
      case 10: {
        assert.equal(a, 6);
        const {value, done} = cursor.next();
        if (done) return 0;
        put(d, 0);
        return mem.write(value, b, c, 'utf8');
      }
      case 11: state.dirs--; return 0;
      case 1:
        assert.equal(c, 1);
        state.opens.push(str(a, b));
        disk = files.get(str(a, b).split('/').at(-1));
        assert(disk);
        offset = 0; put(d, 8); return 0;
      case 2: {
        assert.equal(a, 8);
        assert(c <= 4096);
        const n = disk.copy(mem, b, offset, offset + Math.min(c, 1735));
        offset += n;
        return n;
      }
      case 5: state.closes++; return 0;
      default: throw Error('unhandled storage ' + route);
    }
  }
  const env = {
    aster_sys_call, aster_gfx_call, aster_media_call, aster_storage_call,
    strlen: p => mem.indexOf(0, p) - p,
  };
  const mod = new WebAssembly.Module(fs.readFileSync(path.join(root, wasm)));
  const app = new WebAssembly.Instance(mod, {env}).exports;
  event = app.memory.buffer.byteLength;
  app.memory.grow(9);
  mem = Buffer.from(app.memory.buffer);
  canvas = event + 256;
  const send = (kind, ...args) => {
    put(event, 56, 1, kind, 0, tick, 0, ...args);
    app.aster_app_event(event);
  };
  assert.equal(app.aster_app_init(), 0);
  return Object.assign(state, {
    frame(n = 1) { for (let i = 0; i < n; ++i) { tick += 17; send(1); } },
    lamp(i) { return viewport.readUInt16LE((220 * 256 + 30 + 28 * i) * 2); },
    touch(x, y, act = 1, slot = 0) { send(2, x, y, act, slot); },
    key(k, down) { send(4, k, down); },
    controls() { return Buffer.from(display.subarray(310 * 960)); },
    // The quick panel acknowledges flushes while hiding the app. It can
    // restore the previous screen without sending a lifecycle resume event.
    freeze() { frozen = Buffer.from(display); display.fill(0); },
    restore() { frozen.copy(display); frozen = null; },
    snapshot(name) {
      if (process.env.NES_CAPTURE)
        fs.writeFileSync(path.join(workspace, name + '.bin'), display);
    },
    pause() { app.aster_app_pause(); assert(!stream); },
    resume() { app.aster_app_resume(); },
    finish() {
      app.aster_app_stop(); app.aster_app_destroy();
      assert(!stream && state.dirs === 0 && state.opens.length === state.closes);
    }
  });
}

const bench = runtime(path.join(workspace, 'bench'));
bench.frame(240);
assert.equal(bench.hash, 0xe708183b);
assert.equal(bench.flushes, 240);
assert.deepEqual(bench.exits, [0]);
assert(bench.logs.some(x => /nes PASS frames=240 .*hash=e708183b/.test(x)));
bench.finish();

const app = runtime(workspace);
app.frame(); app.snapshot('home');
app.touch(121, 273); app.frame();
const firstFrame = app.flushes + app.presents;
app.frame(); // A partial retry must not stall simulation while staging has room.
assert.equal(app.flushes + app.presents, firstFrame + 1);
app.frame(6); app.snapshot('play');
assert.deepEqual(app.writes.slice(0, 4).map(w => w[1]), [800, 800, 1500, 800]);
assert.equal(app.writes[1][0], app.writes[2][0]);
assert.notEqual(app.writes[0][0], app.writes[1][0]);
assert(Buffer.concat(app.audio).some(b => b !== 0));
app.frame(232);
assert.equal(app.hash, 0xe708183b);
const orbitAudio = Buffer.concat(app.audio);
assert.equal(orbitAudio.length, 240 * 400 * 2);
assert.equal(hash(orbitAudio), 0x80b45260); // ORBIT S16LE after EAGAIN and a short write
// A short retry can overlap its source. Verify byte order and sample count
// across several stalls, including hosts that only accept one frame per call.
for (const limit of [800, 801, 1599, 1600, 2399, 2400, 4096]) {
  const test = runtime(workspace);
  test.maxBytes = limit;
  test.replies = [-15, 100, -15, 54, 42, -15, -15, 4];
  test.touch(121, 273); test.frame(32);
  const produced = test.flushes + test.presents;
  assert(produced >= 24 && produced <= 32);
  assert.deepEqual(Buffer.concat(test.audio), orbitAudio.subarray(0, produced * 800));
  test.finish();
}
for (const reply of [0, 1, 802, -7]) {
  const test = runtime(workspace);
  test.replies = [reply];
  test.touch(121, 273); test.frame(4);
  assert.equal(test.writes.length, 1);
  assert(test.logs.some(line => line.includes('audio stopped')));
  test.finish();
}
const dark = app.lamp(0);
app.touch(140, 389); app.touch(423, 366, 1, 1); app.frame(5);
assert.notEqual(app.lamp(0), dark);
assert.equal(app.lamp(7), app.lamp(0));
for (let i = 1; i < 7; ++i) assert.equal(app.lamp(i), dark);
app.snapshot('pad');
app.touch(140, 389, 3); app.touch(423, 366, 3, 1);
app.frame(2);
for (let i = 0; i < 8; ++i) assert.equal(app.lamp(i), dark);
app.pause(); app.resume(); app.frame();
app.touch(428, 60); app.frame();
app.busy = true; app.touch(428, 60); app.frame();
assert(app.logs.some(x => x.includes('audio unavailable')));
app.busy = false; app.touch(428, 60); app.frame();
app.stalled = true; app.frame(3);
assert.equal(app.writes.at(-1)[1], 1600);
const frozenFrame = app.flushes + app.presents;
app.frame(26);
assert.equal(app.writes.at(-1)[1], 2400);
assert.equal(app.flushes + app.presents, frozenFrame);
app.frame(4);
assert(app.flushes + app.presents > frozenFrame);
assert(app.logs.some(x => x.includes('audio stopped')));
app.stalled = false;
app.touch(45, 60); app.frame();
app.missing = true; app.touch(140, 376); app.frame();
app.snapshot('missing');
app.touch(412, 37); app.missing = false;
app.touch(140, 376); app.frame(3); app.snapshot('library');
for (let i = 0; i < 5; ++i) {
  app.touch(111, 130 + i * 57); app.frame(30);
  if (i === 2) assert(app.logs.some(x => /opcode=02 pc=8000/.test(x)));
  app.touch(239, 332); app.frame(3);
}
app.touch(342, 434); app.frame();
assert.equal(app.lastLabel, '本地测试.nes');
app.touch(100, 135); app.frame(16);
assert.deepEqual(app.opens, [...files.keys()].slice(2, -1).map(x => '/sd/nes/' + x));
assert.equal(app.hash, 0xed183dc5);
app.key(1, 1); app.frame();
app.touch(140, 376); app.frame(3); app.touch(342, 434); app.touch(100, 185);
assert.equal(app.opens.at(-1), '/sd/nes/本地测试.nes');
app.pause(); app.resume(); app.frame();
app.touch(405, 40);
assert.deepEqual(app.exits, [0]);
app.finish();
const direct = runtime(workspace, '/sd/games/本地测试.nes');
direct.frame(16);
assert.deepEqual(direct.opens, ['/sd/games/本地测试.nes']);
assert.equal(direct.hash, 0xed183dc5);
direct.finish();

// Each input transition must use one DMA submission and produce the same
// controls as a complete console repaint (including released button edges).
const pad = runtime(workspace);
pad.busy = true;
pad.touch(121, 273);
pad.frame(5);
const keys = [44, 45, 57, 28, 103, 108, 105, 106];
const fullPaint = new Map();
let held = 0;
for (const mask of [1, 2, 4, 8, 16, 32, 64, 128, 255, 0]) {
  const before = pad.flushes + pad.presents, changes = pad.padFlushes;
  for (let i = 0; i < keys.length; i++)
    if ((held ^ mask) & (1 << i)) pad.key(keys[i], !!(mask & (1 << i)));
  pad.frame();
  assert.equal(pad.padFlushes, changes + 1);
  assert.equal(pad.flushes + pad.presents, before + 1);
  const partial = pad.controls();
  pad.pause(); pad.resume();
  for (let i = 0; i < keys.length; i++) if (mask & (1 << i)) pad.key(keys[i], true);
  pad.frame();
  assert.equal(pad.flushes + pad.presents, before + 2);
  assert.deepEqual(pad.controls(), partial);
  fullPaint.set(mask, pad.controls());
  held = mask;
}
// Release A under the panel, then press B. Repeat in both directions
// across the screen so that a narrow update cannot leave a stale keycap.
for (const [first, next] of [[0, 1], [6, 0], [1, 6], [7, 3]]) {
  pad.key(keys[first], true); pad.frame();
  pad.freeze();
  pad.key(keys[first], false); pad.frame();
  pad.restore();
  assert(pad.controls().equals(fullPaint.get(1 << first)));
  const before = pad.flushes + pad.presents, changes = pad.padFlushes;
  pad.key(keys[next], true); pad.frame();
  assert.equal(pad.padFlushes, changes + 1);
  assert.equal(pad.flushes + pad.presents, before + 1);
  assert(pad.controls().equals(fullPaint.get(1 << next)),
         `stale controls after frozen release of key ${keys[first]} then key ${keys[next]}`);
  pad.key(keys[next], false); pad.frame();
  assert(pad.controls().equals(fullPaint.get(0)));
}
pad.finish();
console.log('PASS  WASM benchmark and UI, PCM retries, SD reads, file handoff, pause/resume, exit');
