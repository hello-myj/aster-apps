r"""Procedural chip icons: the 40 passive plug-in cartridges.

Every chip is a 32x32 plug-in cartridge:

* a rounded-square body with a notched (chamfered) top-right corner,
* the body colour encodes the category,
* the frame around the body encodes the rarity,
* two metal contact pins hang off the bottom edge,
* a bold, chunky glyph inside states what the chip does.

The body is 26x26 inside the 32x32 frame and sits 1px from the top so the
pins fit underneath; the pins are what balance the silhouette vertically.

Run from the project root:  python tools\art\chips.py
"""

from __future__ import annotations

import json
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from artlib import (ASH, BLUE, GREEN, INK, NIGHT, ORANGE, PAPER, PURPLE, RED, STEEL,
                    WHITE, YELLOW, Art, Sprite, shade)

ROOT = Path(__file__).resolve().parent.parent.parent
CHIPS_JSON = ROOT / "data" / "chips.json"
ICON_DIR = ROOT / "art" / "gen" / "icons"
BUILD_DIR = ROOT / "build" / "art"

SIZE = 32
CATEGORY_COLOUR = {"atk": RED, "def": BLUE, "mov": GREEN, "eco": ORANGE,
                   "chr": PURPLE, "spc": PAPER}
CATEGORY_ORDER = ("atk", "def", "mov", "eco", "chr", "spc")

# --- body geometry (target pixels) ------------------------------------------

BODY_X0, BODY_X1 = 3.0, 28.0      # 26 wide
BODY_Y0, BODY_Y1 = 1.0, 26.0      # 26 tall
BODY_RADIUS = 3.0                 # corner rounding
CHAMFER_X, CHAMFER_Y = 22.0, 7.0  # the notched corner (top right)
CHAMFER_SLOPE = 0.414             # inset drift of the chamfer per pixel

# --- rarity frames ----------------------------------------------------------


def _ring_spec(body_col: tuple[int, int, int], rarity: int):
    """(inset, colour) rings drawn on top of the body face."""
    if rarity == 1:
        return []
    if rarity == 2:
        if body_col == PAPER:
            # PAPER on PAPER would vanish: ink support line + white line
            return [(1.0, INK), (2.0, WHITE)]
        return [(2.0, PAPER)]
    return [(2.0, YELLOW), (4.0, YELLOW)]


def _glyph_colour(body_col: tuple[int, int, int]) -> tuple[int, int, int]:
    """Dark bodies get a light glyph, bright bodies a dark one."""
    return PAPER if body_col in (BLUE, PURPLE) else INK


# --- geometry helpers -------------------------------------------------------


def _arc_points(cx: float, cy: float, r: float, a0: float, a1: float,
                step: float = 15.0):
    """Arc samples in image space (0 deg = right, 90 deg = down)."""
    pts = []
    a = float(a0)
    while a < a1 - 0.001:
        rad = math.radians(a)
        pts.append((cx + r * math.cos(rad), cy + r * math.sin(rad)))
        a += step
    rad = math.radians(a1)
    pts.append((cx + r * math.cos(rad), cy + r * math.sin(rad)))
    return pts


def _body_points(inset: float = 0.0):
    """Outline of the cartridge body, optionally shrunk by `inset`."""
    left = BODY_X0 + inset
    right = BODY_X1 - inset
    top = BODY_Y0 + inset
    bottom = BODY_Y1 - inset
    r = max(1.0, BODY_RADIUS - inset)
    ch_x = CHAMFER_X - CHAMFER_SLOPE * inset
    ch_y = CHAMFER_Y + CHAMFER_SLOPE * inset

    pts = _arc_points(left + r, top + r, r, 180, 270)        # top-left corner
    pts.append((ch_x, top))                                 # top edge
    pts.append((right, ch_y))                               # the notch
    pts.append((right, bottom - r))
    pts += _arc_points(right - r, bottom - r, r, 0, 90)      # bottom-right
    pts.append((left + r, bottom))
    pts += _arc_points(left + r, bottom - r, r, 90, 180)     # bottom-left
    pts.append((left, top + r))
    return pts


