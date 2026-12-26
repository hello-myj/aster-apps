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
  const state = { logs: [], exits: [], opens: [], closes: 0, dirs: 0, audio: [], writes: [],
                  flushes: 0, busy: false, stalled: false };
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
      case 0x10101: assert.equal(u32(b), 2); put(d, 1, 0, 62, 4096); return 0;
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
        return 0;
      case 11: {
        const [surf, p, x, y, w, h, pitch] = Array.from({length: 7}, (_, i) => u32(b + i * 4));
        assert.deepEqual([surf, x, w, h, pitch], [1, 112, 256, 240, 256]);
        assert([44, 120].includes(y));
        viewportCopy(p, 512);
        for (let i = 0; i < 240; ++i)
          viewport.copy(mem, canvas + (y + i) * 960 + x * 2, i * 512, (i + 1) * 512);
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
        assert(stream && a === 5 && c <= 800 && c % 2 === 0);
        state.writes.push([b, c]);
        if (state.stalled || state.writes.length === 1) return -15;
        const accepted = state.writes.length === 2 ? 100 : c;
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
    snapshot(name) {
      if (process.env.NES_CAPTURE)
        fs.writeFileSync(path.join(workspace, name + '.bin'), mem.subarray(canvas, canvas + 480 * 960));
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
app.touch(121, 273); app.frame(8); app.snapshot('play');
const start = app.writes[0][0];
assert.deepEqual(app.writes.slice(0, 3), [[start, 800], [start, 800], [start + 100, 700]]);
assert(Buffer.concat(app.audio).some(b => b !== 0));
app.frame(233);
assert.equal(app.hash, 0xe708183b);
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
app.stalled = true; app.frame(33);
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
console.log('PASS  WASM benchmark and UI, PCM retries, SD reads, file handoff, pause/resume, exit');
