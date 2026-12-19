r"""Procedural boss sprites for ChromaNightwalk (極彩夜行).

Every boss in data/bosses.json is drawn at 128x128 as a two frame idle.
The bosses are the corporation's machines: they drained the city's colour, so
they are rendered in STEEL / ASH / SLATE greys with PAPER highlights, hard INK
outlines and exactly one pale lamp eye.  No saturated colour is used on any
boss - the engine paints coloured shields and bullets on top of these sprites
and those have to stay readable.  A little dark VIOLET trim is allowed.

Every boss has a distinct silhouette that has to be readable at a glance:

    crane   铁臂  a harbour gantry crane that woke up - boom, portal legs,
                   one lamp eye, two heavy claw arms
    queen   灯姬  a towering queen stacked out of signboard panels, mask face
                   of light, crown of antennae
    ring    环    the front of a ghost train: round boiler face, lamp eye and
                   a tall conductor figure on top
    tide    白潮  a heaving mass of white salt crystals shaped like a wave with
                   a hollow glowing core
    blank   无色  a faceless chairman in a pure white suit, seated behind a
                   monolithic desk, cold and perfectly symmetric
    mirror  镜    a floating mirrored frame with a reflected silhouette
    choir   合唱  a cluster of organ pipes and loudspeaker horns that form a
                   face
    prism   棱镜  a giant floating crystal prism with faceted planes

Frames 0 and 1 share the same silhouette; only a one pixel bob, a pulsing eye
or a drifting part changes, so swapping frames never jitters the sprite
against its collision circle.  Ground units are drawn three-quarter top-down
with their base near the bottom edge.

Run from the project root:

    python tools\art\bosses.py

Outputs: art/gen/sprites/boss_<key>_0.png / boss_<key>_1.png
         build/art/bosses_sheet.png (+ bosses_sheet_1x.png, bosses_sheet_2x.png)
         build/art/bosses_sheet.txt
"""

from __future__ import annotations

import json
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from artlib import (ASH, DEEP, INK, NIGHT, PAPER, SLATE, STEEL, VIOLET, WHITE,
                    Art, Sprite, halftone, mix, shade)

SIZE = 128
ROOT = Path(__file__).resolve().parent.parent.parent
SPRITE_DIR = ROOT / "art" / "gen" / "sprites"
BUILD_DIR = ROOT / "build" / "art"
ROSTER_PATH = ROOT / "data" / "bosses.json"

# --- the drained palette ----------------------------------------------------

BASE = STEEL                     # main armour grey
DARK = shade(STEEL, 0.66)        # hard cel shadow on the right of every form
DEEPER = shade(STEEL, 0.44)      # undersides, vents, deep interiors
LITE = ASH                       # top edge highlights
TRIM = VIOLET                    # the only allowed accent - a dark violet
TRIMD = DEEP                     # deeper violet for trim shadow
LAMP = PAPER                     # the single pale eye / core
HT = shade(STEEL, 0.56)          # halftone dots - neutral grey, never blue


# --- shape helpers ----------------------------------------------------------


def _half(art: Art, cx: float, cy: float, r: float, color, side: str = "r",
          steps: int = 10) -> None:
    """Hard-edged half disc - the cel shadow of a round form."""
    a0, a1 = (-90.0, 90.0) if side == "r" else (90.0, 270.0)
    pts = []
    for i in range(steps + 1):
        a = math.radians(a0 + (a1 - a0) * i / steps)
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    art.poly(pts, color)


def _wedge(art: Art, cx: float, cy: float, r: float, a0: float, a1: float,
           color, steps: int = 8) -> None:
    """Hard-edged pie sector (degrees, y grows downward)."""
    pts = [(cx, cy)]
    for i in range(steps + 1):
        a = math.radians(a0 + (a1 - a0) * i / steps)
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    art.poly(pts, color)


def _eye(art: Art, cx: float, cy: float, r: float, phase: int,
         bright: int = 0, housing=DEEPER) -> None:
    """The one pale lamp every boss carries.  It pulses on the bright frame."""
    art.disc(cx, cy, r + 2.0, housing)
    art.disc(cx, cy, r, INK)
    ir = r * (0.74 if phase == bright else 0.48)
    art.disc(cx, cy, ir, LAMP)
    if phase == bright:
        art.disc(cx - ir * 0.30, cy - ir * 0.32, ir * 0.26, WHITE)


def _limb(art: Art, pts, width: float, base=BASE, dark=DARK, lite=LITE,
          shift: float = 2.0) -> None:
    """A thick limb with a hard cel shadow on its lower right edge."""
    shadow = [(x + shift, y + shift) for x, y in pts]
    art.line(shadow, dark, width)
    art.line(pts, base, width - 3)
    top = [(x - shift * 0.8, y - shift * 0.8) for x, y in pts]
    art.line(top, lite, max(2.0, width - 10))


