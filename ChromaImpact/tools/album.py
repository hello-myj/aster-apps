"""Export local MP3s and matching LRC files without any Suno requests."""
from pathlib import Path
import shutil, json, re

root = Path(__file__).resolve().parents[1]
dest = root/'dist'/'OST'
dest.mkdir(parents=True, exist_ok=True)
credits = json.loads((root/'docs'/'credits.json').read_text(encoding='utf-8'))
src=(root/'src'/'lyrics.c').read_text(encoding='utf-8')
for i,(key,details) in enumerate(credits.items(),1):
    title=details['title']
    filename=f'{i:02d} {title}'
    raw=root/'build'/'vocals'/(key+'.mp3')
    if not raw.exists():
        raw=root/'res'/'audio'/(key+'.mp3')
    shutil.copyfile(raw,dest/(filename+'.mp3'))
    lines=[f'[ti:{title}]','[al:極彩夜行·重击]']
    table=src.split('Caption '+key+'[]={',1)[1].split('};',1)[0]
    for ms,_,line in re.findall(r'\{(\d+),(\d+),"([^"]+)"\}',table):
        stamp=int(ms)
        lines.append(f'[{stamp//60000:02d}:{(stamp//1000)%60:02d}.{stamp%1000//10:02d}]{line}')
    assert len(lines)>10
    (dest/(filename+'.lrc')).write_text('\n'.join(lines)+'\n',encoding='utf-8-sig')
shutil.copyfile(root/'docs'/'vocals.md',dest/'歌曲与歌词.md')
shutil.make_archive(str(root/'dist'/'ChromaImpact-OST'),'zip',dest)
