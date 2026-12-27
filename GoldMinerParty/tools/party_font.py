# SPDX-License-Identifier: GPL-3.0-or-later
"""Subset the party UI's 12px pixel font and optional 18px grayscale font offline."""

import argparse
import hashlib
from pathlib import Path
import re
import struct
from zipfile import ZipFile


ROOT = Path(__file__).resolve().parents[1]
FONTS = ROOT.parent / 'PAL/port/font-sources'
ARCHIVE = FONTS / 'fusion-pixel-font-12px-monospaced-bdf-v2026.07.20.zip'
SHA256 = 'aea98326638e138de8583f0ae87db9eb722b9f44519361a32e0ee9577b3c6586'
MEMBER = 'fusion-pixel-12px-monospaced-zh_hans.bdf'
NATIVE = FONTS / 'aster-ui-18.cpfont'
NATIVE_SHA256 = 'fef8631bd559c5b7728966d0da6e531ea10043793bd463cc32aa06017f1317f4'
OUTPUT = ROOT / 'build/generated/party_font.h'


def required_codes():
    codes = set(range(32, 127))
    sources = [ROOT / 'port/game.c']
    sources.extend((ROOT / 'src').rglob('*.[ch]'))
    for path in sources:
        codes.update(ord(c) for c in path.read_text(encoding='utf-8-sig') if ord(c) >= 128)
    return sorted(codes)


def load_glyphs(codes):
    with ARCHIVE.open('rb') as file:
        if hashlib.file_digest(file, 'sha256').hexdigest() != SHA256:
            raise ValueError(f'Unexpected Fusion Pixel archive: {ARCHIVE}')
    with ZipFile(ARCHIVE) as archive:
        bdf = archive.read(MEMBER)

    wanted = set(codes)
    glyphs = {}
    # This release also stores some Chinese characters in padded 12x14 boxes.
    pattern = (
        rb'ENCODING (\d+)\nSWIDTH .*?\nDWIDTH .*?\n'
        rb'BBX (\d+) (\d+) 0 (-?\d+)\nBITMAP\n([\dA-F\n]+)\nENDCHAR'
    )
    for match in re.finditer(pattern, bdf):
        code = int(match[1])
        if code not in wanted or code > 0xffff:
            continue
        width, height, bottom = map(int, match.group(2, 3, 4))
        cell = 6 if code < 128 else 12
        if width > cell:
            raise ValueError(f'Glyph U+{code:04X} is wider than {cell} pixels')
        # BDF rows are byte-padded on the right. Keep bit 11 on the left
        # and center half-width non-ASCII symbols in the 12-pixel cell.
        shift = 12 - width - (cell - width) // 2
        rows = [0] * 12
        # FONT_ASCENT is 10, FONT_DESCENT is 2 in the pinned 12px face.
        for y, line in enumerate(match[5].splitlines(), start=10 - height - bottom):
            bits = int(line, 16) >> (-width % 8)
            if 0 <= y < 12:
                rows[y] = bits << shift
            elif bits:
                raise ValueError(f'Glyph U+{code:04X} exceeds the 12-pixel baseline grid')
        glyphs[code] = rows
    missing = sorted(wanted - glyphs.keys())
    if missing:
        names = ', '.join(f'U+{code:04X} {chr(code)!r}' for code in missing)
        raise ValueError(f'Unsupported party UI characters: {names}')
    return glyphs