def _closed(points):
    return list(points) + [points[0]]


def _arrow_head(art, tip, dx, dy, size, col):
    """Chunky arrow head at `tip`, pointing along (dx, dy)."""
    n = math.hypot(dx, dy) or 1.0
    ux, uy = dx / n, dy / n
    px, py = -uy, ux
    art.poly([tip,
              (tip[0] - ux * size + px * size * 0.55,
               tip[1] - uy * size + py * size * 0.55),
              (tip[0] - ux * size - px * size * 0.55,
               tip[1] - uy * size - py * size * 0.55)], col)


def _spark(art, cx, cy, col, r=1):
    """Four point sparkle."""
    art.rect(cx - r, cy, 2 * r + 1, 1, col)
    art.rect(cx, cy - r, 1, 2 * r + 1, col)


def _star(art, cx, cy, col):
    """Chunky four point star."""
    art.rect(cx - 1, cy - 1, 3, 3, col)
    art.rect(cx - 2, cy, 1, 1, col)
    art.rect(cx + 2, cy, 1, 1, col)
    art.rect(cx, cy - 2, 1, 1, col)
    art.rect(cx, cy + 2, 1, 1, col)


# --- glyphs -----------------------------------------------------------------
# Every glyph draws inside the inner window of the body: x 9..23, y 7..21.


def _g_edge(art, col, body):
    """sword tip"""
    art.poly([(16, 6), (18, 11), (18, 15), (14, 15), (14, 11)], col)
    art.rect(11, 15, 10, 2, col)
    art.rect(15, 17, 2, 4, col)


def _g_haste(art, col, body):
    """double chevron"""
    art.line([(11, 9), (15, 14), (11, 19)], col, 2)
    art.line([(17, 9), (21, 14), (17, 19)], col, 2)


def _g_lens(art, col, body):
    """crosshair"""
    art.ring(16, 14, 5, col, 2)
    art.rect(15, 7, 2, 3, col)
    art.rect(15, 18, 2, 3, col)
    art.rect(10, 13, 3, 2, col)
    art.rect(19, 13, 3, 2, col)


def _g_heavy(art, col, body):
    """heavy arrow"""
    art.rect(9, 12, 8, 4, col)
    art.poly([(16, 7), (16, 21), (24, 14)], col)


def _g_nib(art, col, body):
    """arrow piercing a diamond target"""
    art.line([(16, 7), (22, 14), (16, 21), (10, 14), (16, 7)], col, 2)
    art.rect(8, 13, 13, 2, col)
    _arrow_head(art, (23, 14), 1, 0, 4, col)


def _g_finish(art, col, body):
    """finisher: strike down onto a broken cross"""
    art.rect(15, 7, 2, 5, col)
    art.poly([(13, 12), (19, 12), (16, 16)], col)
    art.line([(13, 17), (18, 21)], col, 2)
    art.line([(18, 17), (13, 21)], col, 2)


def _g_first(art, col, body):
    """the numeral one: the first hit"""
    art.rect(15, 7, 3, 11, col)
    art.poly([(15, 7), (11, 11), (15, 11)], col)
    art.rect(11, 18, 10, 2, col)


def _g_fever(art, col, body):
    """heat waves"""
    art.line([(11, 21), (13, 17), (11, 13), (13, 9)], col, 2)
    art.line([(16, 21), (18, 17), (16, 13), (18, 9)], col, 2)
    art.line([(21, 21), (23, 17), (21, 13), (23, 9)], col, 2)


def _g_plate(art, col, body):
    """heart"""
    art.disc(13, 11, 4, col)
    art.disc(19, 11, 4, col)
    art.poly([(9, 11), (23, 11), (16, 22)], col)


