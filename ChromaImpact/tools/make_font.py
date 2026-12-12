"""Bake the game font from Fusion Pixel 12px (SIL OFL 1.1).

Reads the BDF straight out of the upstream zip, collects every character the
game can display (all project sources plus printable ASCII and common CJK
punctuation) and writes assets/font.bin.

Format (little endian):

    0   char[4] "CNWF"
    4   u16 version (1)
    6   u16 glyph width
    8   u16 glyph height
    10  u16 reserved
    12  u32 count
    16  u32 index offset
    20  u32 data offset
    24  u32 bytes per glyph
    28  u32 reserved
    32  index: count * 8 bytes
             u32 codepoint
             u16 glyph index
             u8  advance (pixels)
             u8  reserved
    ..  data: glyph bitmaps, MSB first, row major
"""

from __future__ import annotations

import argparse
import json
import struct
import zipfile
from pathlib import Path

DEFAULT_ZIP = (Path(__file__).resolve().parents[2] / "PAL/port/font-sources" /
                   "fusion-pixel-font-12px-monospaced-bdf-v2026.07.20.zip")
DEFAULT_MEMBER = "fusion-pixel-12px-monospaced-zh_hans.bdf"

# The script is normally run from anywhere, so resolve the project root from
# this file instead of the current directory. Scanning the wrong directory
# silently produced an ASCII-only font once; refuse to bake that again.
ROOT = Path(__file__).resolve().parents[1]

ASCII = "".join(chr(c) for c in range(0x20, 0x7F))
EXTRA = "·…—–「」『』《》〈〉！？，。、：；（）［］｛｝％＋－×÷／＼｜～＠＃＄＆＊＝＜＞"
EXTRA += "←→↑↓★☆♪♥◆◇■□▲△▼▽●○◎※→⇒"


def collect_characters(paths: list[Path]) -> set[str]:
    chars = set(ASCII) | set(EXTRA)
    for root in paths:
        if not root.exists():
            continue
        files = [root] if root.is_file() else sorted(root.rglob("*"))
        for path in files:
            if path.suffix.lower() not in {".c", ".h", ".json", ".txt", ".md"}:
                continue
            try:
                text = path.read_text(encoding="utf-8")
            except (UnicodeDecodeError, OSError):
                continue
            for ch in text:
                if ord(ch) >= 0x20 and ch not in "\r\n\t":
                    chars.add(ch)
    return chars


def parse_bdf(stream) -> tuple[dict[int, tuple[int, int, int, int, int, list[int]]], int, int, int]:
    """Return (glyphs, cell_w, cell_h, ascent).

    glyphs[codepoint] = (bbx_w, bbx_h, xoff, yoff, advance, rows)
    """
    glyphs: dict[int, tuple[int, int, int, int, int, list[int]]] = {}
    cell_w = cell_h = ascent = 0
    codepoint = None
    advance = 0
    bbx = (0, 0, 0, 0)
    rows: list[int] = []
    in_bitmap = False
    for raw in stream:
        line = raw.decode("latin-1").strip()
        if line.startswith("FONTBOUNDINGBOX"):
            parts = line.split()
            cell_w, cell_h = int(parts[1]), int(parts[2])
        elif line.startswith("FONT_ASCENT"):
            ascent = int(line.split()[1])
        elif line.startswith("ENCODING"):
            codepoint = int(line.split()[1])
        elif line.startswith("DWIDTH"):
            advance = int(line.split()[1])
        elif line.startswith("BBX"):
            parts = line.split()
            bbx = (int(parts[1]), int(parts[2]), int(parts[3]), int(parts[4]))
        elif line == "BITMAP":
            in_bitmap = True
            rows = []
        elif line == "ENDCHAR":
            if codepoint is not None and codepoint >= 0:
                glyphs[codepoint] = (*bbx, advance, rows)
            codepoint = None
            in_bitmap = False
        elif in_bitmap:
            rows.append(int(line, 16) if line else 0)
    return glyphs, cell_w, cell_h, ascent


