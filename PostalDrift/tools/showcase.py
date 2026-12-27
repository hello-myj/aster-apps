"""Ship a reproducible, earned, read-only starting point for sim-tour.cmd."""
from pathlib import Path
from struct import unpack
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED
import json
import zlib

root = Path(__file__).resolve().parents[1]
src = root / 'build/qa'
out = root / 'examples/roadbook.zip'


def validate(raw):
    assert int.from_bytes(raw[-4:], 'little') == zlib.crc32(raw[:-4])


def pack():
    raw = (src/'complete.sav').read_bytes()
    validate(raw)
    words = unpack('<214I', raw)
    assert words[2] == 36 and sum(words[24:78]) == 162
    assert words[132:138] == (3,) * 6 and words[138] == 3
    checks = json.loads((src/'replays.json').read_text())
    assert len(checks) == 54
    members = {}
    for i, info in enumerate(checks):
        f = src/'recordings'/f'long-{i+1:02d}.pdr'
        data = f.read_bytes()
        validate(data)
        assert int.from_bytes(data[4:8], 'little') == info['route'] == i
        assert int.from_bytes(data[16:20], 'little') == words[78+i] == info['centis']
        members[f.name] = data
    # Write the save last, after validating every optional reel.
    members['station-b.sav' if words[1] & 1 else 'station-a.sav'] = raw
    out.parent.mkdir(exist_ok=True)
    with ZipFile(out, 'w') as z:
        for name, data in members.items():
            z.writestr(ZipInfo(name), data, compress_type=ZIP_DEFLATED, compresslevel=9)
    with ZipFile(out) as z:
        assert z.testzip() is None
    print(out, len(members), 'files,', out.stat().st_size, 'bytes')


def install(folder):
    # This function is only called in the alternate simulator state. Never
    # reset a previously played session, even if one slot was interrupted.
    if any(folder.glob('station-*.sav')):
        return
    names = {f'long-{i+1:02d}.pdr' for i in range(54)}
    with ZipFile(out) as z:
        slots = set(z.namelist()) - names
        if slots not in ({'station-a.sav'}, {'station-b.sav'}) or len(z.namelist()) != 55:
            raise ValueError('Unexpected showcase layout')
        folder.mkdir(parents=True, exist_ok=True)
        for name in sorted(names)+list(slots):
            if z.getinfo(name).file_size > 37000:
                raise ValueError('Invalid showcase record')
            raw = z.read(name)
            validate(raw)
            (folder/name).write_bytes(raw)


if __name__ == '__main__':
    pack()
