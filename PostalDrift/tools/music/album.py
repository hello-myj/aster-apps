"""Export the 18 original instrumental masters as a separate lossless album."""
from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import os
import shutil
from tempfile import TemporaryDirectory
from zipfile import ZIP_STORED, ZipFile

import numpy as np

from score import LOCAL_FFMPEG, RATE, SONGS, WORK, Session, decode, run

ALBUM = WORK / 'PostalDrift-OST.zip'


def track(job):
    ff, location, i = job
    song = SONGS[i]
    song.validate()
    path = Path(location) / f'{i + 1:02} {song.name}.flac'
    master = Session(i, song).render()
    run(ff, '-f', 'f32le', '-ar', RATE, '-ac', 2, '-i', '-',
        '-metadata', 'title=' + song.name, '-metadata', 'artist=POSTAL DRIFT',
        '-metadata', 'album=弯道邮差 · 器乐原声', '-metadata', f'track={i + 1}/{len(SONGS)}',
        '-c:a', 'flac', '-sample_fmt', 's32', '-bits_per_raw_sample', 24,
        path, data=master.tobytes())
    # Include all channels and samples, not just the first decoded block.
    decoded = decode(ff, path)
    assert decoded.shape == master.shape
    error = float(np.max(np.abs(decoded - master)))
    assert error <= 2 ** -23
    return path, error


def album(ff, jobs):
    WORK.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=WORK) as tmp:
        output = Path(tmp) / ALBUM.name
        with ZipFile(output, 'w', ZIP_STORED) as archive, ProcessPoolExecutor(max_workers=jobs) as pool:
            for path, error in pool.map(track, [(ff, tmp, i) for i in range(len(SONGS))]):
                archive.write(path, path.name)
                print(f"{path.name}   max error {error:.3g}", flush=True)
        with ZipFile(output) as archive:
            assert len(archive.namelist()) == len(SONGS)
            assert archive.testzip() is None
        output.replace(ALBUM)
    print(f'{ALBUM}  {ALBUM.stat().st_size:,} bytes')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--ffmpeg', default=os.getenv('FFMPEG') or shutil.which('ffmpeg') or str(LOCAL_FFMPEG))
    parser.add_argument('-j', '--jobs', type=int, default=3)
    opts = parser.parse_args()
    album(opts.ffmpeg, opts.jobs)
