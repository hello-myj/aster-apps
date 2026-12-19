"""ChromaNightwalk procedural icon set (32x32).

House style, matching tools/art/characters.py:

* hard ink outlines, flat cel shading with hard-edged shadows,
* high-saturation clashing colours, halftone-free bold shapes,
* no anti-aliasing anywhere (the artlib canvas is supersampled 4x and reduced
  with nearest sampling).

Weapon icons are side-view silhouettes drawn on a rotated local frame so the
whole set shares a single pose - the muzzle points to the upper right, the grip
falls to the lower right and the key light always comes from the upper left.
UI glyphs are bold monochrome shapes with a sticker outline so the engine can
draw them over any colour; map node icons reuse the same shapes in a strong
node colour.

Run from the project root:

    python tools\\art\\icons.py
"""

from __future__ import annotations

import json
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from artlib import (ASH, CYAN, GREEN, HUES, INK, MAGENTA, NIGHT, ORANGE, PAPER,
                    PURPLE, RED, SLATE, STEEL, WHITE, YELLOW, Art, mix, shade)

ROOT = Path(__file__).resolve().parent.parent.parent
OUT_DIR = ROOT / "art" / "gen" / "icons"
BUILD_DIR = ROOT / "build" / "art"

SIZE = 32
GREY = STEEL          # mid grey preview background
ZOOM = 4              # contact sheet zoom factor

GRIP = SLATE
GRIP_DARK = shade(SLATE, 0.55)
LIGHT = WHITE

_FONT = ImageFont.load_default()


# ---------------------------------------------------------------------------
# geometry helpers
# ---------------------------------------------------------------------------


def _clip(poly, nx, ny, c, above):
    """Sutherland-Hodgman clip of a polygon against the half plane nx*x+ny*y=c.

    ``above`` keeps the side the normal points to.
    """
    out = []
    count = len(poly)
    for i in range(count):
        a = poly[i]
        b = poly[(i + 1) % count]
        da = nx * a[0] + ny * a[1] - c
        db = nx * b[0] + ny * b[1] - c
        ina = da >= 0 if above else da <= 0
        inb = db >= 0 if above else db <= 0
        if ina:
            out.append(a)
        if ina != inb and da != db:
            t = da / (da - db)
            out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t))
    return out


def _disc_pts(cx, cy, r, n=18):
    return [(cx + r * math.cos(2 * math.pi * i / n),
             cy + r * math.sin(2 * math.pi * i / n)) for i in range(n)]


def _inset(p, centre, dist):
    dx, dy = centre[0] - p[0], centre[1] - p[1]
    length = math.hypot(dx, dy) or 1.0
    return (p[0] + dx / length * dist, p[1] + dy / length * dist)


def _rot_quad(cx, cy, dx, dy, length, half_width):
    """Rectangle centred on (cx, cy) pointing along (dx, dy)."""
    px, py = -dy, dx
    hx, hy = dx * length / 2, dy * length / 2
    wx, wy = px * half_width, py * half_width
    return [(cx - hx - wx, cy - hy - wy), (cx + hx - wx, cy + hy - wy),
            (cx + hx + wx, cy + hy + wy), (cx - hx + wx, cy - hy + wy)]


class Frame:
    """Local drawing frame: +x points forward, +y points down.

    Local coordinates are rotated into icon space, so every weapon shares the
    same diagonal pose and the same light direction.
    """

    def __init__(self, origin=(16.0, 16.0), angle=-32.0, scale=1.0, off=(0.0, 0.0)):
        rad = math.radians(angle)
        self.cos = math.cos(rad)
        self.sin = math.sin(rad)
        self.ox, self.oy = origin
        self.s = scale
        self.offx, self.offy = off
        # key light at the icon-space upper left -> shadows fall lower right
        self.shadow = (0.7071 * (self.cos + self.sin), 0.7071 * (self.cos - self.sin))
        self.light = (-self.shadow[0], -self.shadow[1])

    # -- placement --
    def pt(self, x, y):
        x = (x + self.offx) * self.s
        y = (y + self.offy) * self.s
        return (self.ox + x * self.cos - y * self.sin,
                self.oy + x * self.sin + y * self.cos)

    # -- primitives --
    def poly(self, art, pts, color):
        art.poly([self.pt(*p) for p in pts], color)
        return self

    def rect(self, art, x, y, w, h, color):
        return self.poly(art, [(x, y), (x + w, y), (x + w, y + h), (x, y + h)], color)

    def disc(self, art, cx, cy, r, color):
        art.disc(*self.pt(cx, cy), r * self.s, color)
        return self

    def line(self, art, pts, color, width=1.0):
        art.line([self.pt(*p) for p in pts], color, width)
        return self

    def stroke(self, art, pts, width, color):
        """Thick polyline drawn as quads plus round joins."""
        half = width * 0.5
        for i in range(len(pts) - 1):
            x0, y0 = pts[i]
            x1, y1 = pts[i + 1]
            dx, dy = x1 - x0, y1 - y0
            length = math.hypot(dx, dy) or 1.0
            nx, ny = -dy / length * half, dx / length * half
            self.poly(art, [(x0 + nx, y0 + ny), (x1 + nx, y1 + ny),
                            (x1 - nx, y1 - ny), (x0 - nx, y0 - ny)], color)
        for x, y in pts:
            self.disc(art, x, y, half, color)
        return self

    # -- shape generators --
    @staticmethod
    def ellipse_pts(cx, cy, rx, ry, n=20, phase=0.0):
        return [(cx + rx * math.cos(phase + 2 * math.pi * i / n),
                 cy + ry * math.sin(phase + 2 * math.pi * i / n)) for i in range(n)]

    @staticmethod
    def arc_pts(cx, cy, r, a0, a1, n=12):
        return [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / n)),
                 cy + r * math.sin(math.radians(a0 + (a1 - a0) * i / n)))
                for i in range(n + 1)]

    # -- cel shading --
    def shade(self, art, pts, base, dark, shadow=True):
        """Fill a shape and lay a hard-edged shadow over its lower right flank.

        The shadow only covers the outer third so the body colour stays the
        loudest thing in the icon.
        """
        self.poly(art, pts, base)
        if shadow and dark is not None:
            nx, ny = self.shadow
            values = [nx * p[0] + ny * p[1] for p in pts]
            cut = min(values) + 0.68 * (max(values) - min(values))
            sub = _clip(pts, nx, ny, cut, above=True)
            if len(sub) >= 3:
                self.poly(art, sub, dark)
        return self

    def highlight(self, art, pts, color=PAPER, width=1.0, inset=0.7, threshold=0.3):
        """Paper highlight along the edges that face the key light."""
        cx = sum(p[0] for p in pts) / len(pts)
        cy = sum(p[1] for p in pts) / len(pts)
        lx, ly = self.light
        count = len(pts)
        for i in range(count):
            a = pts[i]
            b = pts[(i + 1) % count]
            ex, ey = b[0] - a[0], b[1] - a[1]
            length = math.hypot(ex, ey) or 1.0
            nx, ny = ey / length, -ex / length
            mx, my = (a[0] + b[0]) * 0.5 - cx, (a[1] + b[1]) * 0.5 - cy
            if nx * mx + ny * my < 0:
                nx, ny = -nx, -ny
            if nx * lx + ny * ly < threshold:
                continue
            self.stroke(art, [_inset(a, (cx, cy), inset), _inset(b, (cx, cy), inset)],
                        width, color)
        return self


