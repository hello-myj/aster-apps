# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a private lab archive from a pinned subset of the mGBA engine."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import os
from pathlib import Path
import subprocess
import tarfile
import tempfile
import time
import urllib.request

HERE = Path(__file__).resolve().parent
OUT = HERE.parents[1] / 'build/gba-rom-lab'
MGBA_REV = '26b7884bc25a5933960f3cdcd98bac1ae14d42e2'
SYSROOT = '35172f7d2799485b15a46b1d87f50a585d915ec662080f005d99153a50888f08'
PINS = {name: digest for digest, name in
        (s.split() for s in (HERE / 'mgba.sha256').read_text('ascii').splitlines())}


def unpack(path, temp):
    if not path.is_file():
        raise SystemExit(f'Missing WASI SDK 24.0 sysroot archive: {path}')
    with path.open('rb') as src:
        if hashlib.file_digest(src, 'sha256').hexdigest() != SYSROOT:
            raise SystemExit('WASI SDK sysroot checksum mismatch')
        src.seek(0)
        with tarfile.open(fileobj=src, mode='r:gz') as tar:
            for member in tar:
                if member.isfile() and (member.name.startswith('wasi-sysroot-24.0/include/wasm32-wasi/')
                                        or member.name == 'wasi-sysroot-24.0/lib/wasm32-wasi/libc.a'):
                    tar.extract(member, temp, filter='data')
    return temp / 'wasi-sysroot-24.0'


def stage(name, temp, download):
    cache = OUT / 'mgba' / name
    if cache.is_file():
        data = cache.read_bytes()
    elif download:
        url = f'https://raw.githubusercontent.com/mgba-emu/mgba/{MGBA_REV}/{name}'
        for retry in range(7):
            try:
                with urllib.request.urlopen(url, timeout=40) as response:
                    data = response.read(2 * 1024 * 1024)
                break
            except OSError:
                if retry == 6:
                    raise
                time.sleep(retry + 1)
    else:
        raise SystemExit(f'Missing {cache}, populate the cache or pass --download')
    if hashlib.sha256(data).hexdigest() != PINS[name]:
        raise SystemExit(f'mGBA checksum mismatch: {name}')
    if not cache.is_file():
        cache.parent.mkdir(parents=True, exist_ok=True)
        cache.write_bytes(data)
    dest = temp / name
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_bytes(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sysroot', type=Path, default=OUT.parent / 'deps/wasi-sysroot-24.0.tar.gz')
    parser.add_argument('--download', action='store_true', help='fetch missing engine source files only')
    args = parser.parse_args()
    tools = Path(os.environ['ASTER_WASI_SDK']) / 'bin'
    exe = '.exe' if os.name == 'nt' else ''
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=OUT) as td:
        temp = Path(td)
        sysroot = unpack(args.sysroot, temp)
        with ThreadPoolExecutor(max_workers=6) as pool:
            list(pool.map(lambda name: stage(name, temp, args.download), PINS))
        paths = [HERE / 'core.c', *(temp / f for f in PINS if f.endswith('.c'))]

        def compile_source(pair):
            index, source = pair
            obj = temp / f'unit{index}.o'
            subprocess.run([
                tools / ('clang' + exe), '--target=wasm32-wasi', '--sysroot=' + str(sysroot),
                '-O2', '-DNDEBUG', '-DHAVE_LOCALE', '-DCOLOR_16_BIT', '-DCOLOR_5_6_5',
                '-DM_CORE_GBA', '-DDISABLE_THREADING', '-DMINIMAL_CORE=2', '-fno-strict-aliasing',
                '-fvisibility=hidden', '-ffunction-sections', '-fdata-sections',
                '-I', temp / 'include', '-I', temp / 'src', '-c', source, '-o', obj,
            ], check=True)
            return obj

        with ThreadPoolExecutor(max_workers=6) as pool:
            objects = list(pool.map(compile_source, enumerate(paths)))
        archive = temp / 'libgba.a'
        subprocess.run([tools / ('llvm-ar' + exe), 'rcs', archive, *objects], check=True)
        archive.replace(OUT / 'libgba.a')
        (sysroot / 'lib/wasm32-wasi/libc.a').replace(OUT / 'libc.a')
        print(f'mGBA {MGBA_REV}, {len(PINS)} files checked, {len(objects)} objects')


if __name__ == '__main__':
    main()
