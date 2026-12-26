# SPDX-License-Identifier: GPL-3.0-or-later
"""Cross-check the two simulator CRC sequences using the same engine and native GCC."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from prepare import HERE, OUT, PINS, stage


def main():
    if sys.byteorder != 'little':
        raise SystemExit('This probe uses little-endian RGB565')
    cartridge = Path(sys.argv[1]).read_bytes()
    if hashlib.sha256(cartridge).hexdigest() != '9522f3e7a89640616c5397cf259785a85839692df9099a6caf73cc8a422a80ec':
        raise SystemExit('Wrong local fixture')
    wasm = json.loads((OUT / 'wasm-results.json').read_text())
    binary = OUT / 'reference'
    with tempfile.TemporaryDirectory(dir=OUT) as directory:
        temp = Path(directory)
        for name in PINS:
            stage(name, temp, False)
        # Redirect only core allocations, leaving the host's C runtime alone.
        flags = ['-O2', '-fno-strict-aliasing', '-ffunction-sections', '-fdata-sections',
                 '-DNDEBUG', '-DHAVE_LOCALE', '-DCOLOR_16_BIT', '-DCOLOR_5_6_5',
                 '-DM_CORE_GBA', '-DDISABLE_THREADING', '-DMINIMAL_CORE=2',
                 '-I', temp / 'include', '-I', temp / 'src']
        redirects = ['-D' + fn + '=lab_' + fn for fn in ('malloc','free','calloc','realloc','time')]

        def compile_source(pair):
            i, source = pair
            obj = temp / f'obj{i}.o'
            cmd = ['gcc', *flags, *(redirects if i else []), '-c', source, '-o', obj]
            subprocess.run(cmd, check=True, env=dict(os.environ, TMPDIR=directory))
            return obj

        paths = [HERE / 'native.c', HERE / 'core.c', *(temp / f for f in PINS if f.endswith('.c'))]
        with ThreadPoolExecutor(max_workers=5) as pool:
            objects = list(pool.map(compile_source, enumerate(paths)))
        subprocess.run(['gcc', '-Wl,--gc-sections', *objects, '-lm', '-o', binary],
                       check=True, env=dict(os.environ, TMPDIR=directory))
    results = {}
    errors = 0
    for name in ('input', 'idle'):
        cmd = [binary, 'play'] if name == 'input' else [binary]
        data = subprocess.check_output(cmd, input=cartridge)
        frames = struct.unpack('<600I', data)
        results[name] = frames
        diff = [i for i, x in enumerate(frames) if wasm[name][i] != x]
        print(name, hashlib.sha256(data).hexdigest(), 'mismatches', len(diff), diff[:20])
        errors += len(diff)
    (OUT / 'native-results.json').write_text(json.dumps(results))
    if errors:
        raise SystemExit('Native and WASM frame sequences differ')


if __name__ == '__main__':
    main()
