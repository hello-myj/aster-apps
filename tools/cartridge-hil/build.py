# SPDX-License-Identifier: GPL-3.0-or-later
"""Build a private, self-terminating NES cartridge probe in the ignored build tree."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import tomllib

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OUT = ROOT / 'build/cartridge-hil'
CART_SHA256 = '061d7ea8e364617c8bf69d937454ee6c003682b9fb01e50289a596881fa0b4b4'
REFERENCE_SHA256 = '7a29b77e45b4db51b15ce5a337cf97e81c1f58f04af6206d220deb0f078ae8f1'
SOAK_FRAMES = 216000
SOAK_INTERVAL = 3600
SOAK_WRAP = 144220  # First frame after uint32_t rollover in the pinned native trace.
SOAK_POINTS = sorted({600, *range(SOAK_INTERVAL, SOAK_FRAMES + 1, SOAK_INTERVAL),
                      *range(SOAK_WRAP - 3, SOAK_WRAP + 3)})
SOAK_SHA256 = 'a85648fe15b46f7e1b6f6af8cfcc1ecb38d1b36e087440e6e262e4bd7be3b842'


def options():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--system', choices=['nes'], default='nes')
    p.add_argument('--frames', type=int, default=600)
    p.add_argument('--mode', choices=['timing', 'verify', 'quiet', 'soak'], default='timing')
    p.add_argument('--series', type=str, default='', help='optional independent result directory name')
    p.add_argument('--sdk', type=Path, default=os.getenv('ASTER_SDK'))
    p.add_argument('--sim', type=Path, default=os.getenv('ASTER_SIM_ROOT') or None,
                   help='optionally test the finished packages against this ABI 5 simulator')
    p.add_argument('--roms', type=Path, default=os.getenv('ASTER_ROMS'))
    p.add_argument('--nes-ref', type=Path, default=os.getenv('ASTER_NES_REF') or None)
    args = p.parse_args()
    if not args.sdk:
        p.error('provide --sdk or ASTER_SDK')
    if args.series and (not args.series.isascii() or not args.series.replace('-', '').isalnum()):
        p.error('--series accepts only letters, digits and hyphens')
    if not 1 <= args.frames <= 0x7fffffff:
        p.error('--frames must be a positive signed 32-bit integer')
    if args.mode == 'verify' and args.frames > 600:
        p.error('the reference covers only 600 frames, use timing for longer runs')
    if args.mode == 'soak':
        if args.frames != SOAK_FRAMES or args.sim:
            p.error('soak requires --frames 216000 and no --sim or ASTER_SIM_ROOT')
        if not args.nes_ref:
            args.nes_ref = OUT / 'soak-host/reference.json'
    if not args.nes_ref:
        p.error('provide --nes-ref or ASTER_NES_REF')
    return args


def prepare(args, stage):
    cart = os.getenv('ASTER_NES_ROM')
    if not cart and not args.roms:
        raise SystemExit('provide --roms, ASTER_ROMS or ASTER_NES_ROM')
    data = (Path(cart) if cart else args.roms / 'nes/white-gate-3d.nes').read_bytes()
    if hashlib.sha256(data).hexdigest() != CART_SHA256:
        raise SystemExit('nes: unexpected local cartridge SHA-256')
    reference = json.loads(args.nes_ref.read_text('utf-8-sig'))
    hashes = reference['hashes']
    if hashlib.sha256(struct.pack('<600I', *hashes)).hexdigest() != REFERENCE_SHA256:
        raise SystemExit('nes: unexpected reference sequence SHA-256')

    source = ROOT / 'NES'
    src = source / 'src'
    config = tomllib.loads((source / 'app.toml').read_text('utf-8'))['app']
    app = {k: config[k] for k in ('version', 'abi', 'abi_min', 'aot', 'optimize', 'stack',
                                  'initial_memory', 'max_memory', 'heap', 'requires')}
    app.update(id='lab.p4.nes', name='P4 NES HIL', category='tool',
               supported_boards=['osptek-p4-st7102'], assets=['cart.nes'],
               permissions=[p for p in config['permissions'] if p != 'sd'],
               optional=config.get('optional', []), sources=[(HERE / 'guest.c').as_posix()])
    app['sources'].extend((src / name).as_posix() for name in ('demo.c', 'nes.c', 'ui.c'))
    build = {'includes': ['.', src.as_posix()],
             'defines': [f'HIL_FRAMES={args.frames}u',
                         f'HIL_VERIFY={int(args.mode == "verify")}',
                         f'HIL_QUIET={int(args.mode == "quiet")}']}
    if args.mode == 'soak':
        points = reference.get('soak', [])
        if ([p[0] for p in points] != SOAK_POINTS or
                hashlib.sha256(b''.join(struct.pack('<III', *p) for p in points)).hexdigest() != SOAK_SHA256):
            raise SystemExit('Unexpected hourly checks. Regenerate the reference with soak.py.')
        build['defines'].append(f'HIL_SOAK_INTERVAL={SOAK_INTERVAL}u')
        rows = ','.join(f'{{{n}u,{h}u,{cycles}u}}' for n, h, cycles in points)
        header = 'static const struct { uint32_t frame, hash, cycles; } hourly[] = {' + rows + '};\n'
    else:
        header = 'static const uint32_t expected[600] = {' + ','.join(f'{v}u' for v in hashes) + '};\n'
    with (stage / 'app.toml').open('w', encoding='utf-8') as fp:
        for section, values in [('app', app), ('build', build), ('sdk', {'target': 'riscv'})]:
            print(f'[{section}]', file=fp)
            for key, value in values.items():
                print(f'{key} = {json.dumps(value)}', file=fp)
    (stage / 'reference.h').write_text(header, 'ascii')
    (stage / 'cart.nes').write_bytes(data)


def main():
    args = options()
    sdk = args.sdk.resolve() / 'tools'
    out = OUT / args.series / f'{args.mode}-{args.frames}'
    if not out.resolve().is_relative_to(OUT):
        raise SystemExit('HIL workspace resolves outside the ignored build directory')
    out.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, ASTER_WORKSPACE=str(out))
    env.pop('ASTER_SIGN_KEY', None)
    with tempfile.TemporaryDirectory(dir=out) as temp:
        prepare(args, Path(temp))
        subprocess.run([sys.executable, '-B', sdk / 'build.py', temp, '--target', 'riscv', '--aot'],
                       check=True, env=env)
    package = out / 'dist/riscv/lab.p4.nes.ast'
    subprocess.run([sys.executable, '-B', sdk / 'verify_ast.py', '--target', 'riscv', package],
                   check=True, env=env)
    print(f'{package} sha256={hashlib.sha256(package.read_bytes()).hexdigest()}', flush=True)
    if args.sim:
        subprocess.run(['node', HERE / 'sim.cjs', args.sim, package, args.nes_ref, CART_SHA256,
                        str(args.frames), args.mode], check=True)


if __name__ == '__main__':
    main()
