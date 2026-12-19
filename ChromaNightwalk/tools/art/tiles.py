"""Procedural world tiles for ChromaNightwalk.

24x24 RGB tiles for six districts plus one shared void tile.

Naming (engine facing):
    tile_d<d>_floor0..3      opaque floor variants, tile seamlessly
    tile_d<d>_wall_top0..1  opaque roof of a solid wall block
    tile_d<d>_wall_face0..1 opaque front face of a wall block
    tile_d<d>_pillar        opaque solid blocker (crate / rack / crystal)
    tile_d<d>_hazard        opaque floor tile that hurts
    tile_d<d>_deco0..2      TRANSPARENT overlay decals (RGB 0,0,0 = see through)
    tile_void               opaque flat night, used outside the room

Design rules followed here:
  * floors stay quiet (roughly 20-40% luma) so sprites and bullets read;
    the four variants only differ by hairline cracks, faint stains and
    small flush details;
  * wall roofs are clearly lighter than the floor, wall faces sit between
    roof and floor, so a wall mass always reads as a wall mass;
  * hazards are the loudest thing on screen - they must never be mistaken
    for scenery.

Run from the project root:  python tools\\art\\tiles.py
Outputs: art/gen/tiles/*.png and build/art/tiles_sheet.png, tiles_room_d*.png
"""

from __future__ import annotations

import math
import random
import sys
import zlib
from dataclasses import dataclass
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from artlib import (CYAN, GREEN, INK, MAGENTA, NIGHT, ORANGE, PURPLE, WHITE,
                    YELLOW, Art, mix, shade)

TILE = 24
ZOOM = 3
ROOT = Path(__file__).resolve().parent.parent.parent
OUT_DIR = ROOT / "art" / "gen" / "tiles"
BUILD_DIR = ROOT / "build" / "art"


# ---------------------------------------------------------------- utilities

def seeded(*parts) -> random.Random:
    """Deterministic RNG (hash() is randomised per process, so use crc32)."""
    key = "|".join(str(p) for p in parts).encode("utf-8")
    return random.Random(zlib.crc32(key))


def _art(bg=None) -> Art:
    return Art(TILE, TILE, bg)


def _blob(art: Art, color, cx, cy, r, rng, points=8, jitter=0.4):
    """Irregular hard-edged blob."""
    pts = []
    for i in range(points):
        ang = 2 * math.pi * i / points
        rr = r * (1.0 - jitter * 0.5 + rng.random() * jitter)
        pts.append((cx + rr * math.cos(ang), cy + rr * math.sin(ang)))
    art.poly(pts, color)


def _splat(art: Art, color, cx, cy, rx, ry, rng, points=9, jitter=0.45):
    """Wide flat stain - reads as a spill on the ground, not an object."""
    pts = []
    for i in range(points):
        ang = 2 * math.pi * i / points
        k = 1.0 - jitter * 0.5 + rng.random() * jitter
        pts.append((cx + rx * k * math.cos(ang), cy + ry * k * math.sin(ang)))
    art.poly(pts, color)


def _crack(art: Art, rng, color, x0, y0, x1, y1, jag=1.8, width=1.0):
    """Jagged fracture line."""
    pts = [(x0, y0)]
    steps = 4
    for i in range(1, steps):
        t = i / steps
        pts.append((x0 + (x1 - x0) * t + rng.uniform(-jag, jag),
                    y0 + (y1 - y0) * t + rng.uniform(-jag, jag)))
    pts.append((x1, y1))
    art.line(pts, color, width)


def _diag_stripes(art: Art, x, y, w, h, a, b, period=8):
    """45 degree hazard stripes, clipped to the given rect."""
    half = period // 2
    for cy in range(int(h)):
        for cx in range(int(w)):
            art.rect(x + cx, y + cy, 1, 1, a if ((cx + cy) % period) < half else b)


def _speckle(art: Art, rng, color, count, size=TILE):
    for _ in range(count):
        art.rect(rng.randrange(size), rng.randrange(size), 1, 1, color)


def _rivets(art: Art, color, positions):
    for px, py in positions:
        art.rect(px, py, 2, 2, color)


# ------------------------------------------------------------------ palette

@dataclass(frozen=True)
class Theme:
    key: int
    cn: str
    en: str
    style: str
    floor: tuple
    floor_hi: tuple
    floor_lo: tuple
    seam: tuple
    speck: tuple
    top: tuple
    top_hi: tuple
    face: tuple
    face_hi: tuple
    face_lo: tuple
    accent: tuple
    accent2: tuple
    accent3: tuple


THEMES = [
    Theme(1, "灰港", "GREY HARBOUR", "concrete",
          floor=(48, 60, 74), floor_hi=(62, 76, 90), floor_lo=(30, 40, 54),
          seam=(24, 32, 44), speck=(41, 51, 63),
          top=(96, 110, 126), top_hi=(134, 148, 162),
          face=(64, 78, 96), face_hi=(94, 110, 128), face_lo=(36, 48, 64),
          accent=(255, 196, 0), accent2=(0, 198, 214), accent3=(224, 116, 40)),
    Theme(2, "霓虹坡", "NEON SLOPE", "asphalt",
          floor=(52, 42, 68), floor_hi=(66, 54, 86), floor_lo=(34, 26, 48),
          seam=(26, 20, 38), speck=(60, 49, 78),
          top=(92, 72, 116), top_hi=(128, 102, 154),
          face=(62, 48, 82), face_hi=(94, 72, 118), face_lo=(36, 27, 50),
          accent=MAGENTA, accent2=PURPLE, accent3=YELLOW),
    Theme(3, "环状线", "LOOP LINE", "grating",
          floor=(64, 62, 70), floor_hi=(88, 86, 96), floor_lo=(30, 29, 36),
          seam=(26, 25, 32), speck=(70, 68, 76),
          top=(98, 96, 106), top_hi=(130, 128, 140),
          face=(76, 74, 84), face_hi=(106, 104, 116), face_lo=(38, 37, 44),
          accent=YELLOW, accent2=ORANGE, accent3=WHITE),
    Theme(4, "白盐区", "WHITE SALT", "salt",
          floor=(72, 78, 72), floor_hi=(92, 98, 90), floor_lo=(28, 34, 32),
          seam=(40, 46, 42), speck=(120, 128, 118),
          top=(114, 120, 110), top_hi=(150, 156, 144),
          face=(84, 90, 84), face_hi=(114, 120, 110), face_lo=(46, 52, 48),
          accent=GREEN, accent2=(198, 210, 200), accent3=(255, 140, 0)),
    Theme(5, "天顶塔", "ZENITH TOWER", "panel",
          floor=(70, 70, 90), floor_hi=(92, 92, 116), floor_lo=(48, 48, 66),
          seam=(42, 42, 58), speck=(82, 82, 104),
          top=(126, 126, 152), top_hi=(162, 162, 190),
          face=(92, 92, 118), face_hi=(128, 128, 156), face_lo=(56, 56, 78),
          accent=CYAN, accent2=PURPLE, accent3=WHITE),
    Theme(6, "色域回廊", "CHROMA CORRIDOR", "blocks",
          floor=(46, 32, 76), floor_hi=(62, 44, 98), floor_lo=(28, 20, 48),
          seam=(24, 16, 44), speck=(58, 42, 92),
          top=(78, 56, 124), top_hi=(110, 82, 160),
          face=(54, 38, 90), face_hi=(82, 60, 122), face_lo=(30, 21, 52),
          accent=CYAN, accent2=MAGENTA, accent3=YELLOW),
]