def _g_mend(art, col, body):
    """healing cross"""
    art.rect(14, 8, 4, 14, col)
    art.rect(9, 13, 14, 4, col)


def _g_coat(art, col, body):
    """shield"""
    art.poly([(16, 7), (23, 10), (23, 16), (16, 22), (9, 16), (9, 10)], col)


def _g_film(art, col, body):
    """ward bubble"""
    art.ring(16, 14, 6, col, 2)
    art.rect(11, 10, 2, 2, body)


def _g_splash(art, col, body):
    """deflected shot"""
    art.rect(9, 19, 14, 2, col)
    art.line([(10, 7), (15, 12)], col, 3)
    _arrow_head(art, (16, 13), 1, 1, 6, col)
    art.line([(16, 12), (21, 7)], col, 3)
    _arrow_head(art, (22, 6), 1, -1, 6, col)


def _g_backup(art, col, body):
    """revive loop"""
    art.arc(9, 7, 14, 14, 300, 240, col, 2)
    _arrow_head(art, (23, 9), 1, 1, 5, col)
    art.disc(16, 14, 5, body)
    art.disc(14.5, 12.5, 2, col)
    art.disc(17.5, 12.5, 2, col)
    art.poly([(12.5, 12.5), (19.5, 12.5), (16, 19)], col)


def _g_calm(art, col, body):
    """snowflake"""
    art.line([(16, 7), (16, 21)], col, 2)
    art.line([(9, 10), (23, 18)], col, 2)
    art.line([(9, 18), (23, 10)], col, 2)
    art.line([(13, 9), (19, 9)], col, 1)
    art.line([(13, 19), (19, 19)], col, 1)
    art.line([(16, 12), (13, 10)], col, 1)
    art.line([(16, 12), (19, 10)], col, 1)
    art.line([(16, 16), (13, 18)], col, 1)
    art.line([(16, 16), (19, 18)], col, 1)


def _g_light(art, col, body):
    """dash arrow"""
    art.line([(8, 10), (12, 10)], col, 1)
    art.line([(7, 17), (11, 17)], col, 1)
    art.rect(10, 13, 6, 2, col)
    art.poly([(15, 9), (15, 19), (22, 14)], col)


def _g_bearing(art, col, body):
    """gear"""
    art.ring(16, 14, 5, col, 2)
    art.rect(15, 7, 2, 3, col)
    art.rect(15, 18, 2, 3, col)
    art.rect(9, 13, 3, 2, col)
    art.rect(20, 13, 3, 2, col)
    art.rect(15, 13, 2, 2, body)


def _g_twin(art, col, body):
    """twin lightning"""
    for x0 in (9, 17):
        art.line([(x0 + 5, 7), (x0 + 1, 12)], col, 3)
        art.line([(x0 + 1, 12), (x0 + 4, 12)], col, 3)
        art.line([(x0 + 4, 12), (x0, 18)], col, 3)


def _g_after(art, col, body):
    """dash trail"""
    dim = shade(body, 0.55)
    art.line([(11, 11), (13, 14), (11, 17)], dim, 2)
    art.line([(15, 10), (18, 14), (15, 18)], dim, 2)
    art.line([(19, 9), (23, 14), (19, 19)], col, 2)


def _g_leap(art, col, body):
    """long leap"""
    art.line([(9, 20), (11, 16), (14, 13)], col, 2)
    art.line([(14, 13), (21, 8)], col, 2)
    _arrow_head(art, (22, 7), 1, -1, 5, col)


def _g_magnet(art, col, body):
    """horseshoe magnet"""
    art.arc(12, 9, 8, 12, 0, 180, col, 3)
    art.rect(11, 11, 3, 3, PAPER)
    art.rect(18, 11, 3, 3, PAPER)


def _g_bottle(art, col, body):
    """bottle with a drop"""
    art.rect(14, 7, 4, 3, col)
    art.rect(11, 10, 10, 11, col)
    art.poly([(16, 13), (18, 17), (16, 19), (14, 17)], PAPER)