# ============================================================================
#  the bosses
# ============================================================================


def draw_crane(art: Art, S: int, phase: int) -> None:
    """铁臂 - the harbour gantry crane.  Wide boom, portal legs, one eye."""
    b = phase                      # the whole upper structure lifts one pixel

    # --- boom girder -------------------------------------------------------
    art.poly([(22, 20 + b), (106, 20 + b), (116, 34 + b), (12, 34 + b)], BASE)
    art.poly([(90, 20 + b), (106, 20 + b), (116, 34 + b), (90, 34 + b)], DARK)
    art.rect(22, 20 + b, 68, 2, LITE)
    for i in range(5):
        x0 = 24 + i * 17
        art.line([(x0, 21 + b), (x0 + 17, 33 + b)], DEEPER, 1.1)
        art.line([(x0 + 17, 21 + b), (x0, 33 + b)], DEEPER, 1.1)
    # counterweight blocks on the boom ends
    art.rect(6, 16 + b, 10, 20, DARK)
    art.rect(6, 16 + b, 10, 2, LITE)
    art.rect(112, 16 + b, 10, 20, DARK)
    art.rect(112, 16 + b, 10, 2, LITE)

    # --- pylon above the boom ---------------------------------------------
    art.rect(58, 4 + b, 12, 18, DARK)
    art.rect(58, 4 + b, 12, 2, LITE)
    art.poly([(55, 22 + b), (73, 22 + b), (64, 12 + b)], DARK)

    # --- portal legs -------------------------------------------------------
    art.poly([(14, 32 + b), (28, 32 + b), (24, 108), (16, 108)], BASE)
    art.poly([(22, 32 + b), (28, 32 + b), (24, 108), (20, 108)], DARK)
    art.rect(4, 108, 22, 11, DARK)
    art.rect(4, 108, 22, 2, LITE)
    art.poly([(100, 32 + b), (114, 32 + b), (112, 108), (104, 108)], BASE)
    art.poly([(108, 32 + b), (114, 32 + b), (112, 108), (108, 108)], DARK)
    art.rect(102, 108, 22, 11, DARK)
    art.rect(102, 108, 22, 2, LITE)
    # diagonal bracing in the gap between the legs (behind the body)
    art.line([(30, 104), (46, 88)], DEEPER, 1.6)
    art.line([(98, 104), (82, 88)], DEEPER, 1.6)
    art.line([(36, 70), (92, 70)], DEEPER, 1.2)

    # --- machine house (the head) -----------------------------------------
    art.poly([(44, 42), (84, 42), (88, 34), (40, 34)], BASE)
    art.rect(44, 34, 40, 2, LITE)
    art.rect(46, 42, 36, 42, BASE)
    art.rect(68, 42, 14, 42, DARK)
    art.rect(46, 42, 36, 1, LITE)
    art.rect(46, 83, 36, 1, DEEPER)
    # eye
    _eye(art, 64, 56, 10.0, phase, bright=0)
    # jaw grille
    art.rect(52, 70, 24, 12, DEEPER)
    for gx in (54, 58, 62, 66, 70):
        art.rect(gx, 72, 1, 8, shade(DEEPER, 1.7))
    art.rect(52, 70, 24, 1, DARK)

    # --- two heavy claw arms (in front of the body) ------------------------
    # left arm: shoulder -> elbow -> grabber
    _limb(art, [(48, 50), (30, 82)], 19)
    art.disc(30, 82, 9.0, DARK)
    art.disc(29, 81, 7.0, BASE)
    art.rect(18, 86, 16, 9, DEEPER)
    art.rect(19, 86, 14, 2, LITE)
    art.poly([(19, 95), (25, 95), (20, 106), (14, 106)], BASE)
    art.poly([(27, 95), (33, 95), (37, 106), (31, 106)], BASE)
    art.poly([(23, 95), (28, 95), (28, 102), (23, 102)], BASE)
    # right arm
    _limb(art, [(80, 50), (98, 82)], 19)
    art.disc(98, 82, 9.0, DARK)
    art.disc(99, 81, 7.0, BASE)
    art.rect(94, 86, 16, 9, DEEPER)
    art.rect(95, 86, 14, 2, LITE)
    art.poly([(103, 95), (109, 95), (114, 106), (108, 106)], BASE)
    art.poly([(95, 95), (101, 95), (97, 106), (91, 106)], BASE)
    art.poly([(100, 95), (105, 95), (105, 102), (100, 102)], BASE)


