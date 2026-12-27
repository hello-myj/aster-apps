// SPDX-License-Identifier: GPL-3.0-or-later
// Drive the real Store WASM with the simulator's in-memory volume and loopback HTTP.
'use strict';
const assert = require('node:assert/strict');
const crypto = require('node:crypto');
const fs = require('node:fs');
const http = require('node:http');
const path = require('node:path');
const sim = process.env.ASTER_SIM_ROOT || path.resolve(__dirname, '../../../aster-sim');
const { Host } = require(path.join(sim, 'src/host'));
const { loadPackage } = require(path.join(sim, 'src/package'));
const { MemoryFS } = require(path.join(sim, 'src/memory-fs'));
const pkg = loadPackage(path.resolve(process.argv[2]));
const original = fs.readFileSync(process.argv[3]);
assert.equal(original.readUInt32LE(8) & 1, 0, 'use an unsigned local StoreDemo fixture');
const digest = b => crypto.createHash('sha256').update(b).digest('hex');
const delay = () => new Promise(resolve => setTimeout(resolve, 2));
const store = new MemoryFS(), catalog = [pkg];
const board = 'aster.simulator', target = 'wasm';
const first = 'demo.a', second = 'demo.b';
const big = Buffer.alloc(256 * 1024, 0x35);
const small = Buffer.alloc(1201, 0x48);
let base, source, release, files, data, item, hits, corruptNetwork, catalogReads = 0;
function offer(version, value = small, id = first, key = 'audio/newsh~.shp') {
  const program = Buffer.from(original);
  const offset = program.readUInt32LE(12), length = program.readUInt32LE(16);
  const manifest = JSON.parse(program.subarray(offset, offset + length));
  const json = Buffer.from(JSON.stringify({ ...manifest, id, version }));
  assert(json.length <= length);
  program.fill(32, offset, offset + length);
  json.copy(program, offset);
  release = digest(program);
  data = [program, big, value];
  files = data.map((blob, index) => ({
    index, role: index ? 'resource' : 'package', bytes: blob.length,
    path: ['package.ast', 'video/intro.bin', key][index], sha256: digest(blob)
  }));
  item = { id, name: 'Fixture', version, release, target, boards: [board], screens: [[480, 480]],
    abi_min: [5, 0, 0], requires: ['display'], permissions: [], description: 'Cache test',
    file_count: files.length, bytes: data.reduce((sum, b) => sum + b.length, 0) };
  hits = [];
  corruptNetwork = -1;
}
const server = http.createServer((req, res) => {
  const url = new URL(req.url, base), file = url.pathname;
  const send = doc => res.end(JSON.stringify({ schema: 1, ...doc }));
  if (file.endsWith('source.json'))
    return send({ kind: 'aster-static-source', base_url: base + '/snap-' + release });
  if (file === '/v1/catalog' || file.includes('/catalog-')) {
    ++catalogReads;
    return send({ board, target, items: [item], total: 1, next: -1 });
  }
  const dynamic = file.startsWith('/v1/');
  if (file === '/v1/releases/' + release || file.includes('/manifest-')) {
    const page = dynamic ? Number(url.searchParams.get('page')) : Number(file.at(-6));
    assert(page === 0 || page === 1);
    return send({ ...item, total: files.length, next: page ? -1 : 1,
      files: page ? files.slice(2) : files.slice(0, 2) });
  }
  const index = dynamic ? Number(file.split('/').pop()) : files.findIndex(f => file.endsWith(f.sha256));
  const region = /^bytes=(\d+)-(\d+)$/.exec(req.headers.range || '');
  if (!region || !data[index]) return res.writeHead(404).end();
  const start = +region[1], end = +region[2];
  const bytes = Buffer.from(data[index].subarray(start, end + 1));
  const tag = '"' + files[index].sha256 + '"';
  assert.equal(req.headers['if-range'], dynamic ? tag : undefined);
  hits.push(index);
  if (corruptNetwork === index) bytes[0] ^= 1;
  res.writeHead(206, { ETag: dynamic ? tag : '"opaque"', 'Content-Length': bytes.length,
    'Content-Range': 'bytes ' + start + '-' + end + '/' + data[index].length });
  res.end(bytes);
});
function tap(h, x, y) {
  for (const action of [1, 3]) h.input({ type: 'touch', action, x, y });
}
const keyFile = (h, key) => path.join(h.root, 'kv', Buffer.from(key).toString('hex'));
const logs = h => h.logs.map(line => line.message).join('\n');
async function until(h, condition) {
  const end = Date.now() + 12000;
  while (!condition() && Date.now() < end) {
    h.tick();
    await delay();
  }
  assert(condition(), logs(h));
}
let active;
function open() {
  const h = active = new Host(pkg, {width: 480, height: 480, network: true, noAudio: true,
    catalog, memoryStorage: store});
  store.writeFileSync(keyFile(h, 'store.url'), Buffer.from(source + '\0'));
  h.start();
  return h;
}
function stop(h) {
  h.stop();
  active = null;
  assert.equal(store.fds.size, 0);
}
function currentCache(h) {
  const marker = store.readFileSync(keyFile(h, 'store.reuse'));
  assert.equal(marker[1], 82);
  assert(!marker.includes('http'));
  return path.join(h.root, 'data', 's-assets-' + marker[0]);
}
async function recover() {
  const h = open();
  await until(h, () => /cache retained/.test(logs(h)));
  const root = currentCache(h);
  assert(!store.existsSync(path.join(root, 'package.ast')));
  assert.equal(store.fds.size, 0);
  assert.equal(store.readdirSync(path.dirname(root)).length, 1);
  stop(h);
  return root;
}
async function begin() {
  const h = open();
  await until(h, () => /STORE page/.test(logs(h)));
  for (let i = 0; i < 8; i++) h.tick();
  tap(h, 425, 135);
  return h;
}
async function queue(expected) {
  const h = await begin();
  await until(h, () => h.pendingInstall || /STORE FAIL/.test(logs(h)));
  assert(h.pendingInstall, logs(h));
  assert.deepEqual(hits, expected);
  assert.equal(store.fds.size, 0);
  stop(h);
  return h;
}
async function install(expected) {
  const h = await queue(expected);
  h.completeInstall();
  const app = catalog.find(p => p.manifest.id === item.id);
  assert.equal(app?.manifest.version, item.version);
  for (const f of files.slice(1)) assert.deepEqual(app.assets.get(f.path), data[f.index]);
  return recover();
}
(async () => {
  await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
  source = base = 'http://127.0.0.1:' + server.address().port;
  const all = [0, 1, 2];
  offer('1.0.1');
  await install(all);
  offer('1.0.2');
  let root = await install([0]);
  const changed = Buffer.alloc(small.length, 0x22);
  offer('1.0.3', changed);
  root = await install([0, 2]);
  store.writeFileSync(path.join(root, 'assets/video/intro.bin'), Buffer.alloc(big.length, 8));
  offer('1.0.4', changed);
  root = await install([0, 1]);
  store.unlinkSync(path.join(root, 'assets/audio/newsh~.shp'));
  offer('1.0.5', changed);
  await install([0, 2]);
  console.log('PASS dynamic two-page updates, changed, corrupt and missing resources');

  source = base + '/source.json';
  offer('1.0.6');
  await install(all);
  offer('1.0.7');
  await install([0]);
  offer('1.0.1', small, second);
  root = await install(all);
  console.log('PASS source and APP isolation, static release directory rotation');

  offer('1.0.2', small, second);
  let h = await begin();
  await until(h, () => store.fds.size === 2);
  h.tick(); // 256 KiB cannot be copied in a single frame.
  assert.equal(store.fds.size, 2);
  tap(h, 180, 440);
  assert.equal(store.fds.size, 0);
  for (let i = 0; i < 20; i++) h.tick();
  assert(!h.pendingInstall);
  assert.equal(currentCache(h), root);
  stop(h);
  offer('1.0.2', small, second);
  await install([0]);

  offer('1.0.3', changed, second);
  corruptNetwork = 2;
  h = await begin();
  await until(h, () => /STORE FAIL/.test(logs(h)));
  assert(!h.pendingInstall);
  for (let i = 0; i < 20; i++) h.tick();
  assert.equal(catalog.find(p => p.manifest.id === second).manifest.version, '1.0.2');
  stop(h);
  offer('1.0.3', changed, second);
  await install([0, 2]);
  console.log('PASS local cancellation, failed network SHA and retry');

  offer('1.0.4', changed, second);
  const needed = store.usedBytes() + data[0].length + 32768;
  store.limit = needed;
  root = await install([0, 0, 1, 2]);
  store.limit = Infinity;
  console.log('PASS full volume evicts retained resources and retries once');

  for (const bad of ['audio/../escape', 'video/intro.bin', 'audio./file', 'dir/SHORT~1.BIN',
    'audio/a:b', 'audio/a?b', 'audio/a|b', 'audio/a*b', 'audio/<b>', 'audio/a"b']) {
    offer('1.0.5', changed, second, bad);
    h = await begin();
    await until(h, () => /STORE FAIL/.test(logs(h)));
    assert(!h.pendingInstall);
    stop(h);
  }
  assert(!store.existsSync(path.join(root, 'assets/escape')));
  console.log('PASS invalid, duplicate and aliased paths rejected');

  // A queued request is not a successful commit. The simulator writes
  // EAGAIN at queue time. Also try a stale success for a different version.
  for (const stale of [false, true]) {
    offer('1.0.5', changed, second);
    h = await queue(stale ? all : [0]);
    if (stale) store.writeFileSync(keyFile(h, 'store.install.result'), Buffer.alloc(4));
    const dir = path.join(h.root, 'data');
    h = open();
    for (let i = 0; i < 24; ++i) h.tick();
    assert(!store.readdirSync(dir).length, logs(h));
    stop(h);
  }
  offer('1.0.5', changed, second);
  h = await queue(all);
  const orphan = path.dirname(h.pendingInstall.program);
  const unrelated = path.join(h.root, 'data', 's-important');
  store.mkdirSync(unrelated);
  store.writeFileSync(keyFile(h, 'store.stage'), Buffer.from('/data/s-important\0'));
  store.writeFileSync(keyFile(h, 'store.install.result'), Buffer.alloc(4));
  const unlink = store.unlinkSync.bind(store);
  let denied = false;
  store.unlinkSync = file => {
    if (!denied && file.startsWith(orphan)) {
      denied = true;
      throw Object.assign(Error('injected cleanup failure'), { code: 'EIO' });
    }
    return unlink(file);
  };
  h = open();
  for (let i = 0; i < 20; ++i) h.tick();
  assert(denied && store.existsSync(orphan));
  stop(h);
  store.unlinkSync = unlink;
  h = open();
  await until(h, () => !store.existsSync(orphan));
  assert(store.existsSync(unrelated));
  store.rmdirSync(unrelated);
  stop(h);
  console.log('PASS incomplete/mismatched install, orphan recovery and failed cleanup retry');

  // Seed the private test volume between commit and Store restart. Avoid
  // exercising a huge HTTP transfer solely to reach pruning boundaries.
  offer('1.0.5', changed, second);
  h = await queue(all);
  const resources = h.pendingInstall.resources;
  h.completeInstall();
  store.writeFileSync(path.join(resources, 'too-big'), Buffer.alloc(32 * 1024 * 1024 + 1));
  for (let i = 0; i < 140; ++i)
    store.writeFileSync(path.join(resources, 'small-' + i), Buffer.from([i]));
  root = await recover();
  const kept = [...store.nodes].filter(([p, n]) => p.startsWith(root + path.sep) && !n.dir);
  assert.equal(kept.length, 128);
  assert(!store.existsSync(path.join(resources, 'too-big')));
  assert(kept.reduce((sum, [, n]) => sum + n.data.length, 0) <= 32 * 1024 * 1024);
  console.log('PASS 32 MiB / 128-file limits and partial retention');

  const atLimit = 'audio/' + 'x'.repeat(89);
  assert.equal(Buffer.byteLength(atLimit), 95);
  offer('1.0.6', changed, second, atLimit);
  root = await install([0, 2]);
  offer('1.0.7', changed, second, atLimit);
  root = await install([0]);
  console.log('PASS 95-byte resource destination and cache lookup');

  const staleDir = path.join(path.dirname(root), root.endsWith('0') ? 's-assets-1' : 's-assets-0');
  const readDir = store.readdirSync.bind(store), rmdir = store.rmdirSync.bind(store);
  for (const mode of ['child', 'gone', 'root', 'unlink']) {
    const child = path.join(staleDir, 'assets');
    store.mkdirSync(child, {recursive: true});
    let failures = 0;
    function missing() {
      ++failures;
      if (mode === 'gone') {
        rmdir(child);
        rmdir(staleDir);
      }
      throw Object.assign(Error('injected ENOENT'), {code: 'ENOENT'});
    }
    store.readdirSync = (p, ...args) =>
      mode !== 'unlink' && p === (mode === 'root' ? staleDir : child) ? missing() : readDir(p, ...args);
    store.rmdirSync = p => mode === 'unlink' && p === child ? missing() : rmdir(p);
    h = open();
    await until(h, () => failures && /STORE page/.test(logs(h)));
    for (let i = 0; i < 60; i++) h.tick();
    assert.equal(failures, 1, mode + ' must wait for user refresh');
    assert.equal(h.logs.filter(x => x.message.includes('STORE cleanup paused')).length, 1);
    assert(!h.pendingInstall && store.fds.size === 0);
    store.readdirSync = readDir;
    store.rmdirSync = rmdir;
    const before = catalogReads;
    tap(h, 110, 440);
    await until(h, () => catalogReads > before && !store.existsSync(staleDir));
    for (let i = 0; i < 12; i++) h.tick();
    assert.deepEqual(store.readFileSync(path.join(root, 'assets', atLimit)), changed);
    stop(h);
  }
  console.log('PASS persistent missing child, disappearing parent and refresh recovery');

  // A truncated path would name an existing, shorter sibling.
  const parent = path.join(staleDir, 'assets', 'b'.repeat(80));
  const child = 'y'.repeat(80);
  const prefix = '/data/' + path.basename(staleDir) + '/assets/' + path.basename(parent) + '/';
  const victim = path.join(parent, child.slice(0, 159 - prefix.length));
  store.mkdirSync(parent, {recursive: true});
  store.writeFileSync(path.join(parent, child), Buffer.from('long'));
  store.writeFileSync(victim, Buffer.from('short'));
  h = open();
  await until(h, () => /STORE page/.test(logs(h)));
  for (let i = 0; i < 20; i++) h.tick();
  assert.equal(store.readFileSync(victim).toString(), 'short');
  assert.equal(store.readFileSync(path.join(parent, child)).toString(), 'long');
  store.unlinkSync(path.join(parent, child));
  tap(h, 110, 440);
  await until(h, () => !store.existsSync(staleDir));
  assert.deepEqual(store.readFileSync(path.join(root, 'assets', atLimit)), changed);
  stop(h);
  console.log('PASS no deletion through truncated paths');
})().catch(error => {
  console.error(error.stack);
  if (active) console.error(logs(active));
  process.exitCode = 1;
}).finally(() => {
  if (active) stop(active);
  server.closeAllConnections();
  server.close();
});