# ------------------------------------------------------------------- floors

def _floor_base(art: Art, theme: Theme):
    """Shared surface texture - identical for every variant of a district."""
    rng = seeded("floorbase", theme.key)
    style = theme.style

    if style == "concrete":
        art.rect(0, 0, TILE, TILE, theme.floor)
        art.rect(0, 0, TILE, 1, theme.seam)
        art.rect(0, 0, 1, TILE, theme.seam)
        _speckle(art, rng, theme.speck, 20)
        _speckle(art, rng, theme.floor_hi, 4)

    elif style == "asphalt":
        art.rect(0, 0, TILE, TILE, theme.floor)
        _speckle(art, rng, theme.speck, 30)
        _speckle(art, rng, theme.floor_lo, 10)

    elif style == "grating":
        art.rect(0, 0, TILE, TILE, theme.floor)
        for x in range(0, TILE, 4):
            art.rect(x, 0, 2, TILE, theme.floor_lo)
        art.rect(0, 10, TILE, 2, theme.floor_hi)
        art.rect(0, 0, TILE, 1, theme.seam)

    elif style == "salt":
        art.rect(0, 0, TILE, TILE, theme.floor)
        for _ in range(4):
            _blob(art, mix(theme.floor, theme.floor_hi, 0.35),
                  rng.randrange(5, 19), rng.randrange(5, 19),
                  rng.uniform(3.0, 5.5), rng, 7, 0.5)
        _speckle(art, rng, theme.speck, 14)

    elif style == "panel":
        art.rect(0, 0, TILE, TILE, theme.floor)
        art.rect(0, 0, TILE, 1, theme.seam)
        art.rect(0, 0, 1, TILE, theme.seam)
        art.rect(4, 4, 9, 5, mix(theme.floor, theme.floor_hi, 0.35))
        _speckle(art, rng, theme.speck, 5)

    else:  # blocks - d6 abstract colour space
        art.rect(0, 0, TILE, TILE, theme.floor)
        for gy in range(2, TILE, 4):
            for gx in range(2, TILE, 4):
                if (gx + gy) % 8 == 0:
                    art.disc(gx, gy, 0.9, mix(theme.floor, theme.accent, 0.30))


def _floor_mark(art: Art, theme: Theme, variant: int):
    """The subtle difference between the four floor variants."""
    rng = seeded("floormark", theme.key, variant)
    key = theme.key

    if theme.style == "blocks":
        # d6: a dark field with a colour screen and one soft geometric accent
        soft_cyan = mix(theme.floor, theme.accent, 0.34)
        soft_magenta = mix(theme.floor, theme.accent2, 0.34)
        soft_yellow = mix(theme.floor, theme.accent3, 0.34)
        if variant == 0:
            art.ring(12, 12, 8, soft_cyan, 1)
            art.ring(12, 12, 4, mix(theme.floor, theme.accent2, 0.20), 1)
        elif variant == 1:
            art.poly([(12, 4), (21, 19), (3, 19)], None, outline=soft_magenta, width=1)
            art.rect(11, 11, 2, 6, mix(theme.floor, theme.accent2, 0.20))
        elif variant == 2:
            art.rect(6, 10, 12, 3, soft_yellow)
            art.rect(6, 10, 12, 1, INK)
            art.rect(6, 13, 12, 1, INK)
        else:
            art.rect(1, 1, 6, 6, mix(theme.floor, theme.accent, 0.28))
            art.rect(17, 17, 6, 6, mix(theme.floor, theme.accent2, 0.28))
            art.rect(1, 1, 6, 1, INK)
            art.rect(17, 17, 6, 1, INK)
        return

    if variant == 0:
        return  # plain surface

    if key == 1:  # 灰港: hairline crack / oil stain / flush drain
        if variant == 1:
            _crack(art, rng, mix(theme.floor, theme.floor_lo, 0.65), 6, 4, 17, 13, 1.6)
            _crack(art, rng, mix(theme.floor, theme.floor_lo, 0.65), 12, 9, 10, 19, 1.4)
        elif variant == 2:
            _splat(art, mix(theme.floor, (16, 44, 54), 0.14), 12, 13, 11, 5.5, rng)
            _splat(art, mix(theme.floor, (16, 44, 54), 0.09), 8, 18, 6, 3.0, rng)
        else:
            art.rect(8, 8, 8, 7, mix(theme.floor, theme.floor_lo, 0.28))
            art.rect(8, 8, 8, 1, mix(theme.floor, theme.floor_hi, 0.30))
            for gx in range(9, 16, 2):
                art.rect(gx, 10, 1, 4, mix(theme.floor, theme.floor_lo, 0.45))

    elif key == 2:  # 霓虹坡: crack / neon slick / worn lane paint
        if variant == 1:
            _crack(art, rng, mix(theme.floor, theme.floor_lo, 0.7), 4, 5, 19, 9, 1.6)
            _crack(art, rng, mix(theme.floor, theme.floor_lo, 0.7), 19, 9, 16, 18, 1.6)
        elif variant == 2:
            _splat(art, mix(theme.floor, MAGENTA, 0.09), 12, 13, 12, 5.5, rng)
            _splat(art, mix(theme.floor, PURPLE, 0.10), 16, 16, 5, 2.5, rng)
        else:
            art.rect(0, 11, TILE, 2, (162, 122, 22))
            art.rect(0, 13, TILE, 1, INK)
            art.rect(4, 11, 2, 2, theme.floor)
            art.rect(17, 11, 3, 2, theme.floor)

    elif key == 3:  # 环状线: hairline crack / rust bloom / bolted plate
        if variant == 1:
            _crack(art, rng, mix(theme.floor, theme.floor_lo, 0.6), 5, 4, 18, 12, 1.6)
        elif variant == 2:
            _splat(art, mix(theme.floor, (96, 52, 30), 0.11), 12, 12, 12, 5.5, rng)
        else:
            art.rect(6, 6, 12, 11, mix(theme.floor, theme.floor_hi, 0.35))
            art.rect(6, 6, 12, 1, mix(theme.floor, theme.floor_hi, 0.6))
            _rivets(art, mix(theme.floor, theme.floor_lo, 0.6), [(7, 7), (15, 7), (7, 14), (15, 14)])

    elif key == 4:  # 白盐区: crust crack / toxic seep / access plate
        if variant == 1:
            _crack(art, rng, mix(theme.floor, theme.floor_lo, 0.7), 4, 5, 13, 13, 1.6)
            _crack(art, rng, mix(theme.floor, theme.floor_lo, 0.7), 13, 13, 19, 19, 1.6)
        elif variant == 2:
            _splat(art, mix(theme.floor, GREEN, 0.10), 12, 12, 9, 4.0, rng)
            _splat(art, mix(theme.floor, GREEN, 0.18), 13, 14, 3, 1.8, rng)
            art.rect(11, 17, 2, 3, mix(theme.floor, GREEN, 0.14))
        else:
            art.rect(6, 6, 12, 11, mix(theme.floor, theme.top, 0.28))
            art.rect(6, 6, 12, 1, mix(theme.floor, theme.top, 0.50))
            art.rect(6, 16, 12, 1, mix(theme.floor, theme.floor_lo, 0.35))
            _rivets(art, mix(theme.floor, theme.floor_hi, 0.4), [(7, 7), (15, 7), (7, 14), (15, 14)])

    else:  # d5 天顶塔: scuff / faint spill / survey ring
        if variant == 1:
            _crack(art, rng, mix(theme.floor, theme.floor_lo, 0.55), 6, 5, 17, 14, 1.4)
        elif variant == 2:
            _splat(art, mix(theme.floor, theme.accent2, 0.06), 12, 13, 12, 5.5, rng)
        else:
            art.ring(12, 12, 6, mix(theme.floor, theme.accent, 0.22), 1)


