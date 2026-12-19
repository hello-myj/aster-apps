'use strict';
// Real Store WASM against an immutable static source with opaque hosting ETags.
const fs = require('node:fs'),
  path = require('node:path'),
  http = require('node:http'),
  crypto = require('node:crypto'),
  assert = require('node:assert/strict');
const { Host } = require('../../../aster-sim/src/host'),
  { loadPackage } = require('../../../aster-sim/src/package'),
  { MemoryFS } = require('../../../aster-sim/src/memory-fs');
const pkg = loadPackage(
  path.resolve(process.argv[2] || 'AppStore/build/sim/riscv/dist/riscv/aster.store.ast')
);
const programPath = path.resolve('TouchTest/dist/riscv/aster.touchtest.ast'),
  program = fs.readFileSync(programPath),
  app = loadPackage(programPath);
const resource = Buffer.alloc(65536, 37),
  payloads = [program, resource],
  release = '1'.repeat(64);
const digest = data => crypto.createHash('sha256').update(data).digest('hex');
let base, mode, hits, extendedHits, tiers;
const views = [
  { id: 0, abi: 0x040300, features: 0 },
  { id: 1000, abi: 0x040300, features: 0 },
  { id: 47, abi: 0x040700, features: (1 << 15) | (1 << 20) | (1 << 23) },
  { id: 46, abi: 0x040600, features: (1 << 5) | (1 << 23) }
];
const tierCases = {
  'good-47': [0x040700, [5, 23], '47'],
  'good-46': [0x040600, [5, 23], '46'],
  'good-45': [0x040500, [5, 23], 'extended'],
  'good-missing-features': [0x040700, [], 'base'],
  'good-missing-capture': [0x040600, [23], 'extended'],
};
const metadata = () => ({
  id: app.manifest.id,
  version: app.manifest.version,
  release,
  boards: [mode === 'wrong-board' ? 'wrong' : 'aster.simulator'],
  target: 'wasm',
  abi_min: [4, 1, 0],
  requires: mode === 'good-media' ? ['display', 'touch', 'media-player']
    : mode === 'good-47' ? ['display', 'touch', 'network', 'websocket']
    : mode === 'good-46' ? ['display', 'touch', 'audio-in']
    : ['display', 'touch'],
  screens: [[480, 480]]
});
const server = http.createServer((req, res) => {
  const url = new URL(req.url, 'http://localhost');
  res.setHeader('Content-Type', 'application/json');
  if (url.pathname === '/aster-source.json') {
    res.end(
      JSON.stringify({ schema: 1, kind: 'aster-static-source', base_url: base + '/release-one' })
    );
    return;
  }
  const extended = url.pathname.endsWith('/catalog-extended-aster.simulator-wasm-0.json');
  const tier = url.pathname.match(/\/catalog-v(\d+)-aster\.simulator-wasm-0\.json$/);
  if (tier || extended || url.pathname.endsWith('/catalog-aster.simulator-wasm-0.json')) {
    tiers.push(tier ? tier[1] : extended ? 'extended' : 'base');
    if (extended) extendedHits++;
    res.end(
      JSON.stringify({
        schema: 1,
        board: 'aster.simulator',
        target: 'wasm',
        ...(!extended && ['good-media', 'good-no-media'].includes(mode)
          ? { extended_abi: 0x040100, extended_features: 1 << 23 }
          : {}),
        // Repeat these on the selected page to guard against redirect loops.
        ...(tierCases[mode] ? {catalog_views: views, extended_abi: 0x040500, extended_features: 1 << 23} : {}),
        total: mode === 'good-media' && !extended ? 0 : 1,
        next: -1,
        items: mode === 'good-media' && !extended ? [] : [
          {
            ...metadata(),
            name: '静态资源测试',
            description: '独立资源',
            permissions: [],
            bytes: program.length + resource.length,
            file_count: 2
          }
        ]
      })
    );
    return;
  }
  if (url.pathname.endsWith(`/manifest-${release}-0.json`)) {
    res.end(
      JSON.stringify({
        schema: 1,
        ...metadata(),
        total: 2,
        next: -1,
        files: payloads.map((data, index) => ({
          index,
          role: index ? 'resource' : 'package',
          path: index ? 'pattern.bin' : 'package.ast',
          bytes: data.length,
          sha256: digest(data)
        }))
      })
    );
    return;
  }
  const match = url.pathname.match(/\/blob-([a-f0-9]{64})$/);
  if (match) {
    hits++;
    const index = payloads.findIndex(data => digest(data) === match[1]);
    assert(index >= 0);
    const data = payloads[index],
      range = /^bytes=(\d+)-(\d+)$/.exec(req.headers.range || '');
    assert(range);
    assert.equal(req.headers['if-range'], undefined);
    const start = +range[1],
      end = +range[2];
    const body = Buffer.from(data.subarray(start, end + 1));
    if (mode === 'corrupt' && index === 1) body[0] ^= 1;
    res.writeHead(206, {
      'Content-Type': 'application/octet-stream',
      'Content-Length': body.length,
      'Content-Range': `bytes ${start}-${end}/${data.length}`,
      ETag: '"opaque-hosting-etag"'
    });
    res.end(body);
    return;
  }
  res.writeHead(404);
  res.end();
});
const delay = () => new Promise(r => setTimeout(r, 5));
const tap = (h, x, y) => {
  h.input({ type: 'touch', action: 1, x, y });
  h.input({ type: 'touch', action: 3, x, y });
};
(async () => {
  await new Promise(r => server.listen(0, '127.0.0.1', r));
  base = `http://127.0.0.1:${server.address().port}`;
  for (mode of ['good', 'good-legacy-url', 'good-busy', 'good-media', 'good-no-media',
                ...Object.keys(tierCases), 'wrong-board', 'corrupt']) {
    hits = extendedHits = 0;
    tiers = [];
    const catalog = [pkg],
      memoryStorage = new MemoryFS();
    const h = new Host(pkg, {
      width: 480,
      height: 480,
      network: true,
      noAudio: true,
      catalog,
      memoryStorage
    });
    if (mode === 'good-media') h.features.add(23);
    if (tierCases[mode]) {
      const [abi, features] = tierCases[mode];
      for (const bit of features) h.features.add(bit);
      const imports = h.imports.bind(h);
      h.imports = () => {
        const env = imports(), info = env.aster_system_get_info;
        env.aster_system_get_info = (p, n) => {
          const result = info(p, n);
          if (!result) h.u32(p + 8, abi);
          return result;
        };
        return env;
      };
    }
    if (mode === 'good-busy') {
      const open = h.netabi.open.bind(h.netabi);
      let attempts = 0;
      h.netabi.open = (...args) => (++attempts <= 3 ? [-5, -11, -15][attempts - 1] : open(...args));
    }
    h.storageFs.writeFileSync(
      path.join(h.root, 'kv', Buffer.from('store.url').toString('hex')),
      Buffer.from(base + '/aster-source.json' + (mode === 'good-legacy-url' ? '' : '\0'))
    );
    try {
      h.start();
      for (let i = 0; i < 80; i++) {
        h.tick();
        await delay();
      }
      tap(h, 425, 135);
      const end = Date.now() + 15000;
      while (
        Date.now() < end &&
        !h.pendingInstall &&
        !h.logs.some(x => x.message.includes('STORE FAIL'))
      ) {
        h.tick();
        await delay();
      }
      if (mode.startsWith('good')) {
        assert(h.pendingInstall, JSON.stringify(h.logs));
        if (tierCases[mode]) {
          const name = tierCases[mode][2];
          assert.deepEqual(tiers, name === 'base' ? ['base'] : ['base', name], mode);
        } else assert.equal(extendedHits, mode === 'good-media' ? 1 : 0);
        assert.equal(hits, 2);
        h.stop();
        h.completeInstall();
        assert.deepEqual(
          catalog.find(x => x.manifest.id === app.manifest.id).assets.get('pattern.bin'),
          resource
        );
      } else {
        assert(!h.pendingInstall);
        assert(
          h.logs.some(x => x.message.includes('STORE FAIL')),
          JSON.stringify(h.logs)
        );
        assert.equal(hits, mode === 'wrong-board' ? 0 : 2);
      }
    } finally {
      h.stop();
    }
  }
  console.log(
    'PASS static source: ABI/feature views and legacy fallback, pinned release, package/resource install and corruption checks'
  );
})()
  .catch(e => {
    console.error(e);
    process.exitCode = 1;
  })
  .finally(() => server.close());