def _pal(hue):
    body = HUES[hue]
    return {"body": body, "dark": shade(body, 0.66), "lite": mix(body, WHITE, 0.5)}


# ---------------------------------------------------------------------------
# weapon icons
# ---------------------------------------------------------------------------


def _needle(f, art, c):
    """pistol - slim single shot with a colour needle spike."""
    slide = [(-7.0, -4.0), (2.0, -4.0), (2.0, -0.8), (-7.0, -0.8)]
    f.shade(art, slide, c["body"], c["dark"])
    f.shade(art, [(2.0, -1.9), (9.5, -1.4), (9.5, -0.3), (2.0, -0.8)], c["body"], c["dark"])
    f.poly(art, [(9.5, -1.7), (14.5, -0.6), (9.5, 0.3)], PAPER)
    f.shade(art, [(-7.0, -0.8), (2.0, -0.8), (2.0, 2.4), (-7.0, 2.4)], c["body"], c["dark"])
    f.shade(art, [(-6.4, 2.4), (-2.2, 2.4), (-3.6, 8.8), (-7.8, 8.8)], GRIP, GRIP_DARK)
    f.highlight(art, slide, PAPER, 1.1, 0.6)
    f.line(art, [(-6.4, 4.8), (-2.6, 4.8)], INK, 1.0)
    f.line(art, [(-5.8, 6.6), (-2.0, 6.6)], INK, 1.0)


def _frost_rail(f, art, c):
    """rail - long twin rail with a frozen core beam."""
    f.shade(art, [(-11.0, -2.6), (11.0, -2.6), (11.0, 2.6), (-11.0, 2.6)], c["body"], c["dark"])
    f.shade(art, [(-11.0, -5.4), (8.0, -5.4), (8.0, -2.6), (-11.0, -2.6)], c["body"], c["dark"])
    f.shade(art, [(-11.0, 2.6), (8.0, 2.6), (8.0, 5.0), (-11.0, 5.0)], c["body"], c["dark"])
    f.shade(art, [(-6.0, -8.2), (0.0, -8.2), (0.0, -5.4), (-6.0, -5.4)], c["body"], c["dark"])
    f.rect(art, -4.6, -7.6, 1.8, 2.0, PAPER)
    f.rect(art, -10.0, -0.8, 21.0, 1.6, PAPER)
    f.shade(art, [(11.0, -3.4), (15.0, -4.2), (15.0, -2.2), (11.0, -2.6)], c["body"], c["dark"])
    f.shade(art, [(11.0, 2.2), (15.0, 2.2), (15.0, 4.2), (11.0, 3.4)], c["body"], c["dark"])
    f.shade(art, [(-9.0, 5.0), (-5.4, 5.0), (-6.0, 9.2), (-9.6, 9.2)], GRIP, GRIP_DARK)


def _tide_fan(f, art, c):
    """shotgun - wide flared muzzle, five colour drops."""
    f.shade(art, [(-13.0, -1.2), (-8.0, -2.8), (-8.0, 2.4), (-13.0, 1.6)], GRIP, GRIP_DARK)
    f.shade(art, [(-8.0, -2.8), (2.0, -2.8), (2.0, 2.6), (-8.0, 2.6)], c["body"], c["dark"])
    f.shade(art, [(2.0, -2.4), (11.0, -5.6), (11.0, 5.6), (2.0, 2.4)], c["dark"], None)
    f.stroke(art, [(3.0, -0.6), (10.0, -4.2)], 1.8, PAPER)
    f.stroke(art, [(3.0, 0.4), (10.0, 0.4)], 1.8, c["lite"])
    f.stroke(art, [(3.0, 1.4), (10.0, 4.6)], 1.8, PAPER)
    f.shade(art, [(-7.0, 2.6), (-3.4, 2.6), (-4.2, 8.2), (-7.8, 8.2)], GRIP, GRIP_DARK)


def _arc(f, art, c):
    """chain - tesla emitter throwing a live bolt."""
    f.shade(art, [(-13.0, -3.2), (-11.4, -4.8), (-4.0, -4.8), (-4.0, 4.8),
                  (-11.4, 4.8), (-13.0, 3.2)], c["body"], c["dark"])
    f.rect(art, -10.2, -4.8, 1.3, 9.6, c["dark"])
    f.rect(art, -7.2, -4.8, 1.3, 9.6, c["dark"])
    f.poly(art, [(-1.6, -5.6), (1.2, -5.6), (-0.2, -2.1), (2.6, -2.1),
                 (-1.6, 2.8), (-0.55, -1.4), (-2.65, -1.4)], PAPER)
    f.shade(art, [(-11.0, 4.8), (-7.4, 4.8), (-8.0, 9.4), (-11.6, 9.4)], GRIP, GRIP_DARK)


