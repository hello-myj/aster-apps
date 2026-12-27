"""Rebuild the portable room module when src/party.c or the layouts change."""
from pathlib import Path
import argparse
import hashlib
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def compile_room(check=False):
    import prepare
    prepare.prepare_levels()
    sys.path.insert(0, str(prepare.SDK / 'tools'))
    from build import find_clang

    out = ROOT / 'build/room/party.wasm'
    out.parent.mkdir(parents=True, exist_ok=True)
    command = [
        str(find_clang()), '--target=wasm32-unknown-unknown', '-std=c11',
        '-Oz', '-nostdlib', '-ffreestanding', '-mbulk-memory', '-fno-math-errno',
        '-Werror', '-Wall', '-Wextra', '-Wl,--no-entry', '-Wl,--strip-all',
        '-Wl,-z,stack-size=16384', '-Wl,--initial-memory=65536', '-Wl,--max-memory=65536',
        '-Isrc', '-Iport', 'src/party.c', 'server/bridge.c', '-o', str(out)
    ]
    subprocess.run(command, cwd=ROOT, check=True)
    blob = out.read_bytes()
    release = ROOT / 'server/party.wasm'
    if check:
        if not release.exists() or release.read_bytes() != blob:
            raise SystemExit('Different room module. Rebuild with the same WASI SDK and verify the diff.')
    elif not release.exists() or blob != release.read_bytes():
        release.write_bytes(blob)
    print('Room module', len(blob), 'bytes, sha256', hashlib.sha256(blob).hexdigest())


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='fail on a stale room module')
    compile_room(parser.parse_args().check)
