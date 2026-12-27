'use strict';
// Start the actual Store guest with a minimal, offline ABI 5 P4C5 host.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const ast = fs.readFileSync(process.argv[2] || 'AppStore/dist/riscv/aster.store.ast');
assert.equal(ast.toString('ascii', 0, 4), 'ASTP');
const offset = ast.readUInt32LE(20), length = ast.readUInt32LE(24);
const guest = new WebAssembly.Module(ast.subarray(offset, offset + length));
const official = 'https://aster-releases.obs.cn-south-1.myhuaweicloud.com/aster-source-v5.json';
const oldSource = official.replace('-v5.json', '.json');
const defaultSource = process.argv[3] || official; // Optional --server-url build.

function start(abi, expected, saved, source = defaultSource) {
  let memory;
  const logs = [];
  const word = (address, value) => memory.writeUInt32LE(value, address);
  const cstr = address => memory.subarray(address, memory.indexOf(0, address));
  const env = {
    strlen: p => cstr(p).length,
    strcmp: (a, b) => cstr(a).compare(cstr(b)),
    strncmp: (a, b, n) => cstr(a).subarray(0, n).compare(cstr(b).subarray(0, n)),
    strchr(p, c) {
      const index = cstr(p).indexOf(c);
      return index < 0 ? 0 : p + index;
    },
    aster_sys_call(route, a, b, c) {
      switch (route) {
        case 0x030103: // system_get_info
          assert.equal(memory.readUInt32LE(a), b);
          word(a + 8, abi);
          memory.write('esp-idf\0', a + 12);
          memory.write('osptek-p4-st7102\0', a + 28);
          word(a + 92, 3); // ASTER_ARCH_RISCV
          return 0;
        case 0x010102: return 1234; // monotonic clock
        case 0x010103: logs.push(memory.toString('utf8', b, b + c)); return 0;
        case 0x030105: assert.equal(a, 60); return 0;
        case 0x040101: return 0; // no installed apps
        default: assert.fail('Unexpected system route ' + route.toString(16));
      }
    },
    aster_storage_call(route, key, length, dest, capacity) {
      assert.equal(expected, 0);
      assert([0x08010d, 0x08010e].includes(route)); // kv_get, kv_delete
      if (route === 0x08010d && saved && memory.toString('utf8', key, key + length) === 'store.url') {
        const bytes = Buffer.from(saved);
        assert(bytes.length <= capacity);
        bytes.copy(memory, dest);
        return bytes.length;
      }
      return -6; // ASTER_ENOENT, no saved settings
    },
    aster_gfx_call(route, a, b, c) {
      assert.equal(expected, 0);
      switch (route) {
        case 0x090106: // display_get_info
          word(b + 44, 480);
          word(b + 48, 480);
          return 0;
        case 0x090107: // surface_create
          assert.equal(memory.readUInt32LE(a + 8), 480);
          word(c, 0x02000001);
          return 0;
        case 0x090109: // surface_acquire
          word(b + 12, 480);
          word(b + 16, 480);
          return 0;
        default: assert.fail('Unexpected graphics route ' + route.toString(16));
      }
    },
    aster_net_call: () => assert.fail('Unexpected network operation during initialization')
  };
  const app = new WebAssembly.Instance(guest, { env }).exports;
  memory = Buffer.from(app.memory.buffer);
  assert.equal(app.aster_app_init(), expected);
  const ready = 'STORE ready board=osptek-p4-st7102 target=riscv abi=' + abi;
  assert.equal(logs.some(line => line.includes(ready)), expected === 0);
  if (!expected) assert(logs.includes('STORE source=' + source), JSON.stringify(logs));
}

start(0x040700, -13); // ASTER_EABI
start(0x060000, -13);
start(0x050000, 0);
start(0x050100, 0);
for (const tail of ['', '\0']) {
  start(0x050000, 0, oldSource + tail, official);
  for (const address of [official, oldSource + '.bak', oldSource + '/', 'https://store.invalid/aster-source.json'])
    start(0x050000, 0, address + tail, address);
}
console.log('PASS Store WASM initialization on ABI 5.x and rejection of other major versions');
console.log('PASS Store source: default, exact migration with/without NUL, custom hosts and suffixes');