def _ring_blade(f, art, c):
    """orbit - a ring blade with two cutting fins."""
    f.poly(art, [(6.0, -4.0), (9.0, -11.4), (12.0, -1.6)], c["body"])
    f.poly(art, [(-3.4, 4.0), (-6.4, 11.4), (-9.4, 1.6)], c["dark"])
    f.stroke(art, f.ellipse_pts(2.0, 0.0, 8.0, 5.6, 24), 2.2, c["body"])
    f.disc(art, 2.0, 0.0, 2.4, c["dark"])
    f.disc(art, 2.0, 0.0, 1.0, PAPER)


def _azure_lance(f, art, c):
    """laser - focusing lance that snaps out a beam."""
    f.shade(art, [(-12.0, -3.4), (-1.0, -3.4), (-1.0, 3.4), (-12.0, 3.4)], c["body"], c["dark"])
    f.shade(art, [(-1.0, -4.4), (5.0, -2.4), (5.0, 2.4), (-1.0, 4.4)], c["body"], c["dark"])
    f.poly(art, [(4.0, -3.0), (8.0, 0.0), (4.0, 3.0), (0.0, 0.0)], PAPER)
    f.poly(art, [(8.0, -1.5), (15.5, -0.9), (15.5, 0.9), (8.0, 1.5)], c["body"])
    f.line(art, [(7.0, 0.0), (15.0, 0.0)], PAPER, 1.0)
    f.shade(art, [(-10.0, 3.4), (-6.4, 3.4), (-7.0, 8.6), (-10.6, 8.6)], GRIP, GRIP_DARK)


def _fang(f, art, c):
    """blade - wide cleaving arc blade."""
    f.shade(art, [(-13.0, -1.9), (-7.0, -1.9), (-7.0, 1.9), (-13.0, 1.9)], GRIP, GRIP_DARK)
    f.line(art, [(-12.0, -1.9), (-12.0, 1.9)], INK, 1.0)
    f.line(art, [(-10.0, -1.9), (-10.0, 1.9)], INK, 1.0)
    f.shade(art, [(-7.6, -4.4), (-5.2, -4.4), (-5.2, 4.4), (-7.6, 4.4)], c["dark"], None)
    blade = [(-5.2, -2.6), (3.0, -4.4), (15.0, -1.6), (11.0, 1.0), (1.0, 2.8), (-5.2, 2.4)]
    f.shade(art, blade, c["body"], c["dark"])
    f.highlight(art, blade, PAPER, 1.1, 0.7)


def _sakura_burst(f, art, c):
    """burst - triple barrel point fire."""
    f.shade(art, [(-9.0, -4.4), (0.0, -4.4), (0.0, 3.4), (-9.0, 3.4)], c["body"], c["dark"])
    f.shade(art, [(0.0, -4.8), (9.0, -4.8), (9.0, -2.6), (0.0, -2.6)], c["body"], c["dark"])
    f.shade(art, [(0.0, -1.8), (11.0, -1.8), (11.0, 0.4), (0.0, 0.4)], c["body"], c["dark"])
    f.shade(art, [(0.0, 1.0), (9.0, 1.0), (9.0, 3.2), (0.0, 3.2)], c["body"], c["dark"])
    f.poly(art, [(9.0, -3.4), (13.5, -6.2), (11.0, -2.6)], PAPER)
    f.poly(art, [(11.0, -0.6), (14.5, -0.4), (11.0, 0.6)], PAPER)
    f.poly(art, [(9.0, 2.2), (13.0, 4.6), (11.0, 1.2)], PAPER)
    f.shade(art, [(-8.0, 3.4), (-4.4, 3.4), (-5.2, 8.6), (-8.8, 8.6)], GRIP, GRIP_DARK)


def _crimson_lotus(f, art, c):
    """lob - stubby grenade launcher spitting a lotus bomb."""
    f.shade(art, [(-9.0, -3.8), (0.5, -3.8), (0.5, 3.8), (-9.0, 3.8)], c["body"], c["dark"])
    f.shade(art, [(0.5, -5.0), (5.5, -5.8), (5.5, 5.8), (0.5, 5.0)], c["dark"], None)
    f.rect(art, 3.4, -2.6, 1.8, 5.2, INK)
    f.highlight(art, [(-9.0, -3.8), (0.5, -3.8), (0.5, 3.8), (-9.0, 3.8)], PAPER, 1.0, 0.6)
    f.shade(art, [(-7.0, 3.8), (-3.4, 3.8), (-4.2, 9.4), (-7.8, 9.4)], GRIP, GRIP_DARK)
    bomb = (10.5, -1.0)
    for i in range(5):
        ang = math.radians(-90 + i * 72)
        tip = (bomb[0] + math.cos(ang) * 5.0, bomb[1] + math.sin(ang) * 5.0)
        left = (bomb[0] + math.cos(ang - 0.55) * 3.0, bomb[1] + math.sin(ang - 0.55) * 3.0)
        right = (bomb[0] + math.cos(ang + 0.55) * 3.0, bomb[1] + math.sin(ang + 0.55) * 3.0)
        f.poly(art, [tip, left, bomb], c["body"])
        f.poly(art, [tip, right, bomb], c["dark"])
    f.disc(art, bomb[0], bomb[1], 2.6, PAPER)


def _moon_saw(f, art, c):
    """boomerang - toothed saw disc that flies out and returns."""
    f.stroke(art, f.arc_pts(1.0, 0.0, 11.6, 120.0, 250.0, 12), 2.0, c["dark"])
    teeth = []
    for i in range(12):
        a = 2 * math.pi * i / 12
        teeth.append((3.0 + math.cos(a) * 8.8, math.sin(a) * 8.8))
        a += math.pi / 12
        teeth.append((3.0 + math.cos(a) * 6.4, math.sin(a) * 6.4))
    f.poly(art, teeth, c["body"])
    f.disc(art, 3.0, 0.0, 4.6, c["lite"])
    f.disc(art, 3.0, 0.0, 2.6, GRIP)
    f.disc(art, 3.0, 0.0, 1.1, PAPER)


