# SPDX-License-Identifier: GPL-3.0-or-later
"""Run two uninterrupted NES hours on a little-endian host; save sparse checks."""
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from build import (CART_SHA256, HERE, OUT, REFERENCE_SHA256, ROOT, SOAK_FRAMES,
                   SOAK_POINTS, SOAK_SHA256, SOAK_WRAP)

BASE = 'd4657985e6619f4206eaadbaaa2854a543013142'
ROW = struct.Struct('<III')  # RGB565 FNV, cycles, PCM FNV


def replay(src, work, rom):
    exe = work / ('run.exe' if os.name == 'nt' else 'run')
    trace = work / 'trace.bin'
    subprocess.run([os.getenv('CC', 'cc'), '-std=c11', '-O3', '-Wall', '-Wextra', '-Werror',
                    '-I', src, HERE / 'soak.c', src / 'src/nes.c', '-o', exe], check=True)
    subprocess.run([exe, rom, trace], check=True)
    data = trace.read_bytes()
    if len(data) != SOAK_FRAMES * ROW.size:
        raise SystemExit('Incomplete trace')
    return data


def main():
    rom = Path(os.getenv('ASTER_NES_ROM', ''))
    if sys.byteorder != 'little' or not rom.is_file() or sha256(rom.read_bytes()).hexdigest() != CART_SHA256:
        raise SystemExit('Use a little-endian host and the pinned ASTER_NES_ROM')
    dest = OUT / 'soak-host'
    if dest.resolve() != dest:
        raise SystemExit('Refusing an indirect output directory')
    dest.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest) as tmp:
        old, new = Path(tmp) / 'old', ROOT / 'NES'
        for rel in ('src/nes.c', 'src/nes.h', 'tests/cartridge.c'):
            path = old / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(subprocess.check_output(['git', 'show', f'{BASE}:NES/{rel}'], cwd=ROOT))
        with ThreadPoolExecutor(max_workers=2) as pool:
            baseline = pool.submit(replay, old, old, rom)
            current = pool.submit(replay, new, Path(tmp), rom)
            before, after = baseline.result(), current.result()
    if before != after:
        i = next(i for i, (a, b) in enumerate(zip(before, after)) if a != b)
        raise SystemExit(f'Core mismatch at frame {1 + i // ROW.size}')

    def row(n):
        return ROW.unpack_from(before, (n - 1) * ROW.size)

    hashes = [row(i)[0] for i in range(1, 601)]
    if sha256(struct.pack('<600I', *hashes)).hexdigest() != REFERENCE_SHA256:
        raise SystemExit('First 600 frames differ from the pinned replay')
    wraps = [i for i in range(2, SOAK_FRAMES + 1) if row(i)[1] < row(i - 1)[1]]
    if wraps != [SOAK_WRAP]:
        raise SystemExit('Unexpected 32-bit cycle wrap sequence')
    sparse = [[i, *row(i)[:2]] for i in SOAK_POINTS]
    digest = sha256(b''.join(ROW.pack(*entry) for entry in sparse)).hexdigest()
    if digest != SOAK_SHA256:
        raise SystemExit('Sparse checkpoints differ from the pinned baseline')
    # The simulator sees submitted RGB565 and PCM, but not internal CPU cycles.
    outputs = sha256(b''.join(struct.pack('<II', h, pcm) for h, _, pcm in ROW.iter_unpack(before)))
    result = dict(hashes=hashes, soak=sparse, trace_sha256=sha256(before).hexdigest(),
                  outputs_sha256=outputs.hexdigest())
    (dest / 'reference.json').write_text(json.dumps(result) + '\n', encoding='ascii')
    print(json.dumps(dict(frames=SOAK_FRAMES, trace_sha256=result['trace_sha256'], sparse_sha256=digest,
                          checks=len(sparse), wrap_frame=wraps[0], final=sparse[-1])))


if __name__ == '__main__':
    main()