def _sign_row(art: Art, cx: int, y: int, h: int, width: float,
              shift: int = 0) -> None:
    """One row of mismatched signboard panels - the queen's building blocks."""
    parts = 3 if int(width) % 2 == 0 else 2
    w = width / parts
    x = cx - width / 2.0
    for i in range(parts):
        px = x + i * w
        tone = (BASE, DARK, LITE)[(shift + i) % 3]
        art.rect(px + 1, y, w - 2, h - 1, tone)
        if (shift + i) % 3 == 0:
            art.rect(px + 2, y + 2, w - 4, 2, TRIM)
        elif (shift + i) % 3 == 1:
            art.rect(px + 3, y + 3, max(2, w - 8), 1, LITE)
        else:
            art.rect(px + 2, y + 2, max(2, w - 6), 1, DEEPER)
    art.rect(cx - width / 2.0, y, width, 1, DEEPER)


def draw_queen(art: Art, S: int, phase: int) -> None:
    """灯姬 - the signboard queen.  Stacked panels, mask face, antenna crown."""
    cx = 64
    b = phase                      # the mask and crown drift one pixel

    # --- crown of antennae -------------------------------------------------
    for i, (ax, top) in enumerate(((46, 20), (55, 11), (64, 7), (73, 11), (82, 20))):
        art.rect(ax, top + b, 2, 30 - top, DARK)
        art.disc(ax + 1, top + b, 3.0, DEEPER)
        art.disc(ax + 1, top + b, 1.4, LAMP if i % 2 == 0 else DEEPER)
    art.rect(52, 28 + b, 24, 3, DARK)
    art.rect(52, 28 + b, 24, 1, LITE)

    # --- panel arms (drawn in front of the torso) --------------------------
    # --- tiered signboard skirt (the base never moves) ---------------------
    for i, (y, w) in enumerate(((84, 40), (90, 48), (96, 56), (102, 64), (108, 72))):
        _sign_row(art, cx, y, 7, w, i)

    # --- signboard torso ---------------------------------------------------
    for i, (y, w) in enumerate(((54, 36), (62, 42), (70, 46))):
        _sign_row(art, cx, y, 9, w, i + 1)

    # --- panel arms over the torso -----------------------------------------
    art.poly([(28, 58), (42, 58), (38, 90), (24, 90)], BASE)
    art.poly([(35, 58), (42, 58), (38, 90), (31, 90)], DARK)
    art.rect(24, 88, 14, 1, DEEPER)
    art.disc(31, 92, 4.6, DARK)
    art.poly([(86, 58), (100, 58), (104, 90), (90, 90)], BASE)
    art.poly([(93, 58), (100, 58), (104, 90), (97, 90)], DARK)
    art.rect(90, 88, 14, 1, DEEPER)
    art.disc(97, 92, 4.6, DARK)

    # --- mask face of light ------------------------------------------------
    art.poly([(50, 30 + b), (78, 30 + b), (82, 42 + b), (74, 58 + b),
              (54, 58 + b), (46, 42 + b)], PAPER)
    art.poly([(64, 30 + b), (78, 30 + b), (82, 42 + b), (74, 58 + b),
              (64, 58 + b)], shade(PAPER, 0.80))
    art.rect(50, 30 + b, 28, 1, WHITE)
    # eye slits and the light between them
    art.poly([(52, 38 + b), (60, 36 + b), (60, 42 + b), (52, 42 + b)], INK)
    art.poly([(68, 36 + b), (76, 38 + b), (76, 42 + b), (68, 42 + b)], INK)
    slit = 20 if phase == 0 else 16
    art.rect(62, 32 + b, 4, slit, WHITE)
    art.rect(63, 34 + b, 2, slit - 4, LAMP)
    # jaw line
    art.rect(54, 52 + b, 20, 1, shade(PAPER, 0.55))
    # collar
    art.rect(56, 58 + b, 16, 5, DARK)
    art.rect(56, 58 + b, 16, 1, LITE)