def rasterise(glyph, cell_w: int, cell_h: int, ascent: int) -> bytes:
    bbx_w, bbx_h, xoff, yoff, _advance, rows = glyph
    bits = [[0] * cell_w for _ in range(cell_h)]
    top = ascent - (yoff + bbx_h)
    row_bytes = (bbx_w + 7) // 8
    for ry in range(bbx_h):
        value = rows[ry] if ry < len(rows) else 0
        for rx in range(bbx_w):
            if value & (1 << (row_bytes * 8 - 1 - rx)):
                x = xoff + rx
                y = top + ry
                if 0 <= x < cell_w and 0 <= y < cell_h:
                    bits[y][x] = 1
    out = bytearray()
    for y in range(cell_h):
        for x in range(0, cell_w, 8):
            byte = 0
            for bit in range(8):
                if x + bit < cell_w and bits[y][x + bit]:
                    byte |= 1 << (7 - bit)
            out.append(byte)
    return bytes(out)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--zip", default=str(DEFAULT_ZIP))
    parser.add_argument("--member", default=DEFAULT_MEMBER)
    parser.add_argument("--scan", nargs="*", default=None,
                        help="files/directories scanned for used characters "
                             "(default: the project's src/ and data/)")
    parser.add_argument("-o", "--out", default=None)
    parser.add_argument("--manifest", default=None)
    args = parser.parse_args()

    scan = args.scan if args.scan else [str(ROOT / "src")]
    for entry in scan:
        if not Path(entry).exists():
            raise SystemExit(f"scan path does not exist: {entry}")
    out_path = args.out or str(ROOT / "res" / "font.bin")
    manifest_path = args.manifest or str(ROOT / "build" / "font.manifest.json")

    with zipfile.ZipFile(args.zip) as zf:
        with zf.open(args.member) as stream:
            glyphs, cell_w, cell_h, ascent = parse_bdf(stream)
    if not cell_w or not cell_h:
        raise SystemExit("BDF has no FONTBOUNDINGBOX")
    if not ascent:
        ascent = cell_h - 2

    wanted = collect_characters([Path(p) for p in scan])
    entries: list[tuple[int, int, int]] = []   # (codepoint, glyph index, advance)
    bitmaps: list[bytes] = []
    missing: list[str] = []
    bytes_per_glyph = cell_h * ((cell_w + 7) // 8)

    for ch in sorted(wanted, key=ord):
        cp = ord(ch)
        glyph = glyphs.get(cp)
        if glyph is None:
            missing.append(ch)
            continue
        bitmap = rasterise(glyph, cell_w, cell_h, ascent)
        assert len(bitmap) == bytes_per_glyph
        entries.append((cp, len(bitmaps), glyph[4] or cell_w))
        bitmaps.append(bitmap)

    index = bytearray()
    for cp, gi, advance in entries:
        index += struct.pack("<IHBB", cp, gi, min(advance, 255), 0)
    header = struct.pack("<4sHHHHIIIII", b"CNWF", 1, cell_w, cell_h, 0, len(entries),
                         32, 32 + len(index), bytes_per_glyph, 0)
    payload = bytes(header) + bytes(index) + b"".join(bitmaps)

    out = Path(out_path)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(payload)
    Path(manifest_path).parent.mkdir(parents=True, exist_ok=True)
    Path(manifest_path).write_text(
        json.dumps({"glyphs": len(entries), "cell_w": cell_w, "cell_h": cell_h,
                    "ascent": ascent, "missing": "".join(missing)}, ensure_ascii=False),
        encoding="utf-8")
    print(f"font: {len(entries)} glyphs, cell {cell_w}x{cell_h}, {len(payload)} bytes, "
          f"missing {len(missing)}: {''.join(missing[:40])}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