def _night_nova(f, art, c):
    """nova - a core that bursts outward from the caster."""
    f.stroke(art, f.ellipse_pts(0.0, 0.0, 12.4, 8.4, 24), 1.4, c["dark"])
    for i in range(8):
        ang = 2 * math.pi * i / 8
        tip = (math.cos(ang) * 11.0, math.sin(ang) * 11.0)
        a = (math.cos(ang - 0.34) * 4.6, math.sin(ang - 0.34) * 4.6)
        b = (math.cos(ang + 0.34) * 4.6, math.sin(ang + 0.34) * 4.6)
        f.poly(art, [tip, a, b], c["body"])
    f.disc(art, 0.0, 0.0, 4.6, PAPER)
    f.disc(art, 0.0, 0.0, 2.4, c["body"])


def _eclipse(f, art, c):
    """heavy - slow heavy shell with a big muzzle brake."""
    f.shade(art, [(-11.0, -5.2), (1.0, -5.2), (1.0, 5.2), (-11.0, 5.2)], c["body"], c["dark"])
    f.shade(art, [(1.0, -4.0), (12.0, -4.0), (12.0, 4.0), (1.0, 4.0)], c["body"], c["dark"])
    f.shade(art, [(12.0, -5.6), (15.5, -5.6), (15.5, 5.6), (12.0, 5.6)], c["dark"], None)
    f.rect(art, 12.6, -4.0, 2.2, 1.6, PAPER)
    f.rect(art, 12.6, 2.4, 2.2, 1.6, PAPER)
    f.highlight(art, [(1.0, -4.0), (12.0, -4.0), (12.0, 4.0), (1.0, 4.0)], PAPER, 1.0, 0.6)
    f.shade(art, [(-9.0, 5.2), (-5.0, 5.2), (-6.0, 9.2), (-10.0, 9.2)], GRIP, GRIP_DARK)
    f.stroke(art, [(-8.0, -5.2), (-6.0, -8.6)], 1.6, c["body"])


def _gold_bee(f, art, c):
    """rapid - light SMG with a stinger muzzle."""
    f.shade(art, [(-7.0, -3.8), (3.0, -3.8), (3.0, 1.6), (-7.0, 1.6)], c["body"], c["dark"])
    f.shade(art, [(3.0, -1.6), (9.0, -1.6), (9.0, 0.4), (3.0, 0.4)], c["body"], c["dark"])
    f.poly(art, [(9.0, -1.8), (13.5, -0.6), (9.0, 0.6)], c["lite"])
    f.shade(art, [(-3.2, 1.6), (0.2, 1.6), (0.8, 7.2), (-2.6, 7.2)], GRIP, GRIP_DARK)
    f.shade(art, [(-7.0, 1.6), (-3.6, 1.6), (-4.4, 6.6), (-7.8, 6.6)], GRIP, GRIP_DARK)
    f.rect(art, -5.8, -3.8, 1.8, 5.4, INK)
    f.rect(art, -1.6, -3.8, 1.4, 5.4, INK)
    f.highlight(art, [(-7.0, -3.8), (3.0, -3.8), (3.0, 1.6), (-7.0, 1.6)], PAPER, 1.0, 0.6)


def _sand_rain(f, art, c):
    """shotgun - twin barrel that scatters colour sand."""
    f.shade(art, [(-9.0, -3.2), (1.0, -3.2), (1.0, 3.2), (-9.0, 3.2)], c["body"], c["dark"])
    f.shade(art, [(1.0, -3.4), (10.0, -3.4), (10.0, -0.8), (1.0, -0.8)], c["body"], c["dark"])
    f.shade(art, [(1.0, 0.8), (10.0, 0.8), (10.0, 3.4), (1.0, 3.4)], c["body"], c["dark"])
    for angle, r in ((-66, 1.1), (-44, 1.2), (-16, 1.3), (16, 1.3), (44, 1.2), (66, 1.1)):
        rad = math.radians(angle)
        f.disc(art, 8.0 + math.cos(rad) * 7.4, math.sin(rad) * 7.4, r, PAPER)
    f.shade(art, [(-8.0, 3.2), (-4.4, 3.2), (-5.2, 8.4), (-8.8, 8.4)], GRIP, GRIP_DARK)


def _thunder_drop(f, art, c):
    """lob - long mortar with a bell muzzle and a bolt mark."""
    f.shade(art, [(-10.0, -3.6), (7.0, -3.6), (7.0, 3.6), (-10.0, 3.6)], c["body"], c["dark"])
    f.shade(art, [(7.0, -5.4), (12.0, -5.4), (12.0, 5.4), (7.0, 5.4)], c["body"], c["dark"])
    f.rect(art, 10.0, -2.6, 2.0, 5.2, INK)
    f.poly(art, [(-7.0, -3.6), (-3.6, -0.6), (-5.6, -0.6), (-1.2, 3.6),
                 (-3.6, 3.6), (-6.4, 0.6), (-4.6, 0.6)], PAPER)
    f.shade(art, [(-9.0, 3.6), (-5.4, 3.6), (-6.2, 9.0), (-9.8, 9.0)], GRIP, GRIP_DARK)


def _yellow_bolt(f, art, c):
    """pistol - heavy single shot revolver."""
    f.shade(art, [(-9.0, -4.8), (2.0, -4.8), (2.0, -1.0), (-9.0, -1.0)], c["body"], c["dark"])
    f.shade(art, [(2.0, -3.4), (11.0, -3.4), (11.0, -0.6), (2.0, -0.6)], c["body"], c["dark"])
    f.shade(art, [(-9.0, -1.0), (2.0, -1.0), (2.0, 2.6), (-9.0, 2.6)], c["body"], c["dark"])
    f.disc(art, -1.0, 0.6, 3.4, c["dark"])
    f.disc(art, -1.0, 0.6, 1.6, INK)
    f.shade(art, [(-8.6, 2.6), (-4.6, 2.6), (-5.6, 8.6), (-9.6, 8.6)], GRIP, GRIP_DARK)
    f.highlight(art, [(-9.0, -4.8), (2.0, -4.8), (2.0, -1.0), (-9.0, -1.0)], PAPER, 1.0, 0.6)


