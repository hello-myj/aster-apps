"""Build the Freedoom UI bitmap subset from APPS' pinned Fusion Pixel font."""

import hashlib
from pathlib import Path
import re
from zipfile import ZipFile

PROJECT = Path(__file__).resolve().parents[1]
FONT_DIR = PROJECT.parent / "PAL/port/font-sources"
ARCHIVE = FONT_DIR / "fusion-pixel-font-12px-monospaced-bdf-v2026.07.20.zip"
SHA256 = "aea98326638e138de8583f0ae87db9eb722b9f44519361a32e0ee9577b3c6586"
BDF_MEMBER = "fusion-pixel-12px-monospaced-zh_hans.bdf"
TRANSLATION_CHAR = re.compile(r"[\u00b7\u2010-\u2027\u3000-\u303f\u3400-\u9fff\uff00-\uffef]")
GLYPH = re.compile(
    r"^STARTCHAR [^\n]+\nENCODING (\d+)\nSWIDTH [^\n]+\n"
    r"DWIDTH (\d+) 0\nBBX (\d+) (\d+) (-?\d+) (-?\d+)\n"
    r"BITMAP\n([0-9A-F\n]+)ENDCHAR$", re.M
)


def build_zh_font(output: Path) -> None:
    paths = [*PROJECT.joinpath("src").glob("*"), *PROJECT.joinpath("tools").glob("localize_*.py")]
    codepoints = set(range(32, 127))
    for path in paths:
        if path.suffix in {".c", ".h", ".inc", ".py"}:
            codepoints.update(map(ord, TRANSLATION_CHAR.findall(path.read_text(encoding="utf-8"))))

    if hashlib.sha256(ARCHIVE.read_bytes()).hexdigest() != SHA256:
        raise ValueError(f"Unexpected Fusion Pixel archive checksum: {ARCHIVE}")
    with ZipFile(ARCHIVE) as archive:
        bdf = archive.read(BDF_MEMBER).decode("utf-8")

    glyphs = {}
    for match in GLYPH.finditer(bdf):
        cp, advance, width, height, left, bottom = map(int, match.groups()[:6])
        if cp not in codepoints:
            continue
        # Align to the face's baseline. Some glyphs overhang the 12-pixel cell.
        expected_advance = 6 if cp < 127 else 12
        if advance != expected_advance or width != advance or left != 0:
            raise ValueError(f"Unexpected glyph metrics for U+{cp:04X}")
        bitmap = match[7].splitlines()
        if len(bitmap) != height:
            raise ValueError(f"Unexpected glyph height for U+{cp:04X}")
        rows = [0] * 12
        for y, row in enumerate(bitmap, start=10 - bottom - height):
            rows[max(0, min(11, y))] |= int(row, 16) << (16 - len(row) * 4)
        glyphs[cp] = rows

    missing = codepoints.difference(glyphs)
    if missing:
        raise ValueError("Fusion Pixel lacks: " + " ".join(f"{chr(cp)} U+{cp:04X}" for cp in sorted(missing)))

    lines = [
        "/* Generated Fusion Pixel bitmap subset. Copyright (c) 2022, TakWolf.",
        " * SIL Open Font License 1.1. See PAL/port/font-sources/OFL.txt. */",
        "static const ZhGlyph zh_glyphs[] = {",
    ]
    for cp, rows in sorted(glyphs.items()):
        lines.append(f"    {{0x{cp:04x}, {{{', '.join(f'0x{row:04x}' for row in rows)}}}}},")
    lines.extend(("};", ""))
    output.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    print(f"Freedoom UI font: {len(glyphs)} glyphs ({len(glyphs) * 26} bitmap/lookup bytes)")
