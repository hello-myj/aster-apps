// SPDX-License-Identifier: GPL-3.0-or-later
// Compare real Host submissions independently from the guest's own checks.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {createHash} = require('node:crypto');
const [sim, file, ref, digest, count, mode] = process.argv.slice(2);
const root = path.resolve(sim, 'src');
const {Host} = require(path.join(root, 'host'));
const {loadPackage} = require(path.join(root, 'package'));
const pkg = loadPackage(file);
const sha = data => createHash('sha256').update(data).digest('hex');
const target = Number(count);
const retryTail = process.env.ASTER_HIL_TEST_TAIL === '1';
let tailWrites = 0;
const expected = JSON.parse(fs.readFileSync(ref, 'utf8').replace(/^\uFEFF/, '')).hashes;
assert.equal(expected.length, 600);
assert.equal(pkg.manifest.id, 'lab.p4.nes');
assert(pkg.hasAot);
assert.deepEqual([...pkg.assets.keys()], ['cart.nes']);
assert.equal(sha(pkg.assets.get('cart.nes')), digest);
assert(!pkg.manifest.permissions.includes('sd'));

function viewport(host) {
  const pixels = host.screen.getContext('2d').getImageData(112, 44, 256, 240).data;
  let hash = 2166136261;
  for (let i = 0; i < pixels.length; i += 4) {
    const rgb = ((pixels[i] >> 3) << 11) | ((pixels[i+1] >> 2) << 5) | (pixels[i+2] >> 3);
    hash = Math.imul(hash ^ (rgb & 255), 16777619);
    hash = Math.imul(hash ^ (rgb >> 8), 16777619);
  }
  return hash >>> 0;
}

let now = 0, started = false, frames = 0, handlesAtDestroy;
const lines = [];
const h = new Host(pkg, {
  width:480, height:480, deviceProfile:{board:'osptek-p4-st7102'}, clock:() => now,
  log: ({message}) => {
    const line = message.trim();
    if (line.startsWith('hil nes start ')) started = true;
    lines.push(line);
  }
});
// Host.stop() also clears its handle table unconditionally. Check the app's
// own cleanup before that fallback runs.
const call = h.call.bind(h);
h.call = (name, ...args) => {
  const value = call(name, ...args);
  if (name === 'aster_app_destroy') handlesAtDestroy = h.handles.size;
  return value;
};
const results = Buffer.alloc(4 * Math.min(target, expected.length));
try {
  h.start();
  for (let i = 0; i < target + 32 && h.exitCode === null; i++) {
    now = Math.floor(i * 1000 / 60);
    const before = h.presentCount;
    if (retryTail && frames === target - 1 && h.pcm && !tailWrites) {
      const write = h.pcm.write.bind(h.pcm);
      let tail;
      h.pcm.write = (data, errors) => {
        ++tailWrites;
        if (tailWrites === 1) {
          tail = Buffer.from(data);
          assert.equal(tail.length, 800);
          return errors.AGAIN;
        }
        if (tailWrites === 2) {
          assert.deepEqual(data, tail);
          return write(data.subarray(0, 600), errors);
        }
        assert.deepEqual(data, tail.subarray(600));
        return write(data, errors);
      };
    }
    h.tick();
    if (!started) continue;
    if (frames === target) {
      assert.equal(h.presentCount, before, 'unexpected presentation while draining');
      continue;
    }
    assert.equal(h.presentCount, before + 1, 'missing or repeated presentation at ' + frames);
    assert(h.pcm, 'PCM stopped at frame ' + frames);
    assert.equal(h.pcm.rate, 24000);
    assert.equal(h.pcm.stride, 2);
    const sent = retryTail && frames === target - 1 ? frames : frames + 1;
    assert.equal(h.pcm.accepted, (sent * 400) >>> 0, 'PCM sample count at ' + frames);
    assert.equal(h.pcm.underruns, 0, 'virtual PCM underrun at ' + frames);
    if (frames < expected.length) {
      const actual = viewport(h);
      assert.equal(actual, expected[frames], 'unexpected frame at index ' + frames);
      results.writeUInt32LE(actual, 4 * frames);
    }
    frames++;
  }
  assert.equal(h.exitCode, 0, lines.at(-1));
  assert.equal(frames, target);
  if (retryTail) assert.equal(tailWrites, 3);
  assert.equal(h.pcm.consumed, (target * 400) >>> 0);
  assert.equal(h.pcm.queued, 0);
  assert.equal(h.pcm.underruns, 0);
  assert(![...h.handles.values()].some(v => v.kind === 'file'));
} finally {
  h.stop();
}
assert.equal(handlesAtDestroy, 0);
assert.equal(h.handles.size, 0);
const heapBase = Number(h.instance.exports.__heap_base.value);
assert(lines.includes(`hil nes start mode=${mode} target=${target} pcm=1`));
const reports = lines.filter(line => /^hil nes (sample|done) /.test(line));
assert.equal(reports.length, mode === 'quiet' ? 1 : Math.ceil(target / 60));
const checkpoints = new Set([120, 301, 512, 600, target].filter(v => v <= target && v <= 600));
for (const [i, report] of reports.entries()) {
  const n = mode === 'quiet' ? target : Math.min((i + 1) * 60, target);
  const kind = n === target ? 'done' : 'sample';
  const checks = mode === 'quiet' ? 1 : mode === 'verify' ? n : [...checkpoints].filter(v => v <= n).length;
  assert(report.startsWith(`hil nes ${kind} frames=${n} `), report);
  assert(report.endsWith(` presents=${n} checks=${checks} check_ms=0 rc=0`), report);
}
assert.equal(lines.filter(line => /^hil nes check /.test(line)).length,
  mode === 'quiet' ? 0 : checkpoints.size);
console.log(JSON.stringify({system:'nes', mode, sequence:'hashes', frames, checkedSubmissions:results.length/4,
  sequenceSha256:sha(results), packageSha256:sha(fs.readFileSync(file)),
  guestBytes:h.memory.buffer.byteLength, heapBase, handlesAtDestroy, exitCode:h.exitCode}));