def _swarm(f, art, c):
    """homing - twin missile pod."""
    f.shade(art, [(-12.0, -4.8), (-5.0, -4.8), (-5.0, 4.8), (-12.0, 4.8)], c["body"], c["dark"])
    f.disc(art, -7.6, -2.6, 1.6, INK)
    f.disc(art, -7.6, 2.6, 1.6, INK)
    f.shade(art, [(-11.0, 4.8), (-7.4, 4.8), (-8.0, 8.8), (-11.6, 8.8)], GRIP, GRIP_DARK)
    for base, direction in (((-5.0, -2.5), (1.0, -0.25)), ((-5.0, 2.5), (1.0, 0.30))):
        bx, by = base
        dx, dy = direction
        px, py = -dy, dx
        f.poly(art, [(bx - px * 1.4, by - py * 1.4),
                     (bx + dx * 7.6 - px * 1.4, by + dy * 7.6 - py * 1.4),
                     (bx + dx * 7.6 + px * 1.4, by + dy * 7.6 + py * 1.4),
                     (bx + px * 1.4, by + py * 1.4)], PAPER)
        f.poly(art, [(bx + dx * 11.2, by + dy * 11.2),
                     (bx + dx * 7.0 - px * 1.4, by + dy * 7.0 - py * 1.4),
                     (bx + dx * 7.0 + px * 1.4, by + dy * 7.0 + py * 1.4)], c["body"])
        f.poly(art, [(bx - dx * 3.0 - px * 3.4, by - dy * 3.0 - py * 3.4),
                     (bx - px * 1.3, by - py * 1.3),
                     (bx + dx * 0.6 - px * 1.3, by + dy * 0.6 - py * 1.3)], c["dark"])


def _ripple(f, art, c):
    """wave - a nozzle that pushes a wide ground wave."""
    f.shade(art, [(-12.0, -4.2), (-4.0, -4.2), (-4.0, 4.2), (-12.0, 4.2)], c["body"], c["dark"])
    f.shade(art, [(-4.0, -2.8), (0.0, -2.8), (0.0, 2.8), (-4.0, 2.8)], c["dark"], None)
    for i, (r, col, w) in enumerate(((6.0, c["body"], 2.2), (9.4, c["body"], 2.0),
                                     (12.8, PAPER, 1.8))):
        f.stroke(art, f.arc_pts(0.0, 0.0, r, -52.0, 52.0, 14), w, col)
    f.highlight(art, [(-12.0, -4.2), (-4.0, -4.2), (-4.0, 4.2), (-12.0, 4.2)], PAPER, 1.0, 0.6)


WEAPON_DRAW = {
    "needle": _needle,
    "frost_rail": _frost_rail,
    "tide_fan": _tide_fan,
    "arc": _arc,
    "ring_blade": _ring_blade,
    "azure_lance": _azure_lance,
    "fang": _fang,
    "sakura_burst": _sakura_burst,
    "crimson_lotus": _crimson_lotus,
    "moon_saw": _moon_saw,
    "night_nova": _night_nova,
    "eclipse": _eclipse,
    "gold_bee": _gold_bee,
    "sand_rain": _sand_rain,
    "thunder_drop": _thunder_drop,
    "yellow_bolt": _yellow_bolt,
    "swarm": _swarm,
    "ripple": _ripple,
}

# generic fallback per weapon kind, used if weapons.json grows a new entry
KIND_DRAW = {
    "pistol": _needle,
    "rail": _frost_rail,
    "shotgun": _tide_fan,
    "chain": _arc,
    "orbit": _ring_blade,
    "laser": _azure_lance,
    "blade": _fang,
    "burst": _sakura_burst,
    "lob": _crimson_lotus,
    "boomerang": _moon_saw,
    "nova": _night_nova,
    "heavy": _eclipse,
    "rapid": _gold_bee,
    "homing": _swarm,
    "wave": _ripple,
}


def _weapon_icon(key, hue, kind):
    art = Art(SIZE, SIZE)
    frame = Frame()
    draw = WEAPON_DRAW.get(key) or KIND_DRAW.get(kind)
    draw(frame, art, _pal(hue))
    return art.pixels(outline=INK, outline_px=1)


# ---------------------------------------------------------------------------
# item icons
# ---------------------------------------------------------------------------


def _item_heal():
    art = Art(SIZE, SIZE)
    axis = (math.cos(math.radians(-45)), math.sin(math.radians(-45)))
    body = _rot_quad(16.0, 16.0, axis[0], axis[1], 10.0, 6.4)
    art.poly(body, GREEN)
    art.disc(16.0 - axis[0] * 10.0, 16.0 - axis[1] * 10.0, 6.4, GREEN)
    art.disc(16.0 + axis[0] * 10.0, 16.0 + axis[1] * 10.0, 6.4, GREEN)
    perp = (-axis[1], axis[0])
    art.poly(_rot_quad(16.0, 16.0, axis[0], axis[1], 11.0, 1.7), PAPER)
    art.poly(_rot_quad(16.0, 16.0, perp[0], perp[1], 11.0, 1.7), PAPER)
    return art.pixels(outline=INK, outline_px=1)


def _item_pigment():
    art = Art(SIZE, SIZE)
    art.rect(9.0, 14.0, 14.0, 14.0, PAPER)
    art.rect(11.5, 9.0, 9.0, 5.5, PAPER)
    art.rect(9.5, 4.5, 13.0, 5.0, SLATE)
    art.rect(9.0, 20.0, 14.0, 8.0, MAGENTA)
    art.rect(11.0, 15.5, 2.0, 9.0, WHITE)
    art.rect(9.0, 19.0, 14.0, 1.5, mix(MAGENTA, WHITE, 0.5))
    return art.pixels(outline=INK, outline_px=1)