def fit_row(row, width):
    """Box-filter wide Latin ink, retaining the original 4-bit coverage scale."""
    size = len(row)
    if size <= width:
        return row
    result = []
    for x in range(width):
        start, end = x * size, (x + 1) * size
        total = 0
        for i in range(start // width, (end - 1) // width + 1):
            overlap = min(end, (i + 1) * width) - max(start, i * width)
            total += row[i] * overlap
        result.append((total + size // 2) // size)
    return result


def native_glyphs(codes):
    """Read Aster cpfont v4 and pack one 18x18 cell per code, high nibble first."""
    raw = NATIVE.read_bytes()
    if hashlib.sha256(raw).hexdigest() != NATIVE_SHA256:
        raise ValueError(f'Unexpected Aster UI font: {NATIVE}')
    # The pinned cpfont has one face. Its range table is followed by glyph
    # metrics and a blob of tightly packed 4bpp bitmaps (no row padding).
    count, glyph_count, offset = struct.unpack_from('<4xII12xI', raw, 32)
    records = offset + 12 * count
    bitmaps = records + 16 * glyph_count
    ranges = list(struct.iter_unpack('<III', raw[offset:records]))
    for code in codes:
        index = next((base + code - lo for lo, hi, base in ranges if lo <= code <= hi), None)
        if index is None:
            raise ValueError(f'Aster UI font missing U+{code:04X} {chr(code)!r}')
        w, h, advance, left, top, length, pos = struct.unpack_from(
            '<BBHhhH2xI', raw, records + 16 * index
        )
        data = raw[bitmaps + pos:bitmaps + pos + length]
        levels = [v for byte in data for v in (byte >> 4, byte & 15)]
        # Keep a blank column between consecutive ASCII digits. Full-width
        # Chinese characters and punctuation retain their native bearings.
        span = 9 if code < 128 else 18
        target = min(w, 8 if code < 128 else 18)
        x = (span - target) // 2
        if code >= 128 and advance >= 18 * 16:
            x = min(max(left, 0), span - target)
        cell = bytearray(18 * 18)
        for y in range(h):
            # Preserve the baseline. Fold overshoots such as the underscore
            # and Latin descenders onto the edge instead of cutting them off.
            row = min(17, max(0, 15 - top + y))
            ink = fit_row(levels[y * w:(y + 1) * w], target)
            for i, coverage in enumerate(ink, row * 18 + x):
                cell[i] = max(cell[i], coverage)
        yield bytes((hi << 4) | lo for hi, lo in zip(cell[::2], cell[1::2]))


def generate(native=False, output=OUTPUT) -> Path:
    codes = required_codes()
    glyphs = load_glyphs(codes)
    licenses = 'OFL-1.1 AND Apache-2.0 AND LicenseRef-Bitstream-Vera' if native else 'OFL-1.1'
    lines = [
        f'/* SPDX-License-Identifier: {licenses}',
        ' * Generated by tools/party_font.py.',
        ' * Fusion Pixel Font, Copyright (c) 2022, TakWolf (https://takwolf.com).',
        ' * See assets/fonts/OFL.txt for the license and additional notices. */',
        '#ifndef MINE_PARTY_FONT_H',
        '#define MINE_PARTY_FONT_H',
        '#include <stdint.h>',
        'static const uint16_t party_codes[] = {',
    ]
    for i in range(0, len(codes), 10):
        lines.append('    ' + ', '.join(f'0x{code:04x}' for code in codes[i:i + 10]) + ',')
    lines.extend(['};', 'static const uint16_t party_rows[][12] = {'])
    for code in codes:
        lines.append('    {' + ', '.join(f'0x{row:03x}' for row in glyphs[code]) + '},')
    lines.append('};')
    if native:
        lines.extend([
            '/* Aster 18px subset. See assets/fonts/ASTER-UI-NOTICE.txt. */',
            '#define PARTY_NATIVE_FONT 1',
            'static const uint8_t party_native[][162] = {',
        ])
        for cell in native_glyphs(codes):
            lines.append('    {' + ','.join(f'0x{byte:02x}' for byte in cell) + '},')
        lines.append('};')
    lines.extend(['#endif', ''])
    path = Path(output).resolve()
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes('\n'.join(lines).encode('ascii'))
    size = (26 + (162 if native else 0)) * len(codes)
    print(f'Party font: {len(codes)} glyphs, {size} bytes')
    return path


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--native', action='store_true', help='Also include the 18px grayscale face')
    generate(native=parser.parse_args().native)
