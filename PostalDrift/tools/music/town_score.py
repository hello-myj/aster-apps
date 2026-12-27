"""Build and verify town cues 18–23, with optional 24-track preview and album."""
from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import os
import shutil
from tempfile import TemporaryDirectory
from zipfile import ZIP_STORED, ZipFile

import numpy as np
from scipy import signal

from score import (LOCAL_FFMPEG, OUT, ROOT, WORK, RATE, SONGS, Session, check_frames,
                   db, decode, encode, filt, rms, run, timing)
from town_band import TownBand
from town_charts import TOWNS

ALL = (*SONGS, *TOWNS)
TOWN_IDS = range(18, 24)
ALBUM = WORK / 'PostalDrift-OST-24.zip'
COVER = ROOT / 'art/album.png'


def master(i):
    ALL[i].validate()
    return (TownBand if i in TOWN_IDS else Session)(i, ALL[i]).render()


def verify(ff, i, path):
    song = ALL[i]
    size = check_frames(path, 96)
    data = decode(ff, path)
    expected = round(RATE * song.seconds)
    assert data.shape == (expected, 2) and 35 * RATE <= expected <= 54 * RATE
    peak = db(abs(signal.resample_poly(data, 4, 1, axis=0)).max())
    level = db(rms(data))
    cabin = db(rms(filt(data.mean(axis=1), (230, 7300), 'band')))
    stereo = np.corrcoef(data.T)[0, 1]
    seam = db(abs(data[0] - data[-1]).max())
    kick = timing(data, song)
    assert peak < -.3 and -23 < level < -12 and cabin > -28, (i, peak, level, cabin)
    assert all(db(rms(bar)) > -31 for bar in np.array_split(data, song.bars))
    assert .16 < stereo < .99999 and seam < -37 and kick > 0, (i, stereo, seam, kick)
    line = (f"{i:02}  {song.name}  {song.bpm:3}  {song.bars:2}  {round(song.seconds * 1000):5}  "
            f"{size:7}  {peak:5.1f}  {level:5.1f}  {cabin:5.1f}  {stereo:.3f}  {seam:5.1f}  {kick:4.1f}")
    return line, size


def render(job):
    ff, i, check = job
    if i not in TOWN_IDS:
        raise ValueError("Only town tracks can be rebuilt with this tool.")
    ALL[i].validate()
    final = OUT / f'{i:02}.mp3'
    if check:
        return verify(ff, i, final)
    with TemporaryDirectory(dir=WORK) as folder:
        path = Path(folder) / final.name
        encode(ff, master(i), path, 96)
        result = verify(ff, i, path)
        path.replace(final)
        return result


def preview(ff, ids, filename):
    # The stand-alone preview follows the same order as the in-game radio.
    bars = [0, 8, 0, 0, 0, 0, 0, 8, 4, 0, 4, 0, 4, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]
    clip = RATE * 4
    overlap = round(RATE * .31)
    fade = np.sin(np.linspace(0., np.pi / 2, overlap))[:, None]
    stride = clip - overlap
    mix = np.zeros((len(ids) * stride + overlap, 2), dtype='<f4')
    for j, i in enumerate(ids):
        pos = round(bars[i] * 240 * RATE / ALL[i].bpm)
        data = decode(ff, OUT / f'{i:02}.mp3')[pos:pos + clip].copy()
        data[:overlap] *= fade
        data[-overlap:] *= fade[::-1]
        mix[j * stride:j * stride + clip] += .82 * data
    encode(ff, mix, filename, 160)
    actual = decode(ff, filename)
    assert actual.shape == mix.shape and abs(actual).max() < 1.
    print(f'{filename.name}  {len(mix) / RATE:.2f} seconds')