def _item_reroll():
    art = Art(SIZE, SIZE)
    art.poly([(10.0, 6.0), (22.0, 6.0), (26.0, 10.0), (26.0, 22.0),
              (22.0, 26.0), (10.0, 26.0), (6.0, 22.0), (6.0, 10.0)], PAPER)
    for cx, cy in ((11.0, 11.0), (16.0, 16.0), (21.0, 21.0)):
        art.disc(cx, cy, 2.1, INK)
    art.rect(6.0, 6.0, 20.0, 2.0, mix(PAPER, WHITE, 0.6))
    return art.pixels(outline=INK, outline_px=1)


def _item_key():
    art = Art(SIZE, SIZE)
    axis = (math.cos(math.radians(45)), math.sin(math.radians(45)))
    art.ring(9.5, 9.5, 5.6, YELLOW, 3.0)
    art.poly(_rot_quad(19.0, 19.0, axis[0], axis[1], 15.0, 1.7), YELLOW)
    for offset in (2.0, 5.0):
        cx = 19.0 + axis[0] * offset
        cy = 19.0 + axis[1] * offset
        art.poly(_rot_quad(cx, cy, -axis[1], axis[0], 5.0, 1.4), YELLOW)
    return art.pixels(outline=INK, outline_px=1)


def _item_bomb():
    art = Art(SIZE, SIZE)
    shell = _disc_pts(16.0, 20.0, 9.4, 20)
    art.poly(shell, MAGENTA)
    art.poly(_clip(shell, 0.7071, 0.7071, 0.7071 * 36.0, above=True), CYAN)
    art.line([(16.0, 11.0), (20.5, 7.0), (19.0, 2.5)], INK, 1.6)
    art.poly([(19.0, -0.5), (20.6, 3.2), (16.6, 3.2)], YELLOW)
    art.poly([(19.0, 6.0), (21.4, 3.4), (18.6, 3.0)], YELLOW)
    art.disc(12.4, 16.6, 2.4, WHITE)
    return art.pixels(outline=INK, outline_px=1)


ITEM_DRAW = {
    "item_heal": _item_heal,
    "item_pigment": _item_pigment,
    "item_reroll": _item_reroll,
    "item_key": _item_key,
    "item_bomb": _item_bomb,
}


# ---------------------------------------------------------------------------
# UI glyphs - monochrome, drawn over anything
# ---------------------------------------------------------------------------


def _glyph_heart(art, c, d):
    art.poly([(16.0, 28.0), (7.0, 20.0), (3.0, 15.0), (3.0, 10.0), (6.0, 6.0),
              (11.0, 5.0), (15.0, 8.0), (16.0, 11.0), (17.0, 8.0), (21.0, 5.0),
              (26.0, 6.0), (29.0, 10.0), (29.0, 15.0), (25.0, 20.0)], c)


def _glyph_shield(art, c, d):
    art.poly([(9.0, 4.0), (23.0, 4.0), (23.0, 14.0), (21.0, 21.0), (16.0, 28.0),
              (11.0, 21.0), (9.0, 14.0)], c)
    art.poly([(11.5, 8.0), (20.5, 8.0), (20.5, 10.0), (11.5, 10.0)], d)


def _glyph_dash(art, c, d):
    for x in (3.0, 11.0, 19.0):
        art.poly([(x, 6.0), (x + 5.0, 16.0), (x, 26.0), (x + 3.2, 26.0),
                  (x + 8.2, 16.0), (x + 3.2, 6.0)], c)


def _glyph_skill(art, c, d):
    pts = []
    for i in range(16):
        ang = -math.pi / 2 + math.pi * i / 8
        r = 12.5 if i % 2 == 0 else 5.0
        pts.append((16.0 + math.cos(ang) * r, 16.0 + math.sin(ang) * r))
    art.poly(pts, c)


def _glyph_pause(art, c, d):
    art.rect(9.0, 6.0, 5.0, 20.0, c)
    art.rect(18.0, 6.0, 5.0, 20.0, c)


def _glyph_swap(art, c, d):
    art.arc(7.0, 7.0, 18.0, 18.0, 190.0, 350.0, c, 3.0)
    art.arc(7.0, 7.0, 18.0, 18.0, 10.0, 170.0, c, 3.0)
    art.poly([(23.0, 12.0), (29.0, 15.0), (22.0, 18.0)], c)
    art.poly([(9.0, 12.0), (3.0, 17.0), (10.0, 20.0)], c)


def _glyph_coin(art, c, d):
    art.disc(16.0, 16.0, 12.0, c)
    art.ring(16.0, 16.0, 8.4, d, 1.8)
    art.poly([(16.0, 11.5), (19.5, 16.0), (16.0, 20.5), (12.5, 16.0)], d)


def _glyph_lock(art, c, d):
    art.ring(16.0, 14.0, 6.4, c, 2.8)
    art.rect(9.0, 14.0, 14.0, 14.0, c)
    art.disc(16.0, 20.0, 2.2, d)


def _glyph_star(art, c, d):
    pts = []
    for i in range(10):
        ang = -math.pi / 2 + math.pi * i / 5
        r = 12.5 if i % 2 == 0 else 5.4
        pts.append((16.0 + math.cos(ang) * r, 16.0 + math.sin(ang) * r))
    art.poly(pts, c)


def _glyph_check(art, c, d):
    art.line([(7.0, 17.0), (13.5, 23.5), (25.5, 9.0)], c, 3.6)


def _glyph_arrow(art, c, d, direction):
    if direction == "l":
        art.rect(12.0, 14.0, 16.0, 4.0, c)
        art.poly([(16.0, 6.0), (3.0, 16.0), (16.0, 26.0)], c)
    elif direction == "r":
        art.rect(4.0, 14.0, 16.0, 4.0, c)
        art.poly([(16.0, 6.0), (29.0, 16.0), (16.0, 26.0)], c)
    elif direction == "u":
        art.rect(14.0, 10.0, 4.0, 18.0, c)
        art.poly([(6.0, 14.0), (16.0, 3.0), (26.0, 14.0)], c)
    else:
        art.rect(14.0, 4.0, 4.0, 18.0, c)
        art.poly([(6.0, 18.0), (16.0, 29.0), (26.0, 18.0)], c)


