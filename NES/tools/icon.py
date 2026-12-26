"""Generate a small RGB565 cartridge emblem in Aster's ASTI format."""
from pathlib import Path
from struct import pack


def pixel(x, y):
    if x < 5 or x >= 43 or y < 5 or y >= 43 or x + y < 13 or x + y > 81:
        return 0x0E1426
    if x < 8 or x >= 40 or y < 8 or y >= 40:
        return 0x78F8D8
    if 12 <= x <= 35 and y >= 30:
        return 0x0E1426 if x % 4 > 1 or y < 33 else 0xFFBB62
    u, v = x - 24, y - 18
    d = u * u + v * v
    if abs(v + u // 3) < 2 and abs(u) <= 13:
        return 0xFFE4A5
    if d <= 69:
        return 0xFC6298 if u + v > 2 else 0xFF9DAB
    return 0x29315E


pixels = bytearray()
for y in range(48):
    for x in range(48):
        c = pixel(x, y)
        pixels += pack("<H", ((c >> 8) & 0xF800) | ((c >> 5) & 0x7E0) | ((c >> 3) & 31))

out = Path(__file__).resolve().parents[1] / "icon.bin"
out.write_bytes(pack("<4sHHHBBI", b"ASTI", 1, 48, 48, 3, 0, len(pixels)) + pixels)