def _floor_tile(theme: Theme, variant: int) -> np.ndarray:
    art = _art(theme.floor)
    _floor_base(art, theme)
    _floor_mark(art, theme, variant)
    return art.pixels(outline=None)


# --------------------------------------------------------------- wall tops

def _wall_top(theme: Theme, variant: int) -> np.ndarray:
    art = _art(theme.top)
    key = theme.key
    rng = seeded("walltop", theme.key, variant)

    if key == 1:  # corrugated container roof
        art.rect(0, 0, TILE, TILE, theme.top)
        for x in range(0, TILE, 3):
            art.rect(x, 0, 1, TILE, shade(theme.top, 0.80))
        art.rect(2, 2, 7, 6, mix(theme.top, theme.accent3, 0.22))
        art.rect(14, 15, 7, 6, mix(theme.top, theme.accent3, 0.16))
        art.rect(3, 3, 4, 3, theme.top_hi)
        art.rect(15, 3, 4, 3, theme.top_hi)
        if variant == 1:
            art.rect(6, 15, 13, 5, mix(theme.top, theme.accent3, 0.18))

    elif key == 2:  # shop roof with sign fragments
        art.rect(0, 0, TILE, TILE, theme.top)
        art.rect(1, 1, 10, 7, shade(theme.top, 0.76))
        art.rect(2, 2, 8, 5, theme.top_hi)
        art.rect(12, 3, 11, 2, mix(theme.top, theme.accent, 0.55))
        art.rect(12, 3, 11, 1, mix(theme.top, theme.accent, 0.80))
        art.rect(4, 14, 16, 8, shade(theme.top, 0.70))
        art.rect(6, 16, 4, 4, mix(theme.top, theme.accent2, 0.45))
        if variant == 1:
            art.rect(2, 13, 20, 2, mix(theme.top, theme.accent2, 0.55))

    elif key == 3:  # rail deck plate
        art.rect(0, 0, TILE, TILE, theme.top)
        art.rect(0, 10, TILE, 3, theme.floor_hi)
        art.rect(0, 13, TILE, 1, shade(theme.top, 0.72))
        art.rect(2, 2, 20, 4, shade(theme.top, 0.82))
        art.rect(2, 2, 6, 4, theme.accent)
        _rivets(art, theme.top_hi, [(2, 18), (20, 18), (2, 8), (20, 8)])
        art.rect(8, 18, 8, 4, shade(theme.top, 0.86))

    elif key == 4:  # salt crust over plant panel
        art.rect(0, 0, TILE, TILE, theme.top)
        _blob(art, mix(theme.top, theme.floor_hi, 0.55), 7, 8, 4.0, rng, 8, 0.5)
        _blob(art, mix(theme.top, theme.floor_hi, 0.40), 18, 17, 3.0, rng, 8, 0.5)
        art.rect(2, 2, 20, 3, shade(theme.top, 0.78))
        _rivets(art, theme.top_hi, [(3, 19), (19, 19)])
        art.rect(14, 6, 6, 6, mix(theme.top, GREEN, 0.10))

    elif key == 5:  # clean tower panel
        art.rect(0, 0, TILE, TILE, theme.top)
        art.rect(0, 0, TILE, 5, theme.top_hi)
        art.rect(0, 5, TILE, 1, shade(theme.top, 0.70))
        art.rect(4, 10, 16, 10, shade(theme.top, 0.88))
        art.rect(7, 12, 4, 4, theme.accent)
        art.rect(13, 12, 4, 4, theme.accent2)
        if variant == 1:
            art.rect(0, 20, TILE, 3, mix(theme.top, theme.accent, 0.55))

    else:  # d6 colour block roof
        art.rect(0, 0, TILE, TILE, theme.top)
        art.rect(0, 0, TILE, 9, mix(theme.top, theme.accent, 0.42))
        art.rect(0, 9, TILE, 1, INK)
        art.rect(0, 15, TILE, 9, mix(theme.top, theme.accent2, 0.42))
        art.rect(0, 15, TILE, 1, INK)
        for gy in range(1, 9, 3):
            for gx in range(1, 24, 3):
                if (gx + gy) % 6 == 0:
                    art.disc(gx, gy, 0.9, shade(theme.accent3, 0.50))

    # shared block edges: hard ink top/left, dark bottom/right
    art.rect(0, 0, TILE, 1, INK)
    art.rect(0, 0, 1, TILE, INK)
    art.rect(0, TILE - 1, TILE, 1, shade(theme.top, 0.40))
    art.rect(TILE - 1, 0, 1, TILE, shade(theme.top, 0.46))
    return art.pixels(outline=None)


# -------------------------------------------------------------- wall faces