def lossless(job):
    ff, folder, i = job
    song = ALL[i]
    path = Path(folder) / f'{i + 1:02} {song.name}.flac'
    x = master(i)
    pic = Path(folder) / 'cover.jpg'
    run(ff, '-f', 'f32le', '-ar', RATE, '-ac', 2, '-i', '-', '-i', pic,
        '-map', '0:a', '-map', '1:v', '-c:v', 'copy', '-disposition:v', 'attached_pic',
        '-metadata:s:v', 'comment=Cover (front)', '-metadata:s:v', 'title=弯道邮差',
        '-metadata', 'title=' + song.name, '-metadata', 'artist=POSTAL DRIFT',
        '-metadata', 'album=弯道邮差 · 器乐原声', '-metadata', f'track={i + 1}/{len(ALL)}',
        '-c:a', 'flac', '-sample_fmt', 's32', '-bits_per_raw_sample', 24, path, data=x.tobytes())
    decoded = decode(ff, path)
    assert decoded.shape == x.shape
    err = float(np.max(np.abs(decoded - x)))
    assert err <= 2 ** -23
    # The cover is a FLAC PICTURE block. Extract and compare its actual bytes.
    embedded = run(ff, '-i', path, '-map', '0:v:0', '-c:v', 'copy', '-f', 'image2pipe', '-')
    assert embedded == pic.read_bytes()
    game = decode(ff, OUT / f'{i:02}.mp3')
    corr = np.corrcoef(decoded.ravel(), game.ravel())[0, 1]
    assert corr > .98, (song.name, corr)
    return path, err, corr


def album(ff, jobs):
    with TemporaryDirectory(dir=WORK) as folder:
        output = Path(folder) / ALBUM.name
        # Keep the original PNG in the archive, and attach a JPEG at the
        # original resolution to each track for ordinary audio players.
        run(ff, '-i', COVER, '-frames:v', 1, '-q:v', 4, '-pix_fmt', 'yuvj444p', Path(folder) / 'cover.jpg')
        with ZipFile(output, 'w', ZIP_STORED) as z, ProcessPoolExecutor(max_workers=jobs) as pool:
            z.write(COVER, 'cover.png')
            tasks = [(ff, folder, i) for i in range(len(ALL))]
            for path, err, corr in pool.map(lossless, tasks):
                z.write(path, path.name)
                print(f"{path.name}   max error {err:.3g}   asset correlation {corr:.6f}", flush=True)
        with ZipFile(output) as z:
            assert z.read('cover.png') == COVER.read_bytes()
            assert len(z.namelist()) == len(ALL) + 1 and z.testzip() is None
        output.replace(ALBUM)
    print(f'{ALBUM}  {ALBUM.stat().st_size:,} bytes')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('ids', nargs='*', type=int, help='Track numbers 18 through 23 (default: all six)')
    parser.add_argument('--ffmpeg', default=os.getenv('FFMPEG') or shutil.which('ffmpeg') or str(LOCAL_FFMPEG))
    parser.add_argument('--check', action='store_true', help='Check existing MP3s without overwriting them')
    parser.add_argument('--preview', action='store_true', help='Export 24-track and town-only MP3 samplers')
    parser.add_argument('--album', action='store_true', help='Export a separate 24-track FLAC archive with cover art')
    parser.add_argument('-j', '--jobs', type=int, default=3)
    opts = parser.parse_args()
    ids = opts.ids or TOWN_IDS
    if not set(ids) <= set(TOWN_IDS) or len(ids) != len(set(ids)) or opts.jobs < 1:
        parser.error("Use distinct numbers 18 to 23 and a positive job count.")
    if not opts.check:
        OUT.mkdir(exist_ok=True, parents=True)
    if not opts.check or opts.preview or opts.album:
        WORK.mkdir(exist_ok=True, parents=True)
    print("ID  Title    BPM bars  ms     bytes    peak    RMS    mono  corr   seam  kick", flush=True)
    total = 0
    with ProcessPoolExecutor(max_workers=min(len(ids), opts.jobs)) as pool:
        for row, size in pool.map(render, [(opts.ffmpeg, i, opts.check) for i in ids]):
            print(row, flush=True)
            total += size
    assert total <= 3 * 1024 ** 2
    print(f'{len(ids)} tracks, {sum(ALL[i].seconds for i in ids):.3f} seconds, {total:,} bytes')
    if opts.preview:
        preview(opts.ffmpeg, range(len(ALL)), WORK / 'preview-24.mp3')
        preview(opts.ffmpeg, TOWN_IDS, WORK / 'towns.mp3')
    if opts.album:
        album(opts.ffmpeg, opts.jobs)
