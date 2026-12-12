"""Create native 32k stereo MP3s from the four authorized Suno originals.
Keep the source exports outside version control in build/vocals/.
"""
import argparse
import os
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
ff = os.environ.get('FFMPEG', str(root.parents[1] / 'aster-sim/.tools/desktop/ffmpeg.exe'))
if not Path(ff).exists():
    ff='ffmpeg'
p=argparse.ArgumentParser()
p.add_argument('--source', type=Path, default=root/'build/vocals')
args=p.parse_args()
for name in ['neon','train','tower','dawn']:
    src=args.source/(name+'.mp3')
    out=root/'res/audio'/(name+'.mp3')
    if not src.exists():
        raise SystemExit('Missing local source: '+str(src))
    subprocess.run([ff,'-v','error','-y','-i',str(src),'-map','0:a:0','-map_metadata','-1',
        '-af','highpass=f=42,loudnorm=I=-16:TP=-1.8:LRA=9,aresample=32000',
        '-c:a','libmp3lame','-b:a','80k','-ac','2','-ar','32000','-write_xing','0',str(out)],check=True)
    print(name,out.stat().st_size,flush=True)