def draw_ring(art: Art, S: int, phase: int) -> None:
    """环 - the ghost train.  Round boiler face, lamp eye, tall conductor."""
    cx = 64
    b = phase

    # --- cowcatcher and buffer beam ---------------------------------------
    art.poly([(30, 100), (98, 100), (106, 118), (22, 118)], DEEPER)
    for gx in range(28, 104, 7):
        art.line([(gx, 101), (gx - 4, 117)], shade(DEEPER, 1.8), 1.4)
    art.rect(14, 92, 100, 10, BASE)
    art.rect(96, 92, 18, 10, DARK)
    art.rect(14, 92, 82, 1, LITE)
    art.disc(14, 97, 6, DARK)
    art.disc(14, 97, 2.6, DEEPER)
    art.disc(114, 97, 6, DARK)
    art.disc(114, 97, 2.6, DEEPER)

    # --- chimney (offset to the right) -------------------------------------
    art.poly([(86, 62), (104, 62), (100, 32), (90, 32)], BASE)
    art.poly([(98, 62), (104, 62), (100, 32), (96, 32)], DARK)
    art.rect(84, 26, 22, 7, DARK)
    art.rect(84, 26, 22, 2, LITE)

    # --- boiler face -------------------------------------------------------
    art.disc(cx, 70, 30, BASE)
    _half(art, cx, 70, 30, DARK, "r")
    _wedge(art, cx, 70, 30, 196, 254, LITE)
    art.ring(cx, 70, 26, DEEPER, 1.4)
    for ang in range(0, 360, 45):
        a = math.radians(ang)
        art.disc(cx + 27 * math.cos(a), 70 + 27 * math.sin(a), 1.4, DEEPER)

    # --- lamp eye ----------------------------------------------------------
    art.disc(cx, 66, 13, DEEPER)
    art.disc(cx, 66, 10.5, INK)
    ir = 7.5 if phase == 0 else 5.0
    art.disc(cx, 66, ir, LAMP)
    if phase == 0:
        art.disc(cx - 2.2, 63.5, 2.1, WHITE)

    # --- the tall conductor, standing on the boiler ------------------------
    art.poly([(54, 22 + b), (74, 22 + b), (79, 52), (49, 52)], BASE)
    art.poly([(66, 22 + b), (74, 22 + b), (79, 52), (69, 52)], DARK)
    art.rect(54, 22 + b, 20, 1, LITE)
    art.rect(63, 24 + b, 2, 28, DEEPER)          # coat seam
    art.poly([(55, 22 + b), (64, 32 + b), (73, 22 + b)], LITE)   # collar
    art.poly([(61, 22 + b), (64, 32 + b), (67, 22 + b)], DEEPER)
    # head and peaked cap
    art.disc(64, 15 + b, 7.0, LITE)
    _half(art, 64, 15 + b, 7.0, mix(LITE, BASE, 0.45), "r")
    art.rect(55, 6 + b, 18, 4, DEEPER)
    art.rect(52, 10 + b, 24, 2, shade(DEEPER, 1.6))
    art.rect(59, 13 + b, 10, 2, mix(LITE, INK, 0.55))
    # raised signalling arm
    _limb(art, [(55, 26), (40, 12)], 7, shift=1.5)
    art.disc(39, 11 + b, 3.2, BASE)


def draw_tide(art: Art, S: int, phase: int) -> None:
    """白潮 - the salt tide.  A heaving wave of white crystals, hollow core."""
    b = phase                      # the crest heaves up one pixel
    salt = PAPER
    salt_hi = WHITE
    salt_lo = mix(ASH, SLATE, 0.40)

    # --- the wave mass: a curling crest over a hollow ---------------------
    art.poly([(4, 118), (10, 92), (26, 64), (50, 36), (76, 18), (96, 14),
              (110, 26), (108, 46), (94, 54), (86, 46), (78, 58), (76, 78),
              (86, 98), (100, 118)], salt)
    # crystal spikes along the back of the wave
    for sx, sy, sh in ((18, 84, 8), (32, 58, 10), (52, 32, 9), (72, 16, 8),
                       (92, 12, 7)):
        art.poly([(sx - 5, sy + 8), (sx + 1, sy - sh), (sx + 6, sy + 6)], salt_hi)

    # --- crystal facets: mostly white, only a few grey planes -------------
    facets = [
        ([(10, 92), (26, 64), (22, 92), (6, 114)], salt_hi),
        ([(26, 64), (50, 36), (42, 66), (22, 92)], salt),
        ([(50, 36), (76, 18), (66, 44), (42, 66)], salt_hi),
        ([(76, 18), (96, 14), (88, 32), (66, 44)], salt),
        ([(22, 92), (42, 66), (38, 96), (14, 114)], salt_lo),
        ([(42, 66), (66, 44), (62, 74), (38, 96)], salt),
        ([(66, 44), (88, 32), (94, 54), (62, 74)], salt_lo),
        ([(62, 74), (94, 54), (78, 78), (86, 98), (58, 114), (38, 96)], salt),
    ]
    for poly, tone in facets:
        art.poly(poly, tone)
    for poly, _t in facets:
        art.line([poly[0], poly[2]], mix(salt_lo, INK, 0.5), 1.0)
        art.line([poly[0], poly[1]], mix(salt_lo, INK, 0.28), 1.0)

    # --- the hollow glowing core ------------------------------------------
    art.poly([(88, 34 + b), (96, 26 + b), (104, 34 + b), (102, 46 + b),
              (93, 48 + b), (88, 41 + b)], INK)
    art.poly([(90, 35 + b), (96, 30 + b), (101, 35 + b), (100, 43 + b),
              (94, 44 + b), (90, 39 + b)], salt_lo)
    art.poly([(92, 36 + b), (96, 32 + b), (99, 36 + b), (98, 41 + b),
              (95, 41 + b)], LAMP)
    art.disc(95.5, 37 + b, 2.0 if phase == 0 else 1.2, WHITE)

    # --- foam at the base --------------------------------------------------
    for i in range(9):
        x = 8 + i * 13
        art.disc(x, 114 + (i % 2), 4.6 - (i % 3), salt_hi)
    art.rect(4, 116, 116, 4, salt)
    art.rect(4, 116, 116, 1, salt_hi)