def _g_haggle(art, col, body):
    """percent sign"""
    art.disc(11, 10, 2.6, col)
    art.disc(21, 18, 2.6, col)
    art.line([(9, 20), (23, 7)], col, 2)


def _g_lucky(art, col, body):
    """four leaf clover"""
    art.disc(13, 11, 3, col)
    art.disc(19, 11, 3, col)
    art.disc(13, 17, 3, col)
    art.disc(19, 17, 3, col)
    art.line([(16, 19), (16, 22)], col, 2)


def _g_palette(art, col, body):
    """shuffle: reroll the offer"""
    art.line([(11, 7), (20, 17)], col, 2)
    _arrow_head(art, (22, 19), 1, 1, 6, col)
    art.line([(19, 7), (10, 17)], col, 2)
    _arrow_head(art, (8, 19), -1, 1, 6, col)


def _g_interest(art, col, body):
    """coin stack and rising arrow"""
    art.ellipse(9, 16, 10, 4, col)
    art.ellipse(9, 12, 10, 4, col)
    art.ellipse(9, 8, 10, 4, col)
    art.line([(21, 18), (21, 9)], col, 2)
    _arrow_head(art, (21, 8), 0, -1, 4, col)


def _g_bounty(art, col, body):
    """treasure chest"""
    art.poly([(9, 12), (23, 12), (20, 7), (12, 7)], col)
    art.rect(9, 12, 14, 7, col)
    art.rect(14, 12, 4, 4, PAPER)


def _g_impact(art, col, body):
    """broken hexagon"""
    hex_pts = [(16, 6), (23, 11), (23, 17), (16, 22), (9, 17), (9, 11)]
    art.line([hex_pts[0], hex_pts[1]], col, 2)
    art.line([hex_pts[1], hex_pts[2]], col, 2)
    art.line([hex_pts[2], hex_pts[3]], col, 2)
    art.line([hex_pts[3], hex_pts[4]], col, 2)
    art.line([hex_pts[4], hex_pts[5]], col, 2)
    art.line([hex_pts[5], (11, 8.6)], col, 2)
    art.line([(13.6, 7.6), hex_pts[0]], col, 2)


def _g_quake(art, col, body):
    """dazed stars"""
    _star(art, 16, 9, col)
    _star(art, 11, 17, col)
    _star(art, 21, 17, col)


def _g_reflux(art, col, body):
    """dash returned arrow"""
    art.line([(10, 8), (10, 14), (13, 18), (18, 19), (21, 15), (21, 10)], col, 2)
    _arrow_head(art, (21, 9), 0, -1, 4, col)


def _g_burst(art, col, body):
    """nova burst"""
    for dx, dy in ((0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1)):
        tip = (16 + dx * 9, 14 + dy * 9)
        base = (16 + dx * 3.5, 14 + dy * 3.5)
        px, py = -dy, dx
        art.poly([tip,
                  (base[0] + px * 1.4, base[1] + py * 1.4),
                  (base[0] - px * 1.4, base[1] - py * 1.4)], col)
    art.disc(16, 14, 2.5, body)


def _g_seep(art, col, body):
    """seeping drops"""
    art.rect(8, 8, 16, 2, col)
    art.poly([(9, 13), (13, 13), (11, 18)], col)
    art.poly([(14, 11), (18, 11), (16, 17)], col)
    art.poly([(19, 13), (23, 13), (21, 18)], col)
    art.rect(10, 19, 2, 2, col)
    art.rect(20, 19, 2, 2, col)


def _g_prism(art, col, body):
    """one attack splits into a fork"""
    art.line([(9, 17), (13, 13)], col, 2)
    art.line([(13, 13), (19, 9)], col, 2)
    _arrow_head(art, (21, 8), 1, -1, 5, col)
    art.line([(13, 13), (19, 17)], col, 2)
    _arrow_head(art, (21, 18), 1, 1, 5, col)


