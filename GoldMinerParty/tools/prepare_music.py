"""Convert the owner's two downloaded instrumental takes to Aster streaming MP3s."""
from pathlib import Path
import argparse
import json
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def convert(source, target, end, level):
    # Leave a short rest before the next downbeat for the file decoder restart.
    # Stereo -> mono first, then measure and set gain without crushing dynamics.
    out = ROOT / 'assets/music' / target
    out.parent.mkdir(parents=True, exist_ok=True)
    start = 0.11
    filters = (
        f'atrim=start={start}:end={end},asetpts=PTS-STARTPTS,'
        'pan=mono|c0=0.5*c0+0.5*c1,highpass=f=68,'
        f'afade=t=in:d=0.018,afade=t=out:st={end - start - .17:.3f}:d=0.17'
    )
    command = ['ffmpeg', '-hide_banner', '-nostdin', '-i', str(source), '-map', '0:a:0']
    measure = subprocess.run(command + ['-af', filters + ',loudnorm=print_format=json',
                                         '-f', 'null', '-'], check=True, stderr=subprocess.PIPE,
                             encoding='utf-8')
    stats = json.loads(measure.stderr[measure.stderr.rindex('{'):])
    gain = min(level - float(stats['input_i']), -5 - float(stats['input_tp']))
    subprocess.run(command + ['-loglevel', 'error', '-af', f'{filters},volume={gain:.2f}dB',
                              '-map_metadata', '-1', '-ar', '32000', '-ac', '1', '-c:a', 'libmp3lame',
                              '-b:a', '80k', '-write_xing', '0', '-id3v2_version', '0', '-y', str(out)],
                   check=True)
    print(target, out.stat().st_size, 'bytes', f'{gain:.2f} dB')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--shift', required=True, type=Path, help='131.4 BPM take')
    parser.add_argument('--room', required=True, type=Path, help='127.2 BPM take')
    args = parser.parse_args()
    convert(args.shift, 'party_shift.mp3', 43.82, -24)
    convert(args.room, 'party_room.mp3', 43.38, -22)