def _wall_face(theme: Theme, variant: int) -> np.ndarray:
    art = _art(theme.face)
    key = theme.key
    rng = seeded("wallface", theme.key, variant)

    art.rect(0, 0, TILE, TILE, theme.face)
    # rows 0..23: 0 ink, 1 lip, 2-4 hard shadow, 5-19 face, 20-21 shade, 22-23 base
    art.rect(0, 0, TILE, 1, INK)
    art.rect(0, 1, TILE, 1, theme.top_hi)
    art.rect(0, 2, TILE, 3, mix(theme.face, INK, 0.66))
    art.rect(0, 20, TILE, 2, theme.face_lo)
    art.rect(0, 22, TILE, 2, INK)

    if key == 1:  # container side: corrugation, rails, stencil
        for x in range(0, TILE, 3):
            art.rect(x, 5, 1, 15, shade(theme.face, 0.68))
            art.rect(x + 1, 5, 1, 15, shade(theme.face, 1.16))
        art.rect(0, 5, TILE, 1, theme.face_hi)
        art.rect(0, 12, TILE, 1, shade(theme.face, 0.72))
        art.rect(6, 8, 6, 3, theme.face_hi)
        art.rect(7, 9, 4, 1, INK)
        art.rect(15, 14, 5, 4, mix(theme.face, theme.accent3, 0.26))
        if variant == 1:
            art.rect(3, 6, 4, 2, theme.accent)

    elif key == 2:  # shopfront: window, neon band, shutter
        art.rect(0, 5, TILE, 10, shade(theme.face, 0.72))
        art.rect(2, 6, 20, 8, INK)
        art.rect(3, 7, 18, 6, mix(theme.face, CYAN, 0.08))
        art.rect(3, 7, 18, 2, mix(theme.face, CYAN, 0.28))
        art.rect(3, 7, 18, 1, mix(theme.face, theme.accent2, 0.55))
        art.rect(11, 7, 1, 6, shade(theme.face, 0.5))
        art.rect(0, 4, TILE, 2, theme.accent)
        art.rect(0, 4, TILE, 1, shade(theme.accent, 1.5))
        art.rect(2, 16, 8, 4, theme.accent2)
        art.rect(12, 16, 10, 4, shade(theme.face, 0.52))
        for sy in range(16, 20):
            art.rect(12, sy, 10, 1, shade(theme.face, 0.72))
        if variant == 1:
            art.rect(0, 8, 24, 3, theme.accent3)

    elif key == 3:  # girder with cross bracing
        art.rect(0, 5, TILE, 2, theme.face_hi)
        art.rect(0, 17, TILE, 3, theme.face_hi)
        art.line([(1, 6), (22, 17)], theme.face_lo, 2)
        art.line([(22, 6), (1, 17)], theme.face_lo, 2)
        _rivets(art, theme.top_hi, [(2, 6), (20, 6), (2, 18), (20, 18)])
        art.rect(9, 9, 6, 3, theme.accent)
        if variant == 1:
            _diag_stripes(art, 0, 11, TILE, 5, theme.accent, INK, 8)

    elif key == 4:  # chemical plant: pipes and valve
        art.rect(0, 7, TILE, 4, theme.face_hi)
        art.rect(0, 7, TILE, 1, shade(theme.face_hi, 1.15))
        art.rect(0, 11, TILE, 1, INK)
        art.rect(0, 14, TILE, 3, mix(theme.face, theme.accent, 0.22))
        art.rect(0, 17, TILE, 1, INK)
        art.rect(4, 8, 3, 2, shade(theme.face, 0.66))
        art.rect(16, 8, 3, 2, shade(theme.face, 0.66))
        art.disc(18, 11, 3.4, theme.accent, outline=INK, width=1)
        art.disc(18, 11, 1.2, theme.face_lo)
        art.rect(10, 18, 2, 2, theme.accent)

    elif key == 5:  # glass curtain wall
        for x in range(0, TILE, 5):
            art.rect(x, 5, 1, 15, shade(theme.face, 0.58))
        art.rect(2, 6, 3, 13, mix(theme.face, CYAN, 0.26))
        art.rect(7, 6, 3, 13, mix(theme.face, CYAN, 0.14))
        art.rect(12, 6, 3, 13, mix(theme.face, PURPLE, 0.20))
        art.rect(17, 6, 3, 13, mix(theme.face, CYAN, 0.22))
        art.rect(0, 5, TILE, 1, theme.face_hi)
        art.rect(0, 19, TILE, 2, theme.accent3)
        if variant == 1:
            art.rect(2, 8, 20, 2, theme.accent)

    else:  # d6 colour strata
        art.rect(0, 5, TILE, 5, mix(theme.top, theme.accent, 0.50))
        art.rect(0, 10, TILE, 5, mix(theme.top, theme.accent2, 0.50))
        art.rect(0, 15, TILE, 5, mix(theme.top, theme.accent3, 0.44))
        art.rect(0, 10, TILE, 1, INK)
        art.rect(0, 15, TILE, 1, INK)
        for gy in range(6, 10, 3):
            for gx in range(1, 24, 3):
                if (gx + gy) % 6 == 0:
                    art.disc(gx, gy, 0.9, mix(theme.top, theme.accent, 0.75))
    return art.pixels(outline=None)


# ----------------------------------------------------------------- pillars