def _g_anchor(art, col, body):
    """anchor"""
    art.ring(16, 9, 2, col, 1)
    art.rect(15, 11, 2, 9, col)
    art.rect(10, 11, 12, 2, col)
    art.arc(10, 12, 12, 9, 0, 180, col, 2)
    art.line([(10, 17), (10, 14)], col, 2)
    art.line([(22, 17), (22, 14)], col, 2)


def _g_cooldown(art, col, body):
    """hourglass"""
    art.rect(9, 7, 14, 2, col)
    art.poly([(10, 9), (22, 9), (16, 14)], col)
    art.poly([(10, 19), (22, 19), (16, 14)], col)
    art.rect(9, 19, 14, 2, col)


def _g_charge(art, col, body):
    """battery with a bolt"""
    art.rect(9, 9, 13, 9, col)
    art.rect(22, 12, 2, 4, col)
    art.poly([(16, 10), (12, 15), (15, 15), (14, 18), (19, 13), (16, 13)], PAPER)


def _g_aid(art, col, body):
    """medkit"""
    art.rect(13, 7, 6, 2, col)
    art.rect(9, 9, 14, 11, col)
    art.rect(14, 12, 4, 5, PAPER)
    art.rect(12, 14, 8, 2, PAPER)


def _g_atlas(art, col, body):
    """folded map"""
    art.rect(8, 8, 16, 12, col)
    art.rect(12, 8, 1, 12, PAPER)
    art.rect(17, 8, 1, 12, PAPER)
    art.line([(9, 18), (13, 13), (18, 16), (21, 10)], PAPER, 1)
    art.disc(21, 10, 2, col)


def _g_combo(art, col, body):
    """combo counter"""
    art.rect(9, 17, 3, 4, col)
    art.rect(13, 13, 3, 8, col)
    art.rect(17, 9, 3, 11, col)
    art.line([(21, 12), (21, 8)], col, 2)
    _arrow_head(art, (21, 7), 0, -1, 4, col)


def _g_glass(art, col, body):
    """cracked pane"""
    art.rect(10, 9, 12, 12, col)
    art.poly([(18, 9), (22, 9), (22, 13)], body)
    art.rect(15, 12, 2, 2, PAPER)
    art.line([(15, 13), (12, 17)], PAPER, 1)
    art.line([(16, 13), (19, 16)], PAPER, 1)


GLYPHS = {
    "edge": _g_edge, "haste": _g_haste, "lens": _g_lens, "heavy": _g_heavy,
    "nib": _g_nib, "finish": _g_finish, "first": _g_first, "fever": _g_fever,
    "plate": _g_plate, "mend": _g_mend, "coat": _g_coat, "film": _g_film,
    "splash": _g_splash, "backup": _g_backup, "calm": _g_calm,
    "light": _g_light, "bearing": _g_bearing, "twin": _g_twin, "after": _g_after,
    "leap": _g_leap, "magnet": _g_magnet,
    "bottle": _g_bottle, "haggle": _g_haggle, "lucky": _g_lucky,
    "palette": _g_palette, "interest": _g_interest, "bounty": _g_bounty,
    "impact": _g_impact, "quake": _g_quake, "reflux": _g_reflux,
    "burst": _g_burst, "seep": _g_seep, "prism": _g_prism, "anchor": _g_anchor,
    "cooldown": _g_cooldown, "charge": _g_charge, "aid": _g_aid,
    "atlas": _g_atlas, "combo": _g_combo, "glass": _g_glass,
}


# --- chip rendering ---------------------------------------------------------


def _draw_body(art: Art, body_col, rarity: int):
    art.poly(_body_points(0.0), INK)             # ink shell
    art.poly(_body_points(1.0), body_col)        # colour face
    for inset, ring_col in _ring_spec(body_col, rarity):
        art.line(_closed(_body_points(inset)), ring_col, 1)


