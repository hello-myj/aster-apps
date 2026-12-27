"""Compile Chinese and Latin captions to seekable 2-bit Noto Sans SC glyphs."""
from pathlib import Path
import os
import re
import struct
from PIL import ImageFont

root = Path(__file__).resolve().parents[1]
chars = set(chr(i) for i in range(32, 127))
for p in sorted((root/'src').glob('*.[ch]')):
    for s in re.findall(r'"([^"\n]*)"', p.read_text(encoding='utf-8')):
        chars.update(s)
chars = sorted(chars)
sizes = ((15, 720), (19, 740), (25, 860))
data = bytearray(struct.pack('<II', len(chars), 0)) + bytearray(16*len(chars))
for i, c in enumerate(chars):
    struct.pack_into('<I', data, 8 + 16*i, ord(c))
for j, (height, weight) in enumerate(sizes):
    font = ImageFont.truetype(os.environ.get('POSTAL_FONT', 'C:/Windows/Fonts/NotoSansSC-VF.ttf'), height)
    font.set_variation_by_axes([weight])
    for i, c in enumerate(chars):
        struct.pack_into('<I', data, 12 + 16*i + 4*j, len(data))
        mask, (x, y) = font.getmask2(c, mode='L', anchor='ls')
        w, h = mask.size
        data.extend(struct.pack('<BBbbB', w, h, x, y, round(font.getlength(c))))
        a = bytes(mask) + bytes(3)
        data.extend((a[t] & 192) | ((a[t+1] & 192) >> 2) |
                    ((a[t+2] & 192) >> 4) | (a[t+3] >> 6) for t in range(0, w*h, 4))
struct.pack_into('<I', data, 4, len(data))
assert len(data) <= 786432, len(data)
(root/'res/font.bin').write_bytes(data)
print(len(chars), 'characters,', len(data), 'bytes')