def _pillar(theme: Theme) -> np.ndarray:
    art = _art(theme.face)
    key = theme.key

    if key == 1:  # crate stack
        crate = (168, 96, 44)
        art.rect(3, 2, 18, 9, crate, outline=INK, width=1)
        art.rect(3, 2, 18, 2, shade(crate, 1.18))
        art.rect(5, 5, 14, 1, shade(crate, 0.74))
        art.rect(5, 8, 14, 1, shade(crate, 0.74))
        art.rect(6, 3, 5, 3, theme.accent)
        art.rect(3, 11, 18, 9, shade(crate, 0.80), outline=INK, width=1)
        art.rect(3, 11, 18, 2, crate)
        art.rect(5, 14, 14, 1, shade(crate, 0.62))
        art.rect(7, 16, 6, 2, theme.accent2)
        art.rect(0, 21, 24, 3, INK)

    elif key == 2:  # neon sign kiosk
        art.rect(4, 1, 16, 8, theme.top, outline=INK, width=1)
        art.rect(4, 1, 16, 2, theme.top_hi)
        art.rect(3, 10, 18, 10, shade(theme.face, 0.88), outline=INK, width=1)
        art.rect(5, 12, 14, 6, INK)
        art.rect(6, 13, 12, 4, theme.accent)
        art.rect(6, 13, 12, 1, shade(theme.accent, 1.5))
        art.rect(9, 14, 2, 2, theme.face_hi)
        art.rect(13, 14, 2, 2, theme.face_hi)
        art.rect(0, 21, 24, 3, INK)

    elif key == 3:  # signal box with lamp
        art.rect(4, 1, 16, 8, theme.top, outline=INK, width=1)
        art.rect(4, 1, 16, 2, theme.top_hi)
        art.rect(9, 2, 6, 6, INK)
        art.disc(12, 5, 2.6, theme.accent3)
        art.disc(11, 4, 1.0, WHITE)
        art.rect(3, 10, 18, 10, shade(theme.face, 0.84), outline=INK, width=1)
        art.rect(5, 12, 14, 6, INK)
        art.rect(6, 13, 12, 4, theme.accent)
        art.rect(6, 13, 12, 1, shade(theme.accent, 1.35))
        art.rect(9, 17, 6, 2, theme.accent2)
        art.rect(0, 21, 24, 3, INK)

    elif key == 4:  # salt crystal cluster
        crystal = (192, 202, 192)
        art.poly([(11, 0), (17, 9), (14, 18), (8, 17), (7, 7)], crystal, outline=INK, width=1)
        art.poly([(11, 0), (14, 18), (8, 17)], shade(crystal, 0.76))
        art.poly([(4, 6), (9, 16), (2, 15)], mix(crystal, GREEN, 0.14), outline=INK, width=1)
        art.poly([(18, 7), (23, 16), (16, 17)], mix(crystal, GREEN, 0.26), outline=INK, width=1)
        art.rect(3, 19, 18, 2, mix(theme.floor, GREEN, 0.22))
        art.rect(0, 21, 24, 3, INK)

    elif key == 5:  # server rack
        art.rect(5, 1, 14, 7, theme.top, outline=INK, width=1)
        art.rect(5, 1, 14, 2, theme.top_hi)
        art.rect(4, 9, 16, 11, shade(theme.face, 0.78), outline=INK, width=1)
        for row in range(11, 19, 3):
            art.rect(6, row, 12, 2, INK)
            art.rect(7, row, 2, 1, theme.accent)
            art.rect(11, row, 1, 1, theme.accent2)
            art.rect(15, row, 2, 1, theme.accent3)
        art.rect(0, 21, 24, 3, INK)

    else:  # d6 colour monolith
        art.poly([(6, 2), (18, 2), (20, 19), (4, 19)], mix(theme.top, theme.accent, 0.55),
                 outline=INK, width=1)
        art.poly([(6, 2), (12, 2), (12, 19), (4, 19)], mix(theme.top, theme.accent, 0.75))
        art.poly([(12, 2), (18, 2), (20, 19), (12, 19)], mix(theme.top, theme.accent2, 0.55))
        for gy in range(4, 18, 3):
            for gx in range(6, 19, 3):
                if (gx + gy) % 6 == 0:
                    art.disc(gx, gy, 0.9, shade(theme.accent3, 0.45))
        art.rect(0, 21, 24, 3, INK)
    return art.pixels(outline=None)


# ----------------------------------------------------------------- hazards

def _hazard(theme: Theme) -> np.ndarray:
    art = _art(theme.floor)
    key = theme.key

    if key == 1:  # electrified dock rail
        art.rect(0, 0, TILE, TILE, theme.floor)
        art.rect(0, 9, TILE, 8, INK)
        art.rect(0, 10, TILE, 6, shade(theme.top, 0.88))
        art.rect(0, 10, TILE, 1, theme.top_hi)
        art.rect(0, 15, TILE, 1, shade(theme.top, 0.62))
        _diag_stripes(art, 0, 10, 6, 6, theme.accent, INK, 6)
        _diag_stripes(art, 18, 10, 6, 6, theme.accent, INK, 6)
        art.line([(3, 9), (8, 2)], CYAN, 2)
        art.line([(8, 2), (12, 8)], WHITE, 2)
        art.line([(12, 8), (17, 1)], CYAN, 2)
        art.disc(8, 2, 1.8, WHITE)
        art.disc(17, 1, 1.2, CYAN)
        art.rect(4, 19, 4, 2, theme.accent2)
        art.rect(16, 19, 4, 2, theme.accent2)

    elif key == 2:  # cracked asphalt with a live neon cable
        art.rect(0, 0, TILE, TILE, theme.floor)
        art.poly([(2, 15), (9, 9), (16, 11), (22, 5), (19, 13), (10, 18)], INK)
        art.poly([(4, 14), (10, 10), (15, 12), (20, 6), (18, 12), (10, 17)], theme.floor)
        art.line([(3, 14), (9, 9)], theme.accent, 3)
        art.line([(9, 9), (14, 12)], WHITE, 2)
        art.line([(14, 12), (21, 5)], theme.accent, 3)
        art.disc(9, 9, 2.0, WHITE)
        art.disc(21, 5, 1.6, theme.accent2)
        _diag_stripes(art, 0, 19, TILE, 5, theme.accent3, INK, 8)

    elif key == 3:  # live third rail
        art.rect(0, 0, TILE, TILE, theme.floor)
        art.rect(0, 7, TILE, 11, INK)
        _diag_stripes(art, 0, 8, TILE, 9, theme.accent, INK, 8)
        art.rect(0, 7, TILE, 1, shade(theme.accent, 1.25))
        art.rect(0, 17, TILE, 1, INK)
        art.rect(0, 3, TILE, 2, theme.floor_hi)
        art.line([(5, 7), (11, 1)], WHITE, 2)
        art.line([(11, 1), (15, 7)], theme.accent3, 2)
        art.disc(11, 1, 1.8, WHITE)
        art.disc(15, 7, 1.2, theme.accent3)

    elif key == 4:  # toxic acid pool
        art.rect(0, 0, TILE, TILE, theme.floor)
        _blob(art, INK, 12, 12, 11.5, seeded("h4"), 10, 0.28)
        _blob(art, mix(GREEN, INK, 0.40), 12, 12, 10.0, seeded("h4b"), 10, 0.30)
        _blob(art, GREEN, 11, 11, 7.5, seeded("h4c"), 9, 0.35)
        _blob(art, shade(GREEN, 1.30), 10, 9, 3.5, seeded("h4d"), 8, 0.40)
        art.disc(17, 15, 1.8, shade(GREEN, 1.45))
        art.disc(6, 17, 1.2, shade(GREEN, 1.25))
        art.disc(16, 7, 1.1, shade(GREEN, 1.35))

    elif key == 5:  # high voltage floor panel
        art.rect(0, 0, TILE, TILE, theme.floor)
        art.rect(1, 1, 22, 22, shade(theme.top, 0.82), outline=INK, width=1)
        art.rect(3, 3, 18, 18, INK)
        art.rect(4, 4, 16, 16, mix(theme.floor, CYAN, 0.16))
        art.line([(5, 5), (10, 12)], CYAN, 2)
        art.line([(10, 12), (14, 4)], WHITE, 2)
        art.line([(14, 4), (19, 11)], CYAN, 2)
        art.disc(10, 12, 1.8, WHITE)
        art.disc(19, 11, 1.4, CYAN)
        art.rect(0, 0, 6, 2, theme.accent)
        art.rect(18, 22, 6, 2, theme.accent)

    else:  # d6 colour shard field
        art.rect(0, 0, TILE, TILE, theme.floor)
        art.poly([(2, 21), (8, 4), (13, 19)], mix(theme.top, theme.accent2, 0.60), outline=INK, width=1)
        art.poly([(9, 22), (15, 2), (20, 18)], mix(theme.top, theme.accent, 0.55), outline=INK, width=1)
        art.poly([(14, 23), (22, 7), (24, 21)], mix(theme.top, theme.accent3, 0.50), outline=INK, width=1)
        art.disc(8, 4, 1.4, WHITE)
        art.disc(15, 2, 1.4, WHITE)
        art.disc(22, 7, 1.1, WHITE)
    return art.pixels(outline=None)