def _glyph_skull(art, c, d):
    art.disc(16.0, 13.0, 9.4, c)
    art.rect(9.0, 14.0, 14.0, 11.0, c)
    art.disc(12.0, 12.0, 2.6, d)
    art.disc(20.0, 12.0, 2.6, d)
    art.poly([(16.0, 15.0), (18.2, 18.5), (13.8, 18.5)], d)
    art.rect(12.0, 20.0, 8.0, 1.6, d)
    art.rect(15.2, 18.0, 1.6, 5.0, d)


def _glyph_boss(art, c, d):
    art.poly([(4.0, 24.0), (4.0, 8.0), (11.0, 15.0), (16.0, 4.0),
              (21.0, 15.0), (28.0, 8.0), (28.0, 24.0)], c)
    art.rect(4.0, 24.0, 24.0, 5.0, c)
    art.disc(16.0, 10.5, 2.0, d)
    art.rect(6.0, 25.5, 20.0, 1.6, d)


def _glyph_shop(art, c, d):
    art.poly([(4.0, 17.0), (16.0, 5.0), (28.0, 13.0), (16.0, 29.0)], c)
    art.disc(19.6, 10.4, 2.4, d)


def _glyph_rest(art, c, d):
    art.poly([(6.0, 9.0), (24.0, 9.0), (22.0, 25.0), (8.0, 25.0)], c)
    art.ring(25.0, 15.0, 5.0, c, 2.6)
    art.rect(4.0, 26.0, 24.0, 3.0, c)


def _glyph_event(art, c, d):
    art.arc(10.0, 5.0, 12.0, 12.0, 180.0, 405.0, c, 3.0)
    art.line([(19.6, 14.6), (16.0, 20.0)], c, 3.0)
    art.rect(14.6, 19.0, 2.8, 4.0, c)
    art.disc(16.0, 26.5, 2.4, c)


def _glyph_chest(art, c, d):
    art.rect(4.0, 16.0, 24.0, 12.0, c)
    art.poly([(4.0, 16.0), (4.0, 12.0), (8.0, 6.0), (24.0, 6.0), (28.0, 12.0),
              (28.0, 16.0)], c)
    art.rect(4.0, 14.6, 24.0, 1.6, d)
    art.rect(13.0, 12.0, 6.0, 8.0, d)
    art.disc(16.0, 16.0, 1.6, c)


def _glyph_elite(art, c, d):
    art.poly([(10.0, 22.0), (10.0, 13.0), (13.0, 7.0), (19.0, 7.0), (22.0, 13.0),
              (22.0, 22.0)], c)
    art.poly([(10.0, 14.0), (3.0, 7.0), (4.0, 15.0), (10.0, 18.0)], c)
    art.poly([(22.0, 14.0), (29.0, 7.0), (28.0, 15.0), (22.0, 18.0)], c)
    art.rect(11.0, 13.0, 10.0, 3.0, d)


def _glyph_unknown(art, c, d):
    art.disc(8.0, 20.0, 4.6, c)
    art.disc(14.0, 16.0, 5.4, c)
    art.disc(21.0, 15.0, 5.0, c)
    art.disc(25.0, 20.0, 4.2, c)
    art.rect(5.0, 19.0, 22.0, 7.0, c)


def _glyph_map(art, c, d):
    art.rect(3.0, 8.0, 26.0, 17.0, c)
    art.rect(11.6, 8.0, 1.4, 17.0, d)
    art.rect(19.6, 8.0, 1.4, 17.0, d)
    art.disc(16.0, 14.0, 3.0, d)


def _glyph_bullets(art, c, d):
    for dx, dy in ((0.7071, -0.7071), (0.7071, 0.7071)):
        px, py = -dy, dx

        def pt(t, s):
            return (16.0 + dx * t + px * s, 16.0 + dy * t + py * s)

        art.poly([pt(-6.2, -1.8), pt(2.0, -1.8), pt(2.0, 1.8), pt(-6.2, 1.8)], c)
        art.poly([pt(2.0, -1.8), pt(8.6, 0.0), pt(2.0, 1.8)], c)
        art.poly([pt(-6.2, -2.7), pt(-4.4, -2.7), pt(-4.4, 2.7), pt(-6.2, 2.7)], d)


def _glyph_player(art, c, d):
    art.disc(16.0, 10.0, 5.0, c)
    art.poly([(9.0, 28.0), (10.5, 17.0), (21.5, 17.0), (23.0, 28.0)], c)


UI_GLYPHS = {
    "ui_heart": _glyph_heart,
    "ui_shield": _glyph_shield,
    "ui_dash": _glyph_dash,
    "ui_skill": _glyph_skill,
    "ui_pause": _glyph_pause,
    "ui_swap": _glyph_swap,
    "ui_coin": _glyph_coin,
    "ui_lock": _glyph_lock,
    "ui_star": _glyph_star,
    "ui_check": _glyph_check,
    "ui_arrow_l": lambda art, c, d: _glyph_arrow(art, c, d, "l"),
    "ui_arrow_r": lambda art, c, d: _glyph_arrow(art, c, d, "r"),
    "ui_arrow_u": lambda art, c, d: _glyph_arrow(art, c, d, "u"),
    "ui_arrow_d": lambda art, c, d: _glyph_arrow(art, c, d, "d"),
    "ui_skull": _glyph_skull,
    "ui_boss": _glyph_boss,
    "ui_shop": _glyph_shop,
    "ui_rest": _glyph_rest,
    "ui_event": _glyph_event,
    "ui_chest": _glyph_chest,
    "ui_elite": _glyph_elite,
    "ui_unknown": _glyph_unknown,
    "ui_map": _glyph_map,
}

NODE_ICONS = {
    "ui_node_battle": (_glyph_bullets, PAPER),
    "ui_node_elite": (_glyph_elite, RED),
    "ui_node_chest": (_glyph_chest, YELLOW),
    "ui_node_shop": (_glyph_shop, ORANGE),
    "ui_node_rest": (_glyph_rest, GREEN),
    "ui_node_event": (_glyph_event, PURPLE),
    "ui_node_boss": (_glyph_boss, MAGENTA),
    "ui_node_start": (_glyph_player, CYAN),
}


