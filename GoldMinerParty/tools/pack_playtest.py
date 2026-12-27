"""Bundle exactly the two local app builds, native launcher and room server."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import hashlib
import json
import tomllib

P = Path(__file__).resolve().parents[1]
APP = tomllib.loads((P / 'app.toml').read_text(encoding='utf-8-sig'))['app']
VERSION = APP['version']
PREFIX = 'GoldMinerParty-' + VERSION
OUT = P / 'dist' / (PREFIX + '-playtest.zip')


def files():
    for rel in ('Play.cmd', 'README.md', 'tools/play.cjs', 'assets/music/README.md',
                'server/party.wasm', 'server/bridge.c', 'server/index.cjs', 'server/game.cjs',
                'server/package.json', 'server/package-lock.json'):
        yield rel, P / rel
    for target in ('riscv', 'xtensa'):
        root = P / 'dist' / target
        package = root / (APP['id'] + '.ast')
        yield package.relative_to(P).as_posix(), package
        for f in sorted((root / 'resources').rglob('*')):
            if f.is_file():
                yield f.relative_to(P).as_posix(), f
    deps = P / 'server/node_modules/ws'
    want = json.loads((P / 'server/package.json').read_text())['dependencies']['ws']
    if json.loads((deps / 'package.json').read_text())['version'] != want:
        raise ValueError('Please run npm --prefix server ci before creating the playtest archive')
    for f in sorted(deps.rglob('*')):
        if f.is_file() and (f.suffix in ('.js', '.mjs') or f.name in ('LICENSE', 'package.json')):
            yield f.relative_to(P).as_posix(), f
    yield 'LICENSE', P.parent / 'LICENSE'
    yield 'notices/UPSTREAM.md', P.parent / 'GoldMiner/vendor/UPSTREAM.md'
    yield 'notices/GoldMiner-Rebirth-LICENSE.txt', P.parent / 'GoldMiner/vendor/upstream/LICENSE'
    yield 'notices/LICENSE-DejaVu.txt', P.parent / 'GoldMiner/vendor/fonts/LICENSE-DejaVu.txt'


def main():
    entries = list(files())
    with ZipFile(OUT, 'w', compression=ZIP_DEFLATED, compresslevel=7) as bundle:
        digests = []
        for rel, source in entries:
            data = source.read_bytes()
            if not data:
                raise ValueError(f'Empty input {rel}')
            digests.append(f'{hashlib.sha256(data).hexdigest()}  {rel}')
            bundle.writestr(PREFIX + '/' + rel, data)
        bundle.writestr(PREFIX + '/SHA256SUMS.txt', '\n'.join(digests) + '\n')
    with ZipFile(OUT) as archive:
        if len(archive.namelist()) != len(entries) + 1 or archive.testzip() is not None:
            raise ValueError('Invalid playtest zip')
    print(OUT, len(entries), 'files', OUT.stat().st_size, 'bytes')
    print('sha256', hashlib.sha256(OUT.read_bytes()).hexdigest())


if __name__ == '__main__':
    main()