# ------------------------------------------------------------------- decos

def _deco(theme: Theme, index: int) -> np.ndarray:
    art = _art()
    key = theme.key

    if key == 1:  # 灰港
        if index == 0:  # manhole cover
            art.disc(12, 12, 8.0, mix(theme.floor_lo, INK, 0.4), outline=INK, width=1)
            art.disc(12, 12, 6.2, mix(theme.top, theme.floor_lo, 0.45))
            for ang in (0, 45, 90, 135):
                a = math.radians(ang)
                art.line([(12 - 5 * math.cos(a), 12 - 5 * math.sin(a)),
                          (12 + 5 * math.cos(a), 12 + 5 * math.sin(a))], shade(theme.top, 0.72), 1)
            art.disc(12, 12, 1.8, shade(theme.top, 0.66))
        elif index == 1:  # puddle with teal sheen
            art.poly([(2, 15), (6, 9), (14, 7), (21, 11), (22, 17), (15, 21), (6, 20)],
                     (16, 44, 54))
            art.rect(7, 12, 8, 1, theme.accent2)
            art.rect(9, 14, 6, 1, shade(theme.accent2, 0.7))
            art.rect(6, 11, 3, 1, shade(theme.accent2, 1.25))
        else:  # cable run with clamps
            art.line([(0, 8), (6, 10), (12, 9), (18, 12), (23, 11)], (26, 24, 34), 2)
            art.line([(0, 8), (6, 10), (12, 9), (18, 12), (23, 11)], (58, 52, 68), 1)
            art.rect(8, 7, 3, 4, theme.accent2, outline=INK, width=1)
            art.rect(15, 10, 3, 4, theme.accent2, outline=INK, width=1)

    elif key == 2:  # 霓虹坡
        if index == 0:  # painted arrow
            art.poly([(2, 10), (13, 10), (13, 6), (22, 12), (13, 18), (13, 14), (2, 14)],
                     theme.accent, outline=INK, width=1)
            art.rect(3, 11, 8, 1, shade(theme.accent, 1.4))
        elif index == 1:  # neon spill
            art.poly([(3, 10), (9, 4), (18, 6), (21, 13), (15, 20), (6, 18)],
                     mix(theme.floor, MAGENTA, 0.18))
            art.poly([(6, 10), (11, 6), (17, 8), (18, 13), (13, 17), (8, 15)],
                     mix(theme.floor, MAGENTA, 0.34))
            art.poly([(9, 10), (12, 8), (16, 10), (15, 14), (10, 14)],
                     mix(theme.floor, MAGENTA, 0.58))
            art.rect(5, 5, 2, 2, theme.accent)
            art.rect(18, 15, 2, 2, theme.accent2)
        else:  # graffiti tag
            art.line([(3, 16), (7, 6), (10, 15), (14, 7), (18, 16)], theme.accent2, 2)
            art.line([(4, 11), (20, 10)], theme.accent, 1)
            art.rect(19, 5, 3, 3, theme.accent)

    elif key == 3:  # 环状线
        if index == 0:  # worn warning paint
            art.rect(0, 10, 24, 4, theme.accent)
            art.rect(2, 11, 3, 2, theme.floor)
            art.rect(11, 11, 4, 2, theme.floor)
            art.rect(19, 11, 3, 2, theme.floor)
        elif index == 1:  # oil slick
            art.poly([(3, 14), (8, 9), (16, 8), (21, 13), (16, 18), (7, 18)], (24, 22, 30))
            art.rect(8, 12, 7, 1, theme.accent2)
            art.rect(10, 14, 5, 1, shade(theme.accent2, 0.65))
        else:  # sleeper bolt plate
            art.rect(5, 5, 14, 14, mix(theme.top, theme.floor, 0.45), outline=INK, width=1)
            art.rect(7, 7, 10, 10, mix(theme.top, theme.floor, 0.6))
            _rivets(art, theme.top_hi, [(7, 7), (15, 7), (7, 15), (15, 15)])

    elif key == 4:  # 白盐区
        if index == 0:  # salt crust patch
            art.poly([(3, 9), (9, 4), (17, 6), (21, 12), (17, 19), (8, 20), (3, 15)],
                     theme.floor_hi)
            art.poly([(7, 9), (12, 7), (16, 10), (13, 15), (8, 14)], theme.accent2)
            art.rect(5, 17, 2, 2, theme.accent2)
        elif index == 1:  # toxic drip stain
            art.poly([(8, 6), (16, 6), (15, 14), (13, 20), (11, 20), (9, 14)],
                     mix(theme.floor, GREEN, 0.30))
            art.poly([(10, 8), (14, 8), (13, 15), (11, 15)], GREEN)
            art.rect(11, 19, 2, 2, GREEN)
        else:  # warning sign
            art.poly([(12, 3), (21, 19), (3, 19)], theme.accent, outline=INK, width=1)
            art.rect(11, 9, 2, 7, INK)
            art.rect(11, 17, 2, 2, INK)

    elif key == 5:  # 天顶塔
        if index == 0:  # polished reflection streak
            art.poly([(4, 16), (12, 5), (16, 5), (8, 17)], mix(theme.floor, WHITE, 0.20))
            art.poly([(12, 18), (19, 8), (21, 9), (14, 19)], mix(theme.floor, CYAN, 0.22))
        elif index == 1:  # floor arrow
            art.poly([(4, 9), (13, 9), (13, 6), (21, 12), (13, 18), (13, 15), (4, 15)],
                     theme.accent, outline=INK, width=1)
            art.rect(5, 10, 7, 1, shade(theme.accent, 1.4))
        else:  # panel joint and screws
            art.rect(0, 11, 24, 1, shade(theme.floor, 0.70))
            art.rect(11, 0, 1, 24, shade(theme.floor, 0.70))
            for px, py in ((4, 4), (18, 4), (4, 18), (18, 18)):
                art.rect(px, py, 2, 2, shade(theme.floor, 0.58))
                art.rect(px, py, 1, 1, theme.floor_hi)

    else:  # d6
        if index == 0:  # geometric triangle outline
            art.poly([(12, 3), (21, 18), (3, 18)], None, outline=theme.accent, width=2)
            art.rect(11, 9, 2, 6, theme.accent)
        elif index == 1:  # halftone cluster
            for gy in range(3, 21, 3):
                for gx in range(3 + (gy % 6), 22, 3):
                    art.disc(gx, gy, 1.0, shade(theme.accent2, 0.85))
        else:  # colour arc
            art.ring(12, 20, 10, theme.accent, 3)
            art.ring(12, 20, 6, theme.accent3, 2)
    return art.pixels(outline=None)