def _ui_icon(draw, color=PAPER, detail=INK):
    art = Art(SIZE, SIZE)
    draw(art, color, detail)
    return art.pixels(outline=INK, outline_px=1)


# ---------------------------------------------------------------------------
# output + contact sheets
# ---------------------------------------------------------------------------


def _rgba(pixels):
    arr = np.asarray(pixels, dtype=np.uint8)
    alpha = np.where(arr[:, :, 0] | arr[:, :, 1] | arr[:, :, 2], 255, 0).astype(np.uint8)
    return Image.fromarray(np.dstack([arr, alpha]), "RGBA")


def _label(sheet, xy, text, color=PAPER):
    mask = Image.new("L", sheet.size, 0)
    ImageDraw.Draw(mask).text(xy, text, font=_FONT, fill=255)
    arr = np.asarray(mask)
    binary = Image.fromarray(((arr > 110) * 255).astype(np.uint8), "L")
    sheet.paste(Image.new("RGB", sheet.size, color), (0, 0), binary)


def _sheet(entries, columns, title, subtitle=""):
    """entries: list of (name, rgb pixels)."""
    zoom = SIZE * ZOOM
    card_w = zoom + 80
    card_h = zoom * 2 + 22
    rows = (len(entries) + columns - 1) // columns
    sheet = Image.new("RGB", (columns * card_w, rows * card_h + 30), NIGHT)
    ImageDraw.Draw(sheet).text((6, 8), title, font=_FONT, fill=PAPER)
    if subtitle:
        ImageDraw.Draw(sheet).text((6, 18), subtitle, font=_FONT, fill=ASH)

    for i, (name, pixels) in enumerate(entries):
        ox = (i % columns) * card_w
        oy = (i // columns) * card_h + 30
        img = _rgba(pixels)
        big = img.resize((zoom, zoom), Image.NEAREST)
        sheet.paste(big, (ox + 4, oy + 16), big)
        grey = Image.new("RGB", (zoom, zoom), GREY)
        grey.paste(big, (0, 0), big)
        sheet.paste(grey, (ox + 4, oy + 16 + zoom + 4))

        sheet.paste(img, (ox + zoom + 8, oy + 16), img)
        small_grey = Image.new("RGB", (SIZE, SIZE), GREY)
        small_grey.paste(img, (0, 0), img)
        sheet.paste(small_grey, (ox + zoom + 8, oy + 16 + SIZE + 4))
        tiny = img.resize((SIZE // 2, SIZE // 2), Image.NEAREST).resize(
            (SIZE * 2, SIZE * 2), Image.NEAREST)
        sheet.paste(tiny, (ox + zoom + 8, oy + 16 + SIZE * 2 + 8), tiny)

        _label(sheet, (ox + 4, oy + 2), name)
    return sheet


def _grid_1x(entries, columns, background=NIGHT):
    """True 1:1 grid so the real pixel size can be judged."""
    gap = 3
    rows = (len(entries) + columns - 1) // columns
    sheet = Image.new("RGB", (columns * (SIZE + gap) + gap, rows * (SIZE + gap) + gap),
                      background)
    for i, (_name, pixels) in enumerate(entries):
        img = _rgba(pixels)
        x = gap + (i % columns) * (SIZE + gap)
        y = gap + (i // columns) * (SIZE + gap)
        sheet.paste(img, (x, y), img)
    return sheet


def _save(name, pixels, out_dir):
    path = out_dir / name
    Image.fromarray(np.asarray(pixels, dtype=np.uint8)).save(path)
    return path


def main() -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    BUILD_DIR.mkdir(parents=True, exist_ok=True)

    weapons = json.loads((ROOT / "data" / "weapons.json").read_text(encoding="utf-8"))["weapons"]

    weapon_entries = []
    for weapon in weapons:
        key = weapon["key"]
        pixels = _weapon_icon(key, weapon["hue"], weapon["kind"])
        _save(f"weapon_{key}.png", pixels, OUT_DIR)
        weapon_entries.append((key, pixels))

    item_entries = []
    for name, draw in ITEM_DRAW.items():
        pixels = draw()
        _save(f"{name}.png", pixels, OUT_DIR)
        item_entries.append((name, pixels))

    ui_entries = []
    for name, draw in UI_GLYPHS.items():
        pixels = _ui_icon(draw)
        _save(f"{name}.png", pixels, OUT_DIR)
        ui_entries.append((name, pixels))

    node_entries = []
    for name, (draw, color) in NODE_ICONS.items():
        pixels = _ui_icon(draw, color)
        _save(f"{name}.png", pixels, OUT_DIR)
        node_entries.append((name, pixels))

    sheet = _sheet(weapon_entries, 6, "WEAPON ICONS  32x32",
                   "left: 4x zoom on night / mid grey   right: 1x on night, 1x on grey, 16px view")
    sheet.save(BUILD_DIR / "icons_weapons_sheet.png")

    ui_sheet = _sheet(ui_entries + node_entries, 6, "UI + MAP NODE ICONS  32x32",
                      "left: 4x zoom on night / mid grey   right: 1x on night, 1x on grey, 16px view")
    ui_sheet.save(BUILD_DIR / "icons_ui_sheet.png")

    nodes = _sheet(node_entries, 4, "MAP NODE ICONS  32x32", "")
    nodes.save(BUILD_DIR / "icons_nodes_sheet.png")

    items_entries = []
    for name, pixels in item_entries:
        items_entries.append((name, pixels))
    _grid_1x(weapon_entries, 9).save(BUILD_DIR / "icons_weapons_1x.png")
    _grid_1x(items_entries + ui_entries + node_entries, 9).save(
        BUILD_DIR / "icons_ui_1x.png")

    total = len(weapon_entries) + len(ITEM_DRAW) + len(ui_entries) + len(node_entries)
    print(f"icons: {total} png -> {OUT_DIR}")
    print(f"  weapons {len(weapon_entries)}  items {len(ITEM_DRAW)}  "
          f"ui {len(ui_entries)}  nodes {len(node_entries)}")
    print(f"  sheets -> {BUILD_DIR}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
