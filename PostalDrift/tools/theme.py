"""Validate the shipped game audio and its synchronized radio captions."""
from pathlib import Path
from hashlib import sha256
import argparse
import json
import os
import re
import shutil
import subprocess

root=Path(__file__).resolve().parents[1]
mp3=root/'res/snd/24.mp3'
caption=root/'src/theme.h'
cached=root/'../../aster-sim/.tools/desktop/ffmpeg.exe'
ff=os.getenv('FFMPEG') or shutil.which('ffmpeg') or str(cached)


def lyrics():
    lines=[]
    for line in (root/'docs/themeB.lrc').read_text(encoding='utf-8-sig').splitlines():
        match=re.fullmatch(r'\[(\d+):(\d+)\.(\d+)\](.*)',line)
        if not match:
            continue
        m,s,cs,text=match.groups()
        when=int(m)*60000+int(s)*1000+int(cs)*10
        assert not lines or when>lines[-1][0]
        lines.append((when,text))
    assert len(lines)==36 and lines[0][0]==0 and lines[-1][0]<209600
    body=['// From docs/themeB.lrc. Advance on the MP3 playback clock, including pauses.',
          '#pragma once','static const struct { int ms; const char *line; } song_lines[] = {']
    body.extend(f'    {{{ms}, {json.dumps(text,ensure_ascii=False)}}},' for ms,text in lines)
    return '\n'.join(body+['};',''])


def build(check=False):
    if sha256(mp3.read_bytes()).hexdigest() != '7a62d048837ba2b40ac3b6a62f2c50bf62fc5f8e337e449c00b1bea1c51d6d17':
        raise ValueError('Unexpected game audio track: res/snd/24.mp3')
    content=lyrics()
    if not check:
        caption.write_text(content,encoding='utf-8',newline='\n')
    assert caption.read_text(encoding='utf-8')==content
    samples=subprocess.check_output([ff,'-v','error','-xerror','-i',str(mp3),'-vn','-f','s16le','-'])
    duration=len(samples)/128000
    assert abs(duration-209.600)<.05
    assert mp3.stat().st_size<2600000
    print('Mandarin theme 24.mp3, %.3f seconds, %d bytes, 36 lyric cues'%(duration,mp3.stat().st_size))


if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--check',action='store_true')
    p.add_argument('--export',action='store_true',help='Copy the shipped game track and matching LRC to dist')
    options=p.parse_args()
    build(options.check)
    if options.export:
        destination=root/'dist'
        destination.mkdir(parents=True,exist_ok=True)
        for src in (mp3,root/'docs/themeB.lrc'):
            name=destination/('把夏天寄出去'+src.suffix)
            shutil.copyfile(src,name)
            assert name.read_bytes()==src.read_bytes()
