// SPDX-License-Identifier: GPL-3.0-or-later
// Build the repository's original NES diagnostic image for offline handoff.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const { execFileSync } = require('node:child_process');
const sdk = path.resolve(process.argv[2]), apps = path.resolve(__dirname, '../..');
const out = path.join(apps, 'build/files');
fs.mkdirSync(out, {recursive: true});
const tool = path.join(process.env.ASTER_WASI_SDK, 'bin',
  process.platform === 'win32' ? 'clang.exe' : 'clang');
const wasm = path.join(out, 'demo.wasm');
execFileSync(tool, ['--target=wasm32-unknown-unknown', '-Os', '-ffreestanding', '-nostdlib',
  '-I' + path.join(sdk, 'include'), '-I' + path.join(sdk, 'lib/aster'),
  '-Wl,--no-entry,--export=nes_demo,--export=__heap_base,--gc-sections',
  path.join(apps, 'NES/src/demo.c'), path.join(sdk, 'lib/aster/crt.c'), '-o', wasm]);
const mod = new WebAssembly.Module(fs.readFileSync(wasm));
const { nes_demo, memory, __heap_base } = new WebAssembly.Instance(mod).exports;
nes_demo(__heap_base.value);
const rom = Buffer.from(memory.buffer, __heap_base.value);
fs.writeFileSync(path.join(out, 'ORBIT.NES'), rom.subarray(0, 16 + rom[4] * 16384 + rom[5] * 8192));