def _draw_pins(art: Art):
    """Two metal contacts under the body, ink outlined."""
    for x in (8, 19):
        art.rect(x, 27, 4, 4, ASH)
        art.rect(x - 1, 27, 1, 4, INK)
        art.rect(x + 4, 27, 1, 4, INK)
        art.rect(x - 1, 31, 6, 1, INK)


def _draw_sparkles(art: Art):
    """Rarity 3 glints, sitting on two corners of the shell."""
    _spark(art, 5, 2, YELLOW, 1)
    _spark(art, 26, 24, YELLOW, 1)


def _draw_stud(art: Art):
    """Rarity 2 corner stud: a metal cap on the shell corner."""
    art.rect(3, 1, 4, 4, INK)
    art.rect(4, 2, 2, 2, STEEL)


def build_chip(chip: dict) -> Sprite:
    body_col = CATEGORY_COLOUR[chip["cat"]]
    rarity = int(chip["rarity"])
    art = Art(SIZE, SIZE)
    _draw_body(art, body_col, rarity)
    _draw_pins(art)
    if rarity == 2:
        _draw_stud(art)
    elif rarity == 3:
        _draw_sparkles(art)
    GLYPHS[chip["key"]](art, _glyph_colour(body_col), body_col)
    return Sprite(f"chip_{chip['key']}", art.pixels(outline=None), SIZE // 2, SIZE // 2)


# --- sheet ------------------------------------------------------------------


def _paste(sheet: Image.Image, pixels: np.ndarray, x: int, y: int):
    img = Image.fromarray(pixels)
    mask = Image.fromarray((pixels.sum(axis=2) > 0).astype(np.uint8) * 255)
    sheet.paste(img, (x, y), mask)


def _font():
    return ImageFont.load_default()


def build_sheet(chips: list[dict], sprites: dict[str, Sprite], path: Path,
                zoom: int = 4, cols: int = 8):
    big = SIZE * zoom
    gap = 8
    label_h = 6
    pad = 14
    header_h = 24
    cell_w = SIZE + gap + big
    cell_h = big + label_h
    width = pad * 2 + cols * cell_w
    height = pad * 2 + sum(
        header_h + math.ceil(len([c for c in chips if c["cat"] == cat]) / cols) * cell_h
        for cat in CATEGORY_ORDER)

    sheet = Image.new("RGB", (width, height), NIGHT)
    draw = ImageDraw.Draw(sheet)
    font = _font()

    y = pad
    for cat in CATEGORY_ORDER:
        cat_chips = [c for c in chips if c["cat"] == cat]
        draw.rectangle([pad, y, pad + 12, y + 12], fill=CATEGORY_COLOUR[cat])
        draw.text((pad + 18, y + 1), f"{cat}  x{len(cat_chips)}", fill=PAPER, font=font)
        y += header_h
        for i, chip in enumerate(cat_chips):
            cx = pad + (i % cols) * cell_w
            cy = y + (i // cols) * cell_h
            pixels = sprites[chip["key"]].pixels
            _paste(sheet, pixels, cx, cy)
            zoomed = Image.fromarray(pixels).resize((big, big), Image.NEAREST)
            _paste(sheet, np.asarray(zoomed), cx + SIZE + gap, cy)
            draw.text((cx, cy + SIZE + 3), chip["key"], fill=PAPER, font=font)
        y += math.ceil(len(cat_chips) / cols) * cell_h

    path.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(path)
    return sheet


def build_detail_sheet(chips: list[dict], sprites: dict[str, Sprite], path: Path,
                       cat: str, zoom: int = 4, cols: int = 4):
    """Close-up of one category, for eyeballing glyph detail."""
    cat_chips = [c for c in chips if c["cat"] == cat]
    big = SIZE * zoom
    pad = 12
    header_h = 20
    label_h = 6
    cell_w = big + 10
    cell_h = big + label_h
    rows = math.ceil(len(cat_chips) / cols)
    width = pad * 2 + cols * cell_w
    height = pad * 2 + header_h + rows * cell_h
    sheet = Image.new("RGB", (width, height), NIGHT)
    draw = ImageDraw.Draw(sheet)
    font = _font()
    draw.rectangle([pad, pad, pad + 12, pad + 12], fill=CATEGORY_COLOUR[cat])
    draw.text((pad + 18, pad + 1), f"{cat} detail", fill=PAPER, font=font)
    for i, chip in enumerate(cat_chips):
        cx = pad + (i % cols) * cell_w
        cy = pad * 2 + header_h + (i // cols) * cell_h
        pixels = sprites[chip["key"]].pixels
        zoomed = Image.fromarray(pixels).resize((big, big), Image.NEAREST)
        _paste(sheet, np.asarray(zoomed), cx, cy)
        draw.text((cx, cy + big + 2), f"{chip['key']} r{chip['rarity']}", fill=PAPER, font=font)
    path.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(path)
    return sheet


def build_small_sheet(chips: list[dict], sprites: dict[str, Sprite], path: Path,
                      small: int = 16, zoom: int = 4, cols: int = 8):
    """Every chip at list size (16x16), zoomed for inspection."""
    big = small * zoom
    gap = 6
    label_h = 6
    pad = 14
    header_h = 20
    cell_w = big + gap
    cell_h = big + label_h
    width = pad * 2 + cols * cell_w
    height = pad * 2 + sum(
        header_h + math.ceil(len([c for c in chips if c["cat"] == cat]) / cols) * cell_h
        for cat in CATEGORY_ORDER)

    sheet = Image.new("RGB", (width, height), NIGHT)
    draw = ImageDraw.Draw(sheet)
    font = _font()

    y = pad
    for cat in CATEGORY_ORDER:
        cat_chips = [c for c in chips if c["cat"] == cat]
        draw.rectangle([pad, y, pad + 12, y + 12], fill=CATEGORY_COLOUR[cat])
        draw.text((pad + 18, y + 1), f"{cat} at {small}px", fill=PAPER, font=font)
        y += header_h
        for i, chip in enumerate(cat_chips):
            cx = pad + (i % cols) * cell_w
            cy = y + (i // cols) * cell_h
            small_img = Image.fromarray(sprites[chip["key"]].pixels).resize(
                (small, small), Image.NEAREST)
            zoomed = small_img.resize((big, big), Image.NEAREST)
            _paste(sheet, np.asarray(zoomed), cx, cy)
            draw.text((cx, cy + big + 2), chip["key"], fill=PAPER, font=font)
        y += math.ceil(len(cat_chips) / cols) * cell_h

    path.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(path)
    return sheet


# --- entry point ------------------------------------------------------------


def load_chips() -> list[dict]:
    data = json.loads(CHIPS_JSON.read_text(encoding="utf-8-sig"))
    return data["chips"]


def main() -> int:
    chips = load_chips()
    missing = [c["key"] for c in chips if c["key"] not in GLYPHS]
    if missing:
        raise SystemExit(f"missing glyphs: {missing}")
    extra = [k for k in GLYPHS if k not in {c["key"] for c in chips}]
    if extra:
        raise SystemExit(f"glyphs without a chip: {extra}")

    ICON_DIR.mkdir(parents=True, exist_ok=True)
    sprites: dict[str, Sprite] = {}
    for chip in chips:
        sprite = build_chip(chip)
        sprites[chip["key"]] = sprite
        Image.fromarray(sprite.pixels).save(ICON_DIR / f"chip_{chip['key']}.png")

    build_sheet(chips, sprites, BUILD_DIR / "chips_sheet.png")
    build_small_sheet(chips, sprites, BUILD_DIR / "chips_small.png")
    for cat in CATEGORY_ORDER:
        build_detail_sheet(chips, sprites, BUILD_DIR / f"chips_detail_{cat}.png", cat)

    print(f"chips: {len(chips)} icons -> {ICON_DIR}")
    print(f"sheet -> {BUILD_DIR / 'chips_sheet.png'}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
