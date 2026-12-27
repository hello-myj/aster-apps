"""Compose and verify Postal Drift's instrumental soundtrack. Python 3.10+."""
from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import os
import shutil
import subprocess

import numpy as np
from scipy import signal

from arrange import GROOVES, Session
from songs import SONGS
from synth import RATE, filt

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'res/snd'
WORK = ROOT / 'build/music'
LOCAL_FFMPEG = ROOT.parents[1] / 'aster-sim/.tools/desktop/ffmpeg.exe'


def cbr(i):
    # A little more coding headroom for the dense guitar and drum arrangements.
    return 112 if i in (0, 8, 9, 10, 11, 12, 13, 15) else 96


def run(ff, *args, data=None):
    return subprocess.run([ff, '-hide_banner', '-loglevel', 'error', '-xerror', '-y', *map(str, args)],
                          input=data, check=True, stdout=subprocess.PIPE).stdout


def encode(ff, mix, path, bitrate):
    run(ff, '-f', 'f32le', '-ar', RATE, '-ac', 2, '-i', '-',
        '-c:a', 'libmp3lame', '-b:a', f'{bitrate}k', '-compression_level', 1,
        '-id3v2_version', 0, '-write_xing', 1, path, data=mix.astype('<f4').tobytes())


def decode(ff, path):
    raw = run(ff, '-i', path, '-f', 'f32le', '-')
    return np.frombuffer(raw, '<f4').reshape(-1, 2)


def check_frames(path, kbps):
    raw = path.read_bytes()
    # At 32 kHz all constant-rate MPEG1 Layer III frames have integral length.
    width = 144000 * kbps // RATE
    assert len(raw) % width == 0 and len(raw) > width
    frames = np.frombuffer(raw, np.uint8).reshape(-1, width)
    assert np.all(frames[:, 0] == 255) and np.all(frames[:, 1] == 251)
    assert np.all(frames[:, 2] >> 1 == ({96: 7, 112: 8}[kbps] << 3) + 4)
    assert np.all(frames[:, 3] >> 6 != 3)
    return len(raw)


def rms(x):
    return np.sqrt(np.mean(x ** 2, dtype=np.float64))


def db(x):
    return 20 * np.log10(max(x, 1e-8))


def timing(x, song):
    # Check the energy immediately around notated kicks against the spaces
    # halfway to the next sixteenth. Catch tempo drift or displacement.
    low = filt(x.mean(axis=1), (55, 215), 'band')
    sixteenth = 15 * RATE / song.bpm
    starts = []
    bar = 0
    for part in song.parts:
        for i in range(len(part.changes.split())):
            groove = GROOVES[part.groove]
            starts += [round((16 * bar + p + (p % 2) * song.swing) * sixteenth)
                       for p in groove.kicks[i % 2]]
            bar += 1
    if not starts:
        return None
    def window(shift):
        indices = np.array(starts)[:, None] + np.arange(round(.058 * RATE)) + shift
        return rms(low[indices % len(low)])
    return db(window(0) / window(-round(sixteenth * .60)))


def verify(ff, i):
    song = SONGS[i]
    path = OUT / f'{i:02}.mp3'
    size = check_frames(path, cbr(i))
    x = decode(ff, path)
    n = round(song.seconds * RATE)
    assert len(x) == n, (i, len(x), n)
    bars = np.array_split(x, song.bars)
    quiet = min(db(rms(b)) for b in bars)
    peak = db(np.max(np.abs(signal.resample_poly(x, 4, 1, axis=0))))
    level = db(rms(x))
    cabin = db(rms(filt(x.mean(axis=1), (230, 7300), 'band')))
    corr = np.corrcoef(x.T)[0, 1]
    seam = db(np.max(np.abs(x[-1] - x[0])))
    pulse = timing(x, song)
    assert peak < -.3 and -23 < level < -12 and quiet > -31, (i, peak, level, quiet)
    assert cabin > -28 and .16 < corr < .99999 and seam < -37, (i, cabin, corr, seam)
    assert pulse is None or pulse > 0, (i, pulse)
    meter = f"{pulse:5.1f}" if pulse is not None else "    -"
    row = (f"{i:02}  {song.name:<7} {song.bpm:3} {song.bars:2}   {song.seconds:6.2f}  {size:7}  "
           f"{peak:5.1f}  {level:5.1f}  {cabin:5.1f}  {corr:.3f}  {seam:5.1f}  {meter}")
    return row, size


def render(job):
    ff, i, check = job
    song = SONGS[i]
    song.validate()
    if not check:
        mix = Session(i, song).render()
        encode(ff, mix, OUT / f'{i:02}.mp3', cbr(i))
    return verify(ff, i)


def montage(ff, ids):
    # Equal-power crossfades over excerpts, independent of the player.
    clip = 4 * RATE
    overlap = round(.31 * RATE)
    fade = np.sin(np.linspace(0, np.pi / 2, overlap))[:, None]
    out = np.zeros((len(ids) * (clip - overlap) + overlap, 2), dtype='<f4')
    for pos, i in enumerate(ids):
        x = decode(ff, OUT / f'{i:02}.mp3')
        start = round(RATE * 240 / SONGS[i].bpm * (8 if i in (1, 4, 7, 12, 16) else 0))
        excerpt = x[start:start + clip].copy()
        excerpt[:overlap] *= fade
        excerpt[-overlap:] *= fade[::-1]
        target = pos * (clip - overlap)
        out[target:target + clip] += excerpt * .82
    WORK.mkdir(exist_ok=True, parents=True)
    encode(ff, out, WORK / 'preview.mp3', 160)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('ids', nargs='*', type=int, help='Track numbers (default: all)')
    parser.add_argument('--ffmpeg', default=os.getenv('FFMPEG') or shutil.which('ffmpeg') or str(LOCAL_FFMPEG))
    parser.add_argument('--check', action='store_true', help='Verify without rendering')
    parser.add_argument('--preview', action='store_true', help='Write a short montage to build/music/preview.mp3')
    parser.add_argument('-j', '--jobs', type=int, default=3, help='Parallel tracks')
    opts = parser.parse_args()
    ids = opts.ids or list(range(len(SONGS)))
    if not set(ids).issubset(range(len(SONGS))) or opts.jobs < 1:
        parser.error("Invalid track or job count")
    if not opts.check:
        OUT.mkdir(exist_ok=True, parents=True)
    print("ID  Title   BPM bars  seconds   bytes   peak    RMS  mono   corr   seam   kick", flush=True)
    total = 0
    with ProcessPoolExecutor(max_workers=min(len(ids), opts.jobs)) as pool:
        for line, size in pool.map(render, [(opts.ffmpeg, i, opts.check) for i in ids]):
            print(line, flush=True)
            total += size
    print(f'{len(ids)} tracks, {sum(SONGS[i].seconds for i in ids):.2f} seconds, {total:,} bytes')
    assert total <= 14 * 1024 ** 2
    if opts.preview:
        montage(opts.ffmpeg, ids)