def draw_blank(art: Art, S: int, phase: int) -> None:
    """无色 - the chairman.  White suit, no face, a monolithic desk."""
    cx = 64
    b = phase

    # --- the monolith desk -------------------------------------------------
    art.poly([(6, 70), (122, 70), (122, 78), (6, 78)], SLATE)
    art.rect(6, 70, 116, 2, mix(SLATE, PAPER, 0.45))
    art.rect(6, 78, 116, 42, shade(SLATE, 0.62))
    art.rect(6, 78, 116, 1, shade(SLATE, 0.34))
    for gx in range(18, 122, 24):
        art.rect(gx, 80, 2, 38, shade(SLATE, 0.44))
    halftone(art, 8, 82, 112, 36, shade(SLATE, 0.50), cell=4.0, radius=0.9)
    art.rect(6, 70, 116, 1, TRIM)

    # --- shoulders and suit ------------------------------------------------
    art.poly([(30, 44), (98, 44), (108, 72), (20, 72)], WHITE)
    art.poly([(66, 44), (98, 44), (108, 72), (68, 72)], shade(WHITE, 0.82))
    art.rect(30, 44, 68, 1, PAPER)
    # lapels
    art.poly([(54, 44), (64, 62), (46, 58)], shade(WHITE, 0.90))
    art.poly([(74, 44), (64, 62), (82, 58)], shade(WHITE, 0.84))
    art.poly([(60, 44), (68, 44), (64, 62)], shade(WHITE, 0.72))
    # arms resting on the desk
    art.poly([(22, 58), (44, 58), (46, 72), (20, 72)], WHITE)
    art.poly([(84, 58), (106, 58), (108, 72), (82, 72)], shade(WHITE, 0.84))
    art.disc(28, 68, 4.2, PAPER)
    art.disc(100, 68, 4.2, PAPER)

    # --- faceless head -----------------------------------------------------
    art.disc(cx, 26 + b, 14, PAPER)
    _half(art, cx, 26 + b, 14, shade(PAPER, 0.82), "r")
    art.rect(52, 14 + b, 10, 2, WHITE)
    # no face at all - a blank oval with one cold collar pin
    art.rect(56, 38 + b, 16, 6, shade(WHITE, 0.88))
    art.rect(61, 40 + b, 6, 3, shade(PAPER, 0.9))
    art.disc(64, 41 + b, 1.6, LAMP)


def draw_mirror(art: Art, S: int, phase: int) -> None:
    """镜 - the colour mirror.  A floating frame with a reflected silhouette."""
    b = phase
    # --- ground shadow (it floats) ----------------------------------------
    art.ellipse(28, 114, 72, 8, mix(INK, NIGHT, 0.45))

    # --- frame -------------------------------------------------------------
    outer = [(30, 36), (38, 18), (52, 12), (64, 10), (76, 12), (90, 18),
             (98, 36), (98, 116), (30, 116)]
    art.poly(outer, BASE)
    art.poly([(74, 13), (76, 12), (90, 18), (98, 36), (98, 116), (82, 116)],
             DARK)
    art.poly([(38, 18), (52, 12), (64, 10), (64, 19), (48, 22), (44, 26)], LITE)
    # finial on the crest of the frame
    art.poly([(58, 11), (64, 3), (70, 11)], TRIM)
    art.poly([(61, 9), (64, 5), (67, 9)], shade(TRIM, 1.6))

    # --- glass -------------------------------------------------------------
    glass = [(41, 40), (46, 24), (56, 18), (64, 16), (72, 18), (82, 24),
             (87, 40), (87, 108), (41, 108)]
    art.poly(glass, mix(SLATE, PAPER, 0.30))
    # reflection streaks
    art.poly([(44, 40), (50, 26), (56, 22), (50, 44), (44, 100)], mix(PAPER, WHITE, 0.55))
    art.poly([(70, 20), (74, 24), (58, 104), (54, 104)], mix(PAPER, WHITE, 0.28))

    # --- the reflected silhouette -----------------------------------------
    rx = 64 + (1 if phase == 0 else -1)
    ry = 1 if phase == 0 else 0
    art.disc(rx, 46 + ry, 8.0, mix(SLATE, INK, 0.50))
    art.rect(rx - 4, 52 + ry, 8, 6, mix(SLATE, INK, 0.50))
    art.poly([(rx - 16, 66), (rx - 11, 58), (rx + 11, 58), (rx + 16, 66),
              (rx + 19, 108), (rx - 19, 108)], mix(SLATE, INK, 0.50))
    art.rect(rx - 16, 66, 32, 1, mix(SLATE, INK, 0.22))
    # the face in the glass keeps the colour it stole
    art.disc(rx - 3, 45 + ry, 1.7, LAMP)
    art.disc(rx + 3, 45 + ry, 1.7, LAMP)

    # --- feet ---------------------------------------------------------------
    art.rect(20, 114, 18, 8, DARK)
    art.rect(20, 114, 18, 1, LITE)
    art.rect(90, 114, 18, 8, DARK)
    art.rect(90, 114, 18, 1, LITE)