# ------------------------------------------------------------------- void

def _void_tile() -> np.ndarray:
    art = _art(NIGHT)
    rng = seeded("void")
    art.rect(0, 0, TILE, TILE, NIGHT)
    for _ in range(26):
        art.rect(rng.randrange(TILE), rng.randrange(TILE), 1, 1, mix(NIGHT, (58, 34, 110), 0.35))
    for _ in range(14):
        art.rect(rng.randrange(TILE), rng.randrange(TILE), 1, 1, mix(NIGHT, (120, 124, 132), 0.30))
    return art.pixels(outline=None)


# ------------------------------------------------------------- tile build

def build_tiles() -> dict[str, np.ndarray]:
    tiles: dict[str, np.ndarray] = {}
    for theme in THEMES:
        for v in range(4):
            tiles[f"tile_d{theme.key}_floor{v}"] = _floor_tile(theme, v)
        for v in range(2):
            tiles[f"tile_d{theme.key}_wall_top{v}"] = _wall_top(theme, v)
            tiles[f"tile_d{theme.key}_wall_face{v}"] = _wall_face(theme, v)
        tiles[f"tile_d{theme.key}_pillar"] = _pillar(theme)
        tiles[f"tile_d{theme.key}_hazard"] = _hazard(theme)
        for d in range(3):
            tiles[f"tile_d{theme.key}_deco{d}"] = _deco(theme, d)
    tiles["tile_void"] = _void_tile()
    return tiles


def save_tiles(tiles: dict[str, np.ndarray]) -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for name, pixels in tiles.items():
        Image.fromarray(pixels).save(OUT_DIR / f"{name}.png")
    return len(tiles)


# --------------------------------------------------------------- preview

def _font(size: int):
    for name in ("consola.ttf", "arial.ttf", "segoeui.ttf"):
        try:
            return ImageFont.truetype(f"C:/Windows/Fonts/{name}", size)
        except OSError:
            continue
    return ImageFont.load_default()


ORDER = ["floor0", "floor1", "floor2", "floor3", "wall_top0", "wall_top1",
         "wall_face0", "wall_face1", "pillar", "hazard", "deco0", "deco1", "deco2"]


