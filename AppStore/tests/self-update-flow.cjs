'use strict';
// Drive the real Store WASM and the simulated system installer over HTTP.
const assert = require('node:assert/strict');
const crypto = require('node:crypto');
const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');
const sim = path.resolve(process.env.ASTER_SIM_ROOT || path.join(__dirname, '../../../aster-sim'));
const { Host } = require(path.join(sim, 'src/host'));
const { loadPackage } = require(path.join(sim, 'src/package'));
const { MemoryFS } = require(path.join(sim, 'src/memory-fs'));
const file = path.resolve(process.argv[2] || 'AppStore/build/sim/riscv/dist/riscv/aster.store.ast');
const pkg = loadPackage(file);
// Optional previous package: exercise its actual WASM against the new,
// unmodified AST (including hardware target and app manifest).
const previous = process.argv[3] ? loadPackage(path.resolve(process.argv[3])) : null;
const target = previous ? pkg.manifest.target_id : 'wasm';
let board = 'aster.simulator';
const channel = 'https://aster-releases.obs.cn-south-1.myhuaweicloud.com/aster-source-v5.json';
const previousChannel = channel.replace('-v5.json', '.json');
const release = 'https://store-tests.invalid/r1';
const key = 'e'.repeat(64);
const digest = bytes => crypto.createHash('sha256').update(bytes).digest('hex');
const delay = () => new Promise(r => setTimeout(r, 5));
let mode, blob, sha, width, height, ranges, base;
function packageFor(version, id = 'aster.store') {
  const bytes = fs.readFileSync(file);
  const offset = bytes.readUInt32LE(12), length = bytes.readUInt32LE(16);
  const manifest = JSON.parse(bytes.subarray(offset, offset + length));
  Object.assign(manifest, { id, target_id: 'wasm', version });
  if (mode === 'wrong-min') manifest.abi.min = '4.7';
  if (mode === 'wrong-target') manifest.abi.target = '4.7.0';
  const json = Buffer.from(JSON.stringify(manifest));
  assert(json.length <= length);
  bytes.fill(32, offset, offset + length);
  json.copy(bytes, offset);
  return bytes;
}
const server = http.createServer((req, res) => {
  const send = doc => res.end(JSON.stringify(doc));
  const route = req.url;
  if (route.startsWith('/v1/catalog')) {
    // The empty catalog has no page indicator. Use one ordinary entry so
    // the page-ready signal below represents a complete catalog response.
    send({ schema: 1, board, target, total: 1, next: -1, items: [
      { id: 'test.app', name: 'Fixture', version: '1.0.0', release: key,
        bytes: 1024, file_count: 1, permissions: [] }
    ] });
  } else if (route === '/channel') {
    send({schema: 1, kind: 'aster-static-source', base_url: release});
  } else if (route === `/r1/setup-${board}-${target}.json`) {
    send({schema: 2, board: mode === 'wrong-board' ? 'unknown' : board,
      target, files: 11, abi_min: mode === 'wrong-plan' ? 0x040700 : 0x050000,
      features: 3, width, height, release: key});
  } else if (route === '/r1/setup-' + key + '-10.json') {
    send({schema: 1, kind: 'store', index: 10, path: 'store/package.ast', bytes: blob.length,
      sha256: sha, url: 'blob-' + sha});
  } else if (route === '/r1/blob-' + sha) {
    const match = /^bytes=(\d+)-(\d+)$/.exec(req.headers.range);
    assert(match);
    const start = Number(match[1]), end = Number(match[2]);
    ranges.push([start, end]);
    const data = Buffer.from(blob.subarray(start, end + 1));
    if (mode === 'bad-sha' && end >= 4096) data[data.length - 1] ^= 1;
    res.writeHead(206, {'Content-Length': data.length, 'Content-Range': `bytes ${start}-${end}/${blob.length}`});
    res.end(data);
  } else {
    res.writeHead(404).end();
  }
});
function tap(h, x, y) {
  for (const action of [1, 3]) h.input({type:'touch', action, x, y});
}
async function until(h, ready) {
  for (let i = 0; i < 900; i++) {
    h.tick();
    if (ready()) return;
    await delay();
  }
  assert.fail(JSON.stringify(h.logs.slice(-12)));
}
(async () => {
  await new Promise(r => server.listen(0, '127.0.0.1', r));
  base = 'http://127.0.0.1:' + server.address().port;
  const modes = ['upgrade', 'portrait', 'current', 'older', 'wrong-board', 'wrong-id',
                 'wrong-plan', 'wrong-min', 'wrong-target', 'bad-sha', 'cancel'];
  if (previous) {
    assert.equal(previous.manifest.target_id, target);
    assert(['riscv', 'xtensa'].includes(target));
    modes.splice(0, modes.length, ...(target === 'xtensa' ? ['portrait'] : ['upgrade', 'hifi']));
  }
  for (mode of modes) {
    // The Xtensa package has a 384 KiB heap sized for a 320 x 240 panel.
    const compact = pkg.manifest.target_id === 'xtensa';
    width = mode === 'portrait' ? 240 : mode === 'hifi' ? 460 : compact ? 320 : 480;
    height = mode === 'portrait' ? 320 : compact ? 240 : width;
    if (previous) board = mode === 'portrait' ? 'aster.esp32s3.lckfb'
      : mode === 'hifi' ? 'fakepod-s31' : 'osptek-p4-st7102';
    ranges = [];
    const current = (previous || pkg).manifest.version;
    const [a,b,c] = current.split('.').map(Number);
    const newer = previous ? pkg.manifest.version : [a,b,c+1].join('.');
    blob = previous ? fs.readFileSync(file)
           : packageFor(mode === 'older' ? '0.0.1' : mode === 'current' ? current : newer,
                      mode === 'wrong-id' ? 'other.game' : 'aster.store');
    sha = digest(blob);
    const running = previous || {...pkg, manifest:{...pkg.manifest, orientation:width < height ? 'portrait' : 'landscape'}};
    const catalog = [running];
    const deviceProfile = previous ? {board, platform:'desktop', arch:target === 'xtensa' ? 1 : 3} : undefined;
    const h = new Host(running, {width, height, network:true, noAudio:true, catalog, deviceProfile, memoryStorage:new MemoryFS()});
    // Only redirect transport in the test. Guest sees the production HTTPS
    // channel even though its normal catalog is configured to another URL.
    const original = h.http.text.bind(h.http);
    h.http.text = (...args) => {
      const value = original(...args);
      // A previous guest may still have the original endpoint compiled in.
      if (value === channel || (previous && value === previousChannel)) return base + '/channel';
      if (value.startsWith(release + '/')) return base + '/r1' + value.slice(release.length);
      if (/^https?:\/\//.test(value) && !value.startsWith(base + '/'))
        assert.fail('Unexpected non-fixture Store URL');
      return value;
    };
    h.storageFs.writeFileSync(path.join(h.root, 'kv', Buffer.from('store.url').toString('hex')), Buffer.from(base));
    const logged = re => h.logs.some(l => re.test(l.message));
    try {
      h.start();
      await until(h, () => logged(/STORE page/));
      assert.equal(ranges.length, 0);
      tap(h, 32, height - 30);
      tap(h, width - 45, 14);
      await until(h, () => logged(/STORE (self-update|update check:)/));
      if (mode.startsWith('wrong')) {
        assert(logged(/update check:/));
        assert.equal(ranges.length, ['wrong-board', 'wrong-plan'].includes(mode) ? 0 : 1);
        assert(!h.pendingInstall);
      } else {
        assert.equal(ranges.length, 1);
        assert.deepEqual(ranges[0], [0, 4095]);
        assert(logged(new RegExp('available=' + (['older','current'].includes(mode) ? 0 : 1))));
        if (['upgrade','portrait','hifi','bad-sha'].includes(mode)) {
          tap(h, width - 50, height - 30);
          await until(h, () => h.pendingInstall || logged(/STORE FAIL/));
          if (mode === 'bad-sha') assert(logged(/STORE FAIL/));
          else {
            assert(h.pendingInstall);
            h.stop();
            h.completeInstall();
            assert.equal(catalog[0].manifest.version, newer);
            if (previous) {
              assert.deepEqual(catalog[0].wasm, pkg.wasm);
              console.log(`PASS Store upgrade ${board} ${target}: ${current} -> ${newer}`);
            }
          }
        } else {
          tap(h, 40, height - 30);
          assert(!h.pendingInstall);
          assert.equal(ranges.length, 1);
        }
      }
    } finally { h.stop(); }
  }
  if (!previous) console.log('PASS Store self-update: normal/portrait, newer/equal/older, identity, board, SHA-256 and cancellation');
})().catch(e => { console.error(e); process.exitCode = 1; }).finally(() => server.close());