def draw_choir(art: Art, S: int, phase: int) -> None:
    """合唱 - the faded choir.  Organ pipes and horns that form a face."""
    b = phase
    # --- speaker horns (the ears) ------------------------------------------
    art.poly([(34, 58), (12, 46), (12, 78), (34, 66)], BASE)
    art.poly([(24, 53), (12, 46), (12, 78), (24, 70)], DARK)
    art.ellipse(8, 48, 8, 28, DEEPER)
    art.ellipse(10, 52, 4, 20, INK)
    art.poly([(94, 58), (116, 46), (116, 78), (94, 66)], BASE)
    art.poly([(104, 53), (116, 46), (116, 78), (104, 70)], DARK)
    art.ellipse(112, 48, 8, 28, DEEPER)
    art.ellipse(114, 52, 4, 20, INK)

    # --- organ pipes (the head) --------------------------------------------
    heights = [46, 56, 66, 74, 80, 84, 84, 80, 74, 66, 56]
    for i, h in enumerate(heights):
        w = 7
        x = 28 + i * 7
        top = 104 - h + b
        tone = (BASE, LITE, DARK)[i % 3]
        art.rect(x, top, w, 104 - top, tone)
        art.rect(x + w - 2, top, 2, 104 - top, shade(tone, 0.70))
        art.rect(x, top, w, 3, tone)               # flared pipe mouth
        art.rect(x, top, w, 1, shade(tone, 1.18))
        art.rect(x + w - 2, top, 2, 3, shade(tone, 0.70))

    # --- the face the pipes make -------------------------------------------
    art.poly([(44, 58), (59, 52), (59, 66), (44, 66)], INK)
    art.poly([(69, 52), (84, 58), (84, 66), (69, 66)], INK)
    art.rect(45, 58, 13, 2, mix(SLATE, INK, 0.2))
    # speaker cone as the mouth
    art.poly([(54, 78), (74, 78), (84, 102), (44, 102)], DEEPER)
    art.poly([(58, 82), (70, 82), (77, 98), (51, 98)], INK)
    art.rect(52, 76, 24, 3, DARK)

    # --- base ---------------------------------------------------------------
    art.rect(22, 102, 84, 8, DEEPER)
    art.rect(22, 102, 84, 1, LITE)
    art.rect(26, 110, 76, 4, shade(DEEPER, 0.68))


def draw_prism(art: Art, S: int, phase: int) -> None:
    """棱镜 - the endless prism.  A giant floating faceted crystal."""
    cx = 64
    b = phase
    # --- ground shadow (it floats) -----------------------------------------
    art.ellipse(26, 115, 68, 7, mix(INK, NIGHT, 0.45))

    apex = (64, 4 + b)
    sh_l = (38, 26 + b)
    sh_r = (90, 26 + b)
    bt_l = (36, 102)
    bt_r = (92, 102)
    mid_l = (48, 26 + b)
    mid_r = (78, 26 + b)

    # --- body --------------------------------------------------------------
    art.poly([sh_l, sh_r, bt_r, bt_l], BASE)
    # cap facets
    art.poly([apex, mid_r, (64, 26 + b)], mix(BASE, LITE, 0.40))
    art.poly([apex, (64, 26 + b), mid_l], PAPER)
    # body facets
    art.poly([mid_l, (64, 26 + b), (64, 102), (47, 102)], PAPER)
    art.poly([(64, 26 + b), mid_r, (79, 102), (64, 102)], mix(BASE, LITE, 0.50))
    art.poly([(64, 26 + b), sh_r, bt_r, (64, 102)], DARK)
    art.poly([sh_l, (64, 26 + b), (64, 102), bt_l], LITE)
    # short bottom taper
    art.poly([bt_l, bt_r, (80, 112), (48, 112)], DEEPER)
    # hard edges
    art.line([apex, bt_l], mix(BASE, INK, 0.30), 1.2)
    art.line([apex, bt_r], mix(BASE, INK, 0.42), 1.2)
    art.line([(64, 26 + b), (64, 102)], mix(BASE, INK, 0.26), 1.0)
    art.line([(38, 26 + b), (36, 102)], mix(BASE, INK, 0.34), 1.0)
    art.line([(90, 26 + b), (92, 102)], mix(BASE, INK, 0.40), 1.0)

    # --- the light shaft ----------------------------------------------------
    art.poly([(cx - 3, 70), (cx + 3, 70), (cx + 6, 12 + b), (cx - 6, 12 + b)],
             mix(PAPER, BASE, 0.35))
    art.poly([(cx - 1, 70), (cx + 1, 70), (cx + 2, 14 + b), (cx - 2, 14 + b)],
             LAMP)

    # --- the pale core ------------------------------------------------------
    core_r = 11.0 if phase == 0 else 8.0
    art.disc(cx, 70, core_r + 1, mix(LAMP, BASE, 0.30))
    art.disc(cx, 70, core_r, LAMP)
    art.disc(cx, 70, core_r * 0.45, WHITE)

    # --- drifting shards ----------------------------------------------------
    art.poly([(102, 34), (112, 48), (104, 62), (96, 50)], LITE)
    art.poly([(106, 36), (112, 48), (108, 54)], mix(LITE, BASE, 0.4))
    art.poly([(14, 46), (22, 56), (16, 68), (10, 58)], mix(LITE, SLATE, 0.45))