def build_sheet(tiles: dict[str, np.ndarray]) -> Image.Image:
    cell = TILE * ZOOM
    pad = 6
    label_w = 128
    head_h = 22
    cap_h = 14
    row_h = cell + cap_h + pad
    cols = len(ORDER)

    groups = [(f"d{t.key}  {t.cn} {t.en}", [f"tile_d{t.key}_{n}" for n in ORDER]) for t in THEMES]
    groups.append(("void", ["tile_void"]))

    width = label_w + cols * (cell + pad) + pad
    height = head_h + len(groups) * row_h + pad
    sheet = Image.new("RGB", (width, height), (26, 20, 56))
    draw = ImageDraw.Draw(sheet)
    f_title = _font(15)
    f_name = _font(11)
    f_small = _font(10)

    draw.text((8, 4), "CHROMA NIGHTWALK - WORLD TILES  24x24 (3x zoom)", font=f_title,
              fill=(236, 232, 220))
    for gi, (label, names) in enumerate(groups):
        y = head_h + gi * row_h
        draw.rectangle([2, y, width - 4, y + row_h - pad // 2], outline=(72, 78, 110))
        draw.text((8, y + 4), label, font=f_name, fill=(255, 221, 0))
        for ci, name in enumerate(names):
            x = label_w + ci * (cell + pad)
            sheet.paste(Image.fromarray(tiles[name]).resize((cell, cell), Image.NEAREST), (x, y + 4))
            draw.rectangle([x - 1, y + 3, x + cell, y + 4 + cell], outline=(16, 12, 28))
            draw.text((x + 1, y + 6 + cell), name.replace(f"tile_d{gi + 1}_", "").replace("tile_", ""),
                      font=f_small, fill=(168, 172, 180))
    return sheet


def build_sheet_district(tiles: dict[str, np.ndarray], theme: Theme) -> Image.Image:
    cell = TILE * ZOOM
    pad = 8
    head_h = 26
    cap_h = 14
    names = [f"tile_d{theme.key}_{n}" for n in ORDER]
    cols = 7
    rows = (len(names) + cols - 1) // cols
    width = cols * (cell + pad) + pad
    height = head_h + rows * (cell + cap_h + pad) + pad
    sheet = Image.new("RGB", (width, height), (26, 20, 56))
    draw = ImageDraw.Draw(sheet)
    draw.text((8, 5), f"d{theme.key}  {theme.cn}  {theme.en}", font=_font(16), fill=(255, 221, 0))
    f_small = _font(11)
    for i, name in enumerate(names):
        x = pad + (i % cols) * (cell + pad)
        y = head_h + (i // cols) * (cell + cap_h + pad)
        sheet.paste(Image.fromarray(tiles[name]).resize((cell, cell), Image.NEAREST), (x, y))
        draw.rectangle([x - 1, y - 1, x + cell, y + cell], outline=(16, 12, 28))
        draw.text((x + 1, y + cell + 2), name.replace(f"tile_d{theme.key}_", ""), font=f_small,
                  fill=(168, 172, 180))
    return sheet


# ------------------------------------------------------------- room mock

ROOM = {
    1: dict(walls=[(6, 6), (6, 7), (7, 7)],
            pillars=[(12, 4), (12, 5), (15, 14)],
            hazards=[(3, 11), (3, 12), (3, 13)],
            decos=[(8, 3, 0), (10, 15, 1), (16, 6, 2), (4, 17, 0), (13, 12, 1)],
            players=[(9, 8), (14, 10), (6, 15)]),
    2: dict(walls=[(9, 4), (10, 4), (11, 4), (11, 5)],
            pillars=[(6, 9), (6, 10), (14, 15)],
            hazards=[(16, 3), (16, 4), (17, 4)],
            decos=[(5, 14, 0), (8, 2, 1), (12, 11, 2), (17, 16, 1), (3, 8, 0)],
            players=[(9, 8), (14, 10), (6, 15)]),
    3: dict(walls=[(4, 12), (4, 13), (5, 13)],
            pillars=[(10, 3), (10, 4), (15, 9)],
            hazards=[(13, 6), (13, 7), (13, 8)],
            decos=[(7, 5, 0), (9, 16, 1), (16, 12, 2), (3, 9, 0), (17, 3, 1)],
            players=[(9, 8), (14, 10), (6, 15)]),
    4: dict(walls=[(12, 13), (12, 14), (13, 14)],
            pillars=[(5, 4), (5, 5), (15, 15)],
            hazards=[(8, 9), (8, 10), (9, 10)],
            decos=[(4, 12, 0), (11, 3, 1), (17, 8, 2), (15, 3, 0), (6, 17, 1)],
            players=[(9, 8), (14, 10), (6, 15)]),
    5: dict(walls=[(7, 13), (7, 14), (8, 14)],
            pillars=[(13, 5), (13, 6), (4, 9)],
            hazards=[(10, 10), (10, 11), (11, 11)],
            decos=[(6, 3, 0), (9, 17, 1), (16, 7, 2), (2, 13, 1), (14, 15, 0)],
            players=[(9, 8), (14, 10), (6, 15)]),
    6: dict(walls=[(5, 5), (5, 6), (6, 6), (10, 14), (10, 15)],
            pillars=[(13, 4), (13, 5), (16, 13)],
            hazards=[(9, 9), (9, 10), (10, 10)],
            decos=[(3, 7, 0), (7, 12, 1), (15, 8, 2), (12, 2, 0), (17, 17, 1)],
            players=[(9, 8), (14, 10), (6, 15)]),
}


def build_room(tiles: dict[str, np.ndarray], theme: Theme) -> Image.Image:
    """20x20 tile mock room following the engine rules.

    Floor everywhere; a one tile wall border; a wall tile shows its front
    face when the tile to its south is floor, otherwise the roof.
    """
    grid = 20
    rng = seeded("room", theme.key)
    variants = [[rng.randrange(4) for _ in range(grid)] for _ in range(grid)]

    layout = ROOM[theme.key]
    walls = set()
    for r in range(grid):
        for c in range(grid):
            if r in (0, grid - 1) or c in (0, grid - 1):
                walls.add((r, c))
    walls |= set(layout["walls"])
    pillars = set(layout["pillars"])
    hazards = set(layout["hazards"])
    decos = {(d[0], d[1]): d[2] for d in layout["decos"]}

    img = Image.new("RGB", (grid * TILE, grid * TILE))
    for r in range(grid):
        for c in range(grid):
            x, y = c * TILE, r * TILE
            if (r, c) in pillars:
                img.paste(Image.fromarray(tiles[f"tile_d{theme.key}_pillar"]), (x, y))
                continue
            if (r, c) in hazards:
                img.paste(Image.fromarray(tiles[f"tile_d{theme.key}_hazard"]), (x, y))
                continue
            if (r, c) in walls:
                below = (r + 1, c)
                below_floor = (r + 1 < grid) and (below not in walls) and (below not in pillars)
                name = (f"tile_d{theme.key}_wall_face{variants[r][c] % 2}" if below_floor
                        else f"tile_d{theme.key}_wall_top{variants[r][c] % 2}")
                img.paste(Image.fromarray(tiles[name]), (x, y))
                continue
            floor = Image.fromarray(tiles[f"tile_d{theme.key}_floor{variants[r][c]}"])
            if (r, c) in decos:
                deco = Image.fromarray(tiles[f"tile_d{theme.key}_deco{decos[(r, c)]}"])
                base = np.asarray(floor).copy()
                over = np.asarray(deco)
                mask = over.sum(axis=2) > 0
                base[mask] = over[mask]
                floor = Image.fromarray(base)
            img.paste(floor, (x, y))

    _paste_player(img, layout["players"])
    return img


def _paste_player(room: Image.Image, positions):
    """Overlay a character sprite so sprite/floor readability can be judged.

    The character art stores transparency as RGB(0,0,0), so it is keyed out
    here rather than pasted as a black rectangle.
    """
    src = BUILD_DIR / "player_rei_idle0.png"
    if not src.exists():
        return
    img = Image.open(src).convert("RGB")
    if img.size[0] != 48:
        img = img.resize((48, 48), Image.NEAREST)
    arr = np.asarray(img).copy()
    mask = arr.sum(axis=2) > 0
    sprite = Image.fromarray(arr)
    for r, c in positions:
        base = np.asarray(room.crop((c * TILE, r * TILE + TILE - 44,
                                     c * TILE + 48, r * TILE + TILE + 4))).copy()
        base[mask] = arr[mask]
        room.paste(Image.fromarray(base), (c * TILE, r * TILE + TILE - 44))


# ------------------------------------------------------------------- main

def verify_tiles(tiles: dict[str, np.ndarray]) -> list[str]:
    """Cheap contract check: size, RGB, and the transparency key."""
    problems: list[str] = []
    for name, arr in tiles.items():
        if arr.shape != (TILE, TILE, 3):
            problems.append(f"{name}: unexpected shape {arr.shape}")
        black = arr.sum(axis=2) == 0
        if "_deco" in name:
            if not black.any():
                problems.append(f"{name}: overlay has no RGB(0,0,0) transparent pixels")
            if black.all():
                problems.append(f"{name}: overlay is completely empty")
        elif black.any():
            problems.append(f"{name}: opaque tile contains RGB(0,0,0)")
        if arr.max() == 0:
            problems.append(f"{name}: tile is black")
    return problems


def main() -> int:
    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    tiles = build_tiles()
    count = save_tiles(tiles)

    problems = verify_tiles(tiles)
    if problems:
        for p in problems:
            print("FAIL", p)
    else:
        print(f"verify: {count} tiles ok (24x24 RGB, decos keyed on RGB(0,0,0))")

    build_sheet(tiles).save(BUILD_DIR / "tiles_sheet.png")
    for theme in THEMES:
        build_sheet_district(tiles, theme).save(BUILD_DIR / f"tiles_sheet_d{theme.key}.png")
        build_room(tiles, theme).save(BUILD_DIR / f"tiles_room_d{theme.key}.png")

    for theme in THEMES:
        lum = []
        for v in range(4):
            arr = tiles[f"tile_d{theme.key}_floor{v}"].astype(np.float32)
            lum.append(float(arr.mean()))
        print(f"d{theme.key} {theme.cn:<5} floor mean luma: "
              + ", ".join(f"{v}:{l:.0f} ({l / 2.55:.0f}%)" for v, l in enumerate(lum)))
    print(f"tiles: {count} -> {OUT_DIR}")
    print(f"sheet -> {BUILD_DIR / 'tiles_sheet.png'}")
    return 1 if problems else 0


if __name__ == "__main__":
    raise SystemExit(main())
