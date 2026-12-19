"""Repackage the December catalog's existing AOT binaries without rebuilding them.

Provide the extracted obs-20261203-system-fonts snapshot (blob-<sha256> files)
and an Aster SDK checkout. Only the five pinned device packages are accepted.
PAL for S3 retains its smaller, separately released engine and memory budget.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
import tempfile
import tomllib


ROOT = Path(__file__).resolve().parents[1]
SNAPSHOT = 'obs-20261203-system-fonts'
# Pin both input and output versions to avoid relabeling later source releases.
VARIANTS = [
    ('TouchTest', 'riscv', '1.0.2', '97a1fb7b11d90287fd92e75f05ab2255686a0b3147f230b88ebbda01c6bdc8b7'),
    ('TouchTest', 'xtensa', '1.0.2', '8a60ed756358cb3443072ff5d344bf6a014348e67dea7695196df09f63cc181f'),
    ('HiFiPlayer', 'riscv', '0.4.29', 'dd68e06375bc1c41adbfde476aeff011b7721395a324d3b220593bc6d4d8503f'),
    ('PAL', 'riscv', '0.13.1', 'ad7080bbc15cead7c642652f5baf66bc8c6e6f0e190ca7c2bbbb7c76914b3102'),
    ('PAL', 'xtensa', '0.12.4', '7a5e02ae3d90f07d477cffb9263fae1253bbe4f0e15bb1303a1d8ef61de91d0a'),
]


def section(package, pos):
    if pos == 64 and struct.unpack_from('<H', package, 6)[0] == 64:
        return b''
    start, size = struct.unpack_from('<II', package, pos)
    return package[start:start + size]


def refresh(snapshot, project, target, version, digest):
    import pack_ast
    import verify_ast

    root = ROOT / project
    app = tomllib.loads((root / 'app.toml').read_text(encoding='utf-8'))['app']
    if app['version'] != ('0.13.1' if project == 'PAL' else version):
        raise ValueError(f'{project}: source version changed, review the release inputs')
    source = snapshot / ('blob-' + digest)
    data = source.read_bytes()
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f'Unexpected contents for {source}')
    manifest = verify_ast.check(source, board=target)
    if manifest['id'] != app['id'] or manifest['target_id'] != target or not section(data, 28):
        raise ValueError(f'Wrong APP or architecture in {source}')
    manifest.update(version=version, description=app['description'])
    dest = root / 'dist' / target / (app['id'] + '.ast')
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        tmp = Path(tmp)
        (tmp / 'manifest.json').write_text(json.dumps(manifest), encoding='utf-8')
        (tmp / 'app.wasm').write_bytes(section(data, 20))
        (tmp / 'app.aot').write_bytes(section(data, 28))
        candidate = tmp / dest.name
        args = [
            '--manifest', str(tmp / 'manifest.json'), '--wasm', str(tmp / 'app.wasm'),
            '--aot', str(tmp / 'app.aot'), '--aot-target', manifest['aot_target'],
            '--icon', str(root / app['icon']), '-o', str(candidate),
        ]
        # Read the exact packaged assets, including the original text line endings.
        assets = section(data, 64)
        if assets:
            for i in range(struct.unpack_from('<H', assets, 6)[0]):
                name, start, size = struct.unpack_from('<III', assets, 16 + i * 12)
                relative = assets[name:assets.index(0, name)].decode('utf-8')
                item = tmp / f'asset-{i}'
                item.write_bytes(assets[start:start + size])
                args.extend(['--asset', f'{relative}={item}'])
        if pack_ast.main(args) != 0 or verify_ast.check(candidate, board=target) != manifest:
            raise ValueError(f'Invalid output manifest for {dest}')
        result = candidate.read_bytes()
        if any(section(data, pos) != section(result, pos) for pos in (20, 28, 64)):
            raise ValueError(f'Code or asset bytes changed in {dest}')
        if section(result, 40) != (root / app['icon']).read_bytes():
            raise ValueError(f'Icon mismatch in {dest}')
        if dest.exists() and dest.read_bytes() not in (data, result):
            raise FileExistsError(f'Refusing to overwrite an unrelated build: {dest}')
        candidate.replace(dest)
        print(dest.relative_to(ROOT), len(result), hashlib.sha256(result).hexdigest())


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk', type=Path, default=ROOT.parent / 'aster-sdk')
    parser.add_argument('--snapshot', type=Path,
                        default=ROOT.parent / 'aster-releases' / 'build' / SNAPSHOT)
    args = parser.parse_args()
    sys.path.insert(0, str(args.sdk / 'tools'))
    for variant in VARIANTS:
        refresh(args.snapshot, *variant)
