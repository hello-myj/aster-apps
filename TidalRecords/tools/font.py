"""Bake the subset of Noto Sans SC used in C strings as 4-bit glyph coverage."""
from pathlib import Path
from PIL import ImageFont
import re,os,struct
root=Path(__file__).resolve().parents[1]
chars=set(chr(i) for i in range(32,127))
for p in (root/'src').glob('*.[ch]'):
    for x in re.findall(r'"([^"\n]*)"',p.read_text(encoding='utf8')):
        chars.update(x)
data=bytearray(struct.pack('<I',len(chars)))
for c in sorted(chars):
    data.extend(struct.pack('<I',ord(c)))
for size in (18,24,32):
    f=ImageFont.truetype(os.environ.get('TIDAL_FONT','C:/Windows/Fonts/NotoSansSC-VF.ttf'),size)
    f.set_variation_by_axes([720 if size==18 else 840])
    for c in sorted(chars):
        mask,offset=f.getmask2(c,mode='L',anchor='ls')
        w,h=mask.size
        x,y=offset
        data.extend(struct.pack('<BBbbB',w,h,x,y,round(f.getlength(c))))
        a=bytes(mask)+b'\x00'
        data.extend((a[i]&240)|(a[i+1]>>4) for i in range(0,w*h,2))
assert len(data)<=420000 and len(chars)<=600
(root/'res/glyphs.bin').write_bytes(data)
print(len(chars),'characters',len(data),'bytes')
