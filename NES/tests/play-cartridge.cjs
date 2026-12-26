// SPDX-License-Identifier: GPL-3.0-or-later
// Follow Files -> NES through the real domain gates, then compare every
// displayed viewport with the native core. No screenshots or ROMs saved.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
if (process.argv.length !== 8)
  throw Error('Usage: node play-cartridge.cjs sim-root files.ast nes.ast game.nes reference.json output.json');
const [sim, filesApp, nesApp, rom, reference, output] = process.argv.slice(2).map(p => path.resolve(p));
const { Host } = require(path.join(sim, 'src/host'));
const { takeLaunch } = require(path.join(sim, 'src/launch'));
const { loadPackage } = require(path.join(sim, 'src/package'));
const { MemoryFS } = require(path.join(sim, 'src/memory-fs'));
const files = loadPackage(filesApp), nes = loadPackage(nesApp);
const cart = fs.readFileSync(rom);
assert(cart.length <= 41488 && cart.subarray(0, 4).equals(Buffer.from([78, 69, 83, 26])));
const ref = JSON.parse(fs.readFileSync(reference, 'utf8')).hashes;
assert.equal(ref.length, 600);
const storage = new MemoryFS();
let now = 0;
const options = { width: 480, height: 480, deviceProfile: { board: 'osptek-p4-st7102' },
  catalog: [files, nes], memoryStorage: storage, clock: () => Math.floor(now) };
const app = new Host(files, options);
const folder = path.join(app.shared, 'sd', 'nes');
storage.mkdirSync(folder, { recursive: true });
const basename = path.basename(rom);
storage.writeFileSync(path.join(folder, basename), cart);
app.start();
app.tick();
for (let i = 0; i < 2; i++) {
  for (const action of [1, 3]) app.input({type: 'touch', action, x: 180, y: 120});
  now += 50;
  app.tick();
}
assert.equal(app.switchTo, 'aster.nes');
app.stop();
const launch = takeLaunch(app, nes);
assert.equal(launch.data.toString(), '/sd/nes/' + basename);
assert.equal(launch.sender, 'aster.files');
const h = new Host(nes, {...options, launch}).start();
assert(h.launchConsumed);
let tick = 0;
function advance() {
  now = 100 + ++tick * (1000 / 60);
  h.tick();
  assert.equal(h.exitCode, null);
}
for (let i = 0; i < 20 && !h.pcm; ++i) advance();
assert(h.pcm, 'file did not enter playback with PCM');
assert.equal(h.pcm.rate, 24000);
assert.equal(h.pcm.stride, 2);
const stream = h.pcm;
const keys = [44, 45, 57, 28, 103, 108, 105, 106];
function buttons(f) {
  if (f >= 120 && f < 130) return 8;
  if (f >= 210 && f < 290) return 16;
  if (f >= 290 && f < 330) return 128;
  if (f >= 330 && f < 425) return 16 | (f % 18 < 6 ? 1 : 0);
  if (f >= 450 && f < 530) return 2;
  if (f >= 540 && f < 548) return 4;
  return 0;
}

function hashViewport() {
  const data = h.screen.getContext('2d').getImageData(112, 44, 256, 240).data;
  let v = 2166136261;
  for (let i = 0; i < data.length; i += 4) {
    const rgb = (data[i] >>> 3) << 11 | (data[i+1] >>> 2) << 5 | (data[i+2] >>> 3);
    v = Math.imul(v ^ (rgb & 255), 16777619);
    v = Math.imul(v ^ (rgb >>> 8), 16777619);
  }
  return v >>> 0;
}

let pad = 0;
const results = Buffer.alloc(4 * ref.length);
try {
  for (let f = 0; f < ref.length; ++f) {
    const next = buttons(f);
    for (let i = 0; i < keys.length; i++)
      if ((pad ^ next) & (1 << i))
        h.input({type: 'key', code: keys[i], pressed: !!(next & (1 << i))});
    pad = next;
    advance();
    assert.equal(h.pcm, stream);
    assert.equal(stream.accepted, (f + 1) * 400, 'PCM sample count at frame ' + f);
    const actual = hashViewport();
    assert.equal(actual, ref[f], 'C/WASM viewport at frame ' + f);
    results.writeUInt32LE(actual, f * 4);
  }
  assert.equal(stream.underruns, 0);
} finally {
  h.stop();
}
assert.equal(h.handles.size, 0);
const digest = b => crypto.createHash('sha256').update(b).digest('hex');
const record = {cart: digest(cart), files: digest(fs.readFileSync(filesApp)),
  nes: digest(fs.readFileSync(nesApp)), frames: ref.length, all_native_wasm_frames_equal: true,
  viewport_fnv1a_series_sha256: digest(results), pcm_samples: stream.accepted,
  pcm_underruns: stream.underruns, leaked_handles: h.handles.size};
fs.writeFileSync(output, JSON.stringify(record, null, 2) + '\n');
console.log('PASS:', record);