# ============================================================================
#  build
# ============================================================================

DRAW = {
    "crane": draw_crane,
    "queen": draw_queen,
    "ring": draw_ring,
    "tide": draw_tide,
    "blank": draw_blank,
    "mirror": draw_mirror,
    "choir": draw_choir,
    "prism": draw_prism,
}


def load_roster() -> list[dict]:
    data = json.loads(ROSTER_PATH.read_text(encoding="utf-8"))
    return data["bosses"]


def build_boss(key: str) -> list[Sprite]:
    draw = DRAW[key]
    frames = []
    for phase in (0, 1):
        art = Art(SIZE, SIZE)
        draw(art, SIZE, phase)
        frames.append(Sprite(f"boss_{key}_{phase}", art.pixels(), SIZE // 2, SIZE - 1))
    return frames


# ---------------------------------------------------------------- validation


def validate(entries: list[dict]) -> list[str]:
    """Size, RGB, transparent key, no pure black, margins, registration."""
    problems: list[str] = []
    for e in entries:
        key = e["key"]
        for i, px in enumerate(e["frames"]):
            if px.shape != (SIZE, SIZE, 3):
                problems.append(f"{key}_{i}: shape {px.shape} != ({SIZE},{SIZE},3)")
                continue
            opaque = px.sum(axis=2) > 0
            if (px[opaque] == 0).any():
                problems.append(f"{key}_{i}: pure black in opaque pixels")
            transparent = px[~opaque]
            if transparent.size and not (transparent == 0).all():
                problems.append(f"{key}_{i}: transparent pixels are not exactly (0,0,0)")
            ys, xs = np.nonzero(opaque)
            if len(xs) == 0:
                problems.append(f"{key}_{i}: empty sprite")
                continue
            margin = int(min(xs.min(), ys.min(), SIZE - 1 - xs.max(), SIZE - 1 - ys.max()))
            e["margin"] = int(margin) if "margin" not in e else min(e["margin"], margin)
            if margin < 2:
                problems.append(f"{key}_{i}: transparent border is only {margin}px "
                                f"(bbox x {xs.min()}..{xs.max()}, y {ys.min()}..{ys.max()})")
        f0, f1 = e["frames"]
        if f0.shape == f1.shape:
            diff = int((f0.astype(np.int32) != f1.astype(np.int32)).any(axis=2).sum())
            if diff < 4:
                problems.append(f"{key}: frames are nearly identical ({diff} px)")
            bottoms = []
            for px in (f0, f1):
                rows = np.nonzero((px.sum(axis=2) > 0).any(axis=1))[0]
                bottoms.append(int(rows.max()) if len(rows) else -1)
            if bottoms[0] != bottoms[1]:
                problems.append(f"{key}: bottom edge moves between frames "
                                f"({bottoms[0]} vs {bottoms[1]})")
    return problems


# ------------------------------------------------------------- contact sheet


def _font(size: int):
    for name in ("consola.ttf", "arial.ttf", "segoeui.ttf"):
        try:
            return ImageFont.truetype(f"C:/Windows/Fonts/{name}", size)
        except OSError:
            continue
    return ImageFont.load_default()


def build_sheet(entries: list[dict], zoom: int) -> Image.Image:
    """zoom=1: both idle frames at actual size.  zoom=2: frame 0 at 2x."""
    cols = 4
    pad = 8
    label_h = 16
    block_w = SIZE * zoom * 2 + 6 if zoom == 1 else SIZE * zoom
    width = pad * 2 + cols * (block_w + pad)
    height = pad * 2 + 2 * (SIZE * zoom + label_h + pad)
    sheet = Image.new("RGB", (width, height), NIGHT)
    draw = ImageDraw.Draw(sheet)
    f_small = _font(12)

    for n, entry in enumerate(entries):
        col = n % cols
        row = n // cols
        bx = pad + col * (block_w + pad)
        by = pad + row * (SIZE * zoom + label_h + pad)
        if zoom == 1:
            for i in range(2):
                img = Image.fromarray(entry["frames"][i])
                sheet.paste(img, (bx + i * (SIZE + 6), by))
                draw.rectangle([bx + i * (SIZE + 6) - 1, by - 1,
                                bx + i * (SIZE + 6) + SIZE, by + SIZE],
                               outline=(58, 34, 110))
        else:
            img = Image.fromarray(entry["frames"][0]).resize(
                (SIZE * zoom, SIZE * zoom), Image.NEAREST)
            sheet.paste(img, (bx + (block_w - SIZE * zoom) // 2, by))
            draw.rectangle([bx + (block_w - SIZE * zoom) // 2 - 1, by - 1,
                            bx + (block_w + SIZE * zoom) // 2, by + SIZE * zoom],
                           outline=(58, 34, 110))
        draw.text((bx + 2, by + SIZE * zoom + 2),
                  f"{entry['key']} {entry['name']} {SIZE}px x{zoom}",
                  font=f_small, fill=(168, 172, 180))
    return sheet


def build_combined(entries: list[dict]) -> Image.Image:
    top = build_sheet(entries, 1)
    bottom = build_sheet(entries, 2)
    head = 26
    out = Image.new("RGB", (max(top.width, bottom.width), head + top.height + bottom.height),
                    NIGHT)
    draw = ImageDraw.Draw(out)
    draw.text((8, 5), "CHROMA NIGHTWALK - BOSSES 128x128  (top: 1x both frames, "
                       "bottom: 2x nearest frame 0)",
              font=_font(15), fill=(236, 232, 220))
    out.paste(top, (0, head))
    out.paste(bottom, (0, head + top.height))
    return out


def write_legend(entries: list[dict], path: Path) -> None:
    lines = [
        "ChromaNightwalk - boss sprite contact sheet",
        "",
        f"{'key':<8} {'name':<6} {'title':<18} hp",
        "-" * 72,
    ]
    for e in entries:
        lines.append(f"{e['key']:<8} {e['name']:<6} {e['title']:<18} {e['hp']}")
    lines += [
        "",
        "Sprites: art/gen/sprites/boss_<key>_0.png / boss_<key>_1.png",
        "Each boss is a two frame idle: same silhouette, 1px bob / pulsing eye.",
        "Greys only (STEEL/ASH/SLATE) plus PAPER highlights and one pale lamp eye;",
        "the engine paints coloured shields and bullets on top of these sprites.",
        "Transparent pixels are exactly RGB(0,0,0); darkest colour is INK(16,12,28).",
    ]
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


# ------------------------------------------------------------------- main


def main() -> int:
    roster = load_roster()
    SPRITE_DIR.mkdir(parents=True, exist_ok=True)
    BUILD_DIR.mkdir(parents=True, exist_ok=True)

    entries = []
    problems: list[str] = []
    for item in roster:
        key = item["key"]
        if key not in DRAW:
            raise SystemExit(f"no drawing routine for boss '{key}'")
        frames = build_boss(key)
        for i, frame in enumerate(frames):
            path = SPRITE_DIR / f"boss_{key}_{i}.png"
            Image.fromarray(frame.pixels).save(path)
            with Image.open(path) as saved:
                if saved.mode != "RGB":
                    problems.append(f"{path.name}: saved as {saved.mode}, expected RGB")
                if saved.size != (SIZE, SIZE):
                    problems.append(f"{path.name}: saved as {saved.size}, expected {(SIZE, SIZE)}")
        entries.append({"key": key, "name": item["name"], "title": item["title"],
                        "hp": item["hp"], "frames": [f.pixels for f in frames]})

    sheet1 = build_sheet(entries, 1)
    sheet2 = build_sheet(entries, 2)
    sheet1.save(BUILD_DIR / "bosses_sheet_1x.png")
    sheet2.save(BUILD_DIR / "bosses_sheet_2x.png")
    build_combined(entries).save(BUILD_DIR / "bosses_sheet.png")
    write_legend(entries, BUILD_DIR / "bosses_sheet.txt")

    problems = validate(entries)
    tight = [f"{e['key']}({e['margin']}px)" for e in entries if e["margin"] < 2]
    print(f"bosses: {len(entries)} bosses, {len(entries) * 2} sprites -> {SPRITE_DIR}")
    print(f"sheet: {BUILD_DIR / 'bosses_sheet.png'}")
    if tight:
        print(f"margins: thin transparent border on {len(tight)} sprites {', '.join(tight)}")
    else:
        print("margins: 2px+ transparent border on every sprite")
    if problems:
        print("VALIDATION PROBLEMS:")
        for p in problems:
            print("  -", p)
    else:
        print("validation: ok (size, RGB, transparent key, no pure black, margins)")
    return 1 if problems else 0


if __name__ == "__main__":
    raise SystemExit(main())
