r"""Procedural enemy sprites for ChromaNightwalk (褪色軍 / "Faded Army").

The Faded Army is a corporation's grey-scale cyber army: they drained the
city's colour, so every enemy is rendered in the STEEL / ASH / SLATE greys with
hard ink outlines, flat cel shading and a single pale visor light.  No
saturated colour is used on any enemy - the engine paints coloured shields
over them and those colours have to stay readable.

Elites (size 64) are bigger, heavier and carry dark violet trim so they read
as a different rank at a glance.

Every enemy is drawn as a two frame idle: the silhouette is identical in both
frames, only a one pixel body bob, a small limb shift or a blinking lamp
changes, so swapping frames never jitters the sprite against its collision
circle.  Ground units are drawn three-quarter top-down with their feet near
the bottom edge; flying and rolling units are drawn centred.

Run from the project root:

    python tools\art\enemies.py
"""

from __future__ import annotations

import json
import math
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from artlib import (ASH, DEEP, INK, NIGHT, PAPER, SLATE, STEEL, VIOLET, WHITE,
                    Art, Sprite, halftone, shade)

ROOT = Path(__file__).resolve().parent.parent.parent
SPRITE_DIR = ROOT / "art" / "gen" / "sprites"
BUILD_DIR = ROOT / "build" / "art"
ZOOM_DIR = BUILD_DIR / "zoom"
ROSTER_PATH = ROOT / "data" / "enemies.json"
FONT_PATH = ROOT / "res" / "font.bin"

# --- the faded palette -----------------------------------------------------

BASE = STEEL                     # main armour grey
DARK = shade(STEEL, 0.68)        # hard cel shadow on the right of every form
DEEPER = shade(STEEL, 0.46)      # undersides, straps, vents
LITE = ASH                       # top-edge highlights
TRIM = VIOLET                    # elite trim
TRIMD = DEEP                     # elite deep trim
LAMP = PAPER                     # the single pale visor light
HT = shade(STEEL, 0.58)          # halftone dots - neutral grey, never blue
WEB = shade(STEEL, 1.18)         # pale silk thread for the weaver's web

# --- primitives ------------------------------------------------------------


def _half(art: Art, cx: float, cy: float, r: float, color, side: str = "r",
          steps: int = 8):
    """Hard-edged half disc - the cel shadow of a round form."""
    a0, a1 = (-90.0, 90.0) if side == "r" else (90.0, 270.0)
    pts = []
    for i in range(steps + 1):
        a = math.radians(a0 + (a1 - a0) * i / steps)
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    art.poly(pts, color)


def _sector(art: Art, cx: float, cy: float, r: float, a0: float, a1: float,
            color, steps: int = 8):
    """Hard-edged pie sector (degrees, image coordinates: y grows downward)."""
    pts = [(cx, cy)]
    for i in range(steps + 1):
        a = math.radians(a0 + (a1 - a0) * i / steps)
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    art.poly(pts, color)


def _legs(art: Art, cx: int, hip: int, h: int, gap: int = 2, w: int = 4,
          base=BASE, dark=DARK):
    """Two planted legs with hard boots.  Static in both frames."""
    lx = cx - gap - w
    rx = cx + gap
    art.rect(lx, hip, w, h, base)
    art.rect(rx, hip, w, h, dark)
    art.rect(lx, hip + h - 4, w, 1, LITE)
    art.rect(lx - 1, hip + h - 3, w + 2, 3, INK)
    art.rect(rx - 1, hip + h - 3, w + 2, 3, INK)


def _torso(art: Art, cx: int, top: int, bot: int, sw: int, sh: int = 3,
           base=BASE, dark=DARK):
    """Trapezoid chest, wide at the shoulders, with a hard right-hand shadow."""
    hw = sw / 2.0
    bw = hw - 2.0
    art.poly([(cx - hw, top), (cx + hw, top), (cx + bw, bot), (cx - bw, bot)],
             base)
    art.poly([(cx + hw - sh, top), (cx + hw, top), (cx + bw, bot),
              (cx + bw - sh, bot)], dark)
    art.rect(cx - hw + 1, top, sw - 2, 1, LITE)


def _head(art: Art, cx: int, top: int, w: int = 12, h: int = 9,
          slit: int | None = None, base=BASE, dark=DARK):
    """Boxy combat helmet with one pale visor slit."""
    x = cx - w // 2
    art.rect(x, top, w, h, base)
    art.rect(x + w - 2, top, 2, h, dark)
    art.rect(x, top, w, 1, LITE)
    sw = slit if slit is not None else w - 4
    art.rect(cx - sw // 2, top + h - 4, sw, 2, LAMP)
    art.rect(x + 1, top + h - 1, w - 3, 1, DEEPER)


def _lamp(art: Art, cx: float, cy: float, r: float, phase: int,
          bright: int = 0):
    """Indicator lamp: a dark lens that lights up on one frame."""
    art.disc(cx, cy, r, DEEPER)
    if phase == bright:
        art.disc(cx, cy, r * 0.62, LAMP)


def _greaves(art: Art, cx: int, hip: int, h: int, gap: int, w: int):
    """Thin leg pair for the light infantry silhouettes."""
    lx = cx - gap - w
    rx = cx + gap
    art.rect(lx, hip, w, h, BASE)
    art.rect(rx, hip, w, h, DARK)
    art.rect(lx - 1, hip + h - 2, w + 2, 2, INK)
    art.rect(rx - 1, hip + h - 2, w + 2, 2, INK)


# --- the roster ------------------------------------------------------------
# One function per enemy.  Each draws a single frame; `phase` is 0 or 1 and
# only ever produces a small, registered difference.


def draw_grunt(art: Art, S: int, phase: int) -> None:
    """灰卒 - melee chaser.  Plain soldier, right fist raised."""
    cx = S // 2
    b = phase
    _legs(art, cx, 27, 10, gap=2, w=4)
    art.rect(10, 16 + b, 4, 11, BASE)
    art.rect(10, 24 + b, 4, 3, DEEPER)
    art.rect(26, 15 + b, 4, 9, DARK)
    art.rect(27, 8 + b, 5, 8, BASE)
    art.rect(27, 8 + b, 5, 1, LITE)
    art.rect(28, 11 + b, 3, 1, DEEPER)
    _torso(art, cx, 13 + b, 28 + b, 14)
    art.rect(15, 16 + b, 6, 2, LITE)
    _head(art, cx, 5 + b, 12, 9)
    art.rect(cx - 1, 3 + b, 2, 3, DEEPER)


def draw_mite(art: Art, S: int, phase: int) -> None:
    """灰蚀虫 - swarm bug.  Low carapace, six spiky legs, one pale eye."""
    cx = S // 2
    lift = phase
    for a, b_ in ((9, (4, 9)), (12, (3, 13)), (15, (5, 19))):
        art.line([(cx - 4, a + 1), b_], DARK, width=1.4)
    for a, b_ in ((9, (20, 9)), (12, (20, 13)), (15, (19, 19))):
        art.line([(cx + 4, a + 1), b_], DARK, width=1.4)
    art.disc(cx, 11 - lift, 5, BASE)
    _half(art, cx, 11 - lift, 5, DARK, "r")
    art.rect(cx - 3, 7 - lift, 4, 1, LITE)
    art.disc(cx, 16 + lift, 3.2, DARK)
    art.disc(cx, 16 + lift, 1.6, LAMP if phase == 0 else DEEPER)
    art.line([(cx - 2, 18), (cx - 4, 20)], DEEPER, width=1.2)
    art.line([(cx + 2, 18), (cx + 4, 20)], DEEPER, width=1.2)


def draw_gunner(art: Art, S: int, phase: int) -> None:
    """灰枪手 - ranged single shot.  Soldier with a long diagonal rifle."""
    cx = S // 2
    b = phase
    _legs(art, cx, 27, 10, gap=2, w=4)
    art.rect(10, 17 + b, 4, 9, BASE)
    art.rect(26, 17 + b, 4, 9, DARK)
    _torso(art, cx, 13 + b, 28 + b, 13)
    _head(art, cx, 5 + b, 12, 9)
    art.poly([(7, 30), (10, 33), (31, 17), (28, 14)], DEEPER)
    art.poly([(8, 29.5), (10.5, 32), (30, 16.5), (28, 14)], BASE)
    art.poly([(4, 30), (9, 28), (11, 32), (6, 34)], DARK)
    art.rect(18, 17, 6, 3, DARK)
    art.rect(18, 17, 6, 1, LITE)


def draw_hound(art: Art, S: int, phase: int) -> None:
    """灰猎犬 - fast dash.  Low four legged hound with a raised tail."""
    cx = S // 2
    b = phase
    art.poly([(10, 18), (5, 11), (3, 13), (9, 20)], DARK)
    art.rect(13, 25, 4, 8, DARK)
    art.rect(18, 25, 4, 7, DARK)
    art.rect(9, 28, 4, 9, BASE)
    art.rect(23, 28, 4, 9, BASE)
    art.rect(8, 35, 6, 2, INK)
    art.rect(22, 35, 6, 2, INK)
    art.rect(11, 17 + b, 20, 10, BASE)
    art.rect(29, 17 + b, 2, 10, DARK)
    art.rect(11, 17 + b, 20, 1, LITE)
    art.poly([(14, 21 + b), (18, 21 + b), (16, 13 + b)], DARK)
    art.poly([(22, 21 + b), (26, 21 + b), (25, 13 + b)], DARK)
    art.poly([(13, 21 + b), (27, 21 + b), (29, 28 + b), (24, 33 + b),
              (16, 33 + b), (11, 28 + b)], BASE)
    art.poly([(21, 21 + b), (27, 21 + b), (29, 28 + b), (24, 33 + b),
              (21, 33 + b)], DARK)
    art.rect(14, 24 + b, 4, 2, LAMP if phase == 0 else DEEPER)
    art.rect(22, 24 + b, 4, 2, LAMP if phase == 0 else DEEPER)
    art.rect(16, 30 + b, 8, 2, DEEPER)
    art.rect(17, 30 + b, 2, 2, LITE)


def draw_bomber(art: Art, S: int, phase: int) -> None:
    """灰爆兵 - suicide blast.  A hunched trooper carrying a huge bomb."""
    cx = S // 2
    b = phase
    art.rect(14, 30, 6, 7, BASE)
    art.rect(21, 30, 6, 7, DARK)
    art.rect(13, 34, 8, 3, INK)
    art.rect(20, 34, 8, 3, INK)
    art.rect(9, 16 + b, 5, 9, BASE)
    art.rect(26, 16 + b, 5, 9, DARK)
    art.disc(cx, 22, 9, BASE)
    _half(art, cx, 22, 9, DARK, "r")
    art.rect(cx - 5, 15, 5, 2, LITE)
    art.rect(cx - 3, 24, 6, 6, DEEPER)
    art.rect(cx - 3, 24, 6, 1, DARK)
    _head(art, cx, 5 + b, 11, 8, slit=7)
    art.rect(cx - 1, 3 + b, 2, 3, DEEPER)
    _lamp(art, cx, 15, 1.6, phase, bright=0)


def draw_turret(art: Art, S: int, phase: int) -> None:
    """灰炮塔 - stationary shooter.  A bolted down pedestal with twin barrels."""
    cx = S // 2
    b = phase
    art.poly([(8, 36), (32, 36), (27, 27), (13, 27)], DARK)
    art.rect(13, 27, 14, 1, DEEPER)
    art.rect(15, 19 + b, 10, 9, BASE)
    art.rect(23, 19 + b, 2, 9, DARK)
    art.rect(11, 9 + b, 18, 11, BASE)
    art.rect(27, 9 + b, 2, 11, DARK)
    art.rect(11, 9 + b, 18, 1, LITE)
    art.rect(15, 20 + b, 4, 11, DARK)
    art.rect(21, 20 + b, 4, 11, DARK)
    art.rect(15, 20 + b, 1, 11, LITE)
    art.rect(21, 20 + b, 1, 11, LITE)
    art.rect(15, 29 + b, 4, 2, DEEPER)
    art.rect(21, 29 + b, 4, 2, DEEPER)
    _lamp(art, cx, 13 + b, 2.0, phase, bright=0)


def draw_shielder(art: Art, S: int, phase: int) -> None:
    """灰盾卫 - frontal shield.  Almost entirely hidden behind a tower shield."""
    cx = S // 2
    b = phase
    art.rect(cx - 8, 36, 6, 9, BASE)
    art.rect(cx + 2, 36, 6, 9, DARK)
    art.rect(cx - 9, 42, 8, 3, INK)
    art.rect(cx + 1, 42, 8, 3, INK)
    art.poly([(10, 13), (38, 13), (36, 36), (12, 36)], BASE)
    art.poly([(28, 13), (38, 13), (36, 36), (26, 36)], DARK)
    art.rect(10, 13, 28, 1, LITE)
    art.rect(21, 13, 6, 23, DEEPER)
    art.rect(22, 13, 2, 23, shade(STEEL, 0.9))
    art.rect(13, 17, 2, 2, LITE)
    art.rect(33, 17, 2, 2, LITE)
    art.rect(13, 30, 2, 2, LITE)
    art.rect(33, 30, 2, 2, LITE)
    _head(art, cx, 5 + b, 13, 9, slit=8)
    art.rect(cx - 1, 3 + b, 2, 3, DEEPER)


def draw_lobber(art: Art, S: int, phase: int) -> None:
    """灰抛弹手 - mortar arc.  Soldier shouldering a fat angled mortar tube."""
    cx = S // 2
    b = phase
    _legs(art, cx, 27, 10, gap=2, w=4)
    art.rect(11, 17 + b, 4, 10, BASE)
    art.rect(25, 16 + b, 4, 11, DARK)
    _torso(art, cx, 13 + b, 28 + b, 13)
    _head(art, cx, 5 + b, 12, 9)
    art.poly([(7, 27), (11, 30), (15, 7), (10, 4)], DEEPER)
    art.poly([(8, 26), (10.5, 27.5), (14, 7), (11, 5.5)], BASE)
    art.poly([(10, 4), (15, 7), (14, 9), (9, 6)], LITE)
    art.rect(13, 14, 3, 2, DARK)


def draw_drone(art: Art, S: int, phase: int) -> None:
    """灰无人机 - flying orbit shooter.  Quad rotor, drawn centred."""
    cx = S // 2
    cy = S // 2
    b = phase
    for dx, dy in ((-8, -8), (8, -8), (-8, 8), (8, 8)):
        art.line([(cx, cy), (cx + dx, cy + dy)], DARK, width=2.0)
    for dx, dy in ((-8, -8), (8, -8), (-8, 8), (8, 8)):
        art.disc(cx + dx, cy + dy, 3.8, None, outline=DARK, width=1.4)
        art.disc(cx + dx, cy + dy, 2.3, SLATE)
        ang = math.radians(20 + 40 * phase)
        art.line([(cx + dx - 2.3 * math.cos(ang), cy + dy - 2.3 * math.sin(ang)),
                  (cx + dx + 2.3 * math.cos(ang), cy + dy + 2.3 * math.sin(ang))],
                 LITE, width=1.2)
    art.disc(cx, cy + b, 5.4, BASE)
    _half(art, cx, cy + b, 5.4, DARK, "r")
    art.rect(cx - 4, cy - 4 + b, 4, 1, LITE)
    art.disc(cx, cy + 2 + b, 2.2, LAMP if phase == 0 else DEEPER)
    art.rect(cx - 1, cy - 7 + b, 2, 3, DEEPER)


def draw_saw(art: Art, S: int, phase: int) -> None:
    """灰锯轮 - rolling saw.  A toothed blade, drawn centred."""
    cx = S // 2
    cy = S // 2
    art.poly([(cx - 5, 3), (cx + 5, 3), (cx + 3, 10), (cx - 3, 10)], DEEPER)
    art.rect(cx - 2, 3, 4, 3, DARK)
    r_out, r_in, teeth = 14.0, 10.5, 12
    rot = math.radians(-90.0) + phase * (2 * math.pi / teeth)
    pts = []
    for i in range(teeth):
        a = rot + i * 2 * math.pi / teeth
        pts.append((cx + r_out * math.cos(a), cy + r_out * math.sin(a)))
        m = a + math.pi / teeth
        pts.append((cx + r_in * math.cos(m), cy + r_in * math.sin(m)))
    art.poly(pts, BASE)
    art.disc(cx, cy, 9.6, DARK)
    _sector(art, cx, cy, 9.6, 150, 230, LITE)
    for i in range(4):
        a = rot + i * math.pi / 2
        art.disc(cx + 6.4 * math.cos(a), cy + 6.4 * math.sin(a), 1.5, DEEPER)
    art.disc(cx, cy, 3.0, SLATE)
    art.disc(cx, cy, 1.2, LAMP if phase == 0 else DEEPER)


def draw_weaver(art: Art, S: int, phase: int) -> None:
    """灰织网者 - slow field.  Spindly spinner trailing a grey web fan."""
    cx = S // 2
    b = phase
    root = (cx - 7, 19)
    tips = ((6, 9), (5, 19), (7, 29))
    for t in tips:
        art.line([root, t], WEB, width=1.1)
    art.line([tips[0], tips[1]], WEB, width=1.1)
    art.line([tips[1], tips[2]], WEB, width=1.1)
    art.line([(cx - 5, 25), (cx - 9, 30), (cx - 10, 36)], DARK, width=1.4)
    art.line([(cx - 3, 27), (cx - 7, 32), (cx - 8, 36)], DARK, width=1.4)
    art.line([(cx + 5, 25), (cx + 9, 30), (cx + 10, 35)], DARK, width=1.4)
    art.line([(cx + 3, 27), (cx + 7, 32), (cx + 8, 36)], DARK, width=1.4)
    art.disc(cx, 20 + b, 6, BASE)
    _half(art, cx, 20 + b, 6, DARK, "r")
    art.rect(cx - 4, 15 + b, 4, 1, LITE)
    art.disc(cx, 12 + b, 3.2, DARK)
    art.disc(cx, 12 + b, 1.5, LAMP if phase == 0 else DEEPER)
    art.disc(cx - 6, 19 + b, 3.0, LITE)


def draw_miner(art: Art, S: int, phase: int) -> None:
    """灰布雷器 - drops mines.  Soldier with a hopper slung on its back."""
    cx = S // 2
    b = phase
    art.rect(7, 8, 13, 14, DARK)
    art.rect(7, 8, 13, 1, SLATE)
    art.rect(9, 11, 2, 8, DEEPER)
    art.poly([(9, 22), (18, 22), (17, 28), (10, 28)], DEEPER)
    art.rect(12, 28, 3, 4, DARK)
    art.disc(cx, 30, 2.4, SLATE if phase == 0 else DEEPER)
    _legs(art, cx, 27, 10, gap=2, w=4)
    art.rect(11, 17 + b, 4, 10, BASE)
    art.rect(25, 17 + b, 4, 10, DARK)
    _torso(art, cx, 13 + b, 28 + b, 12)
    _head(art, cx, 5 + b, 11, 9, slit=6)


def draw_sniper(art: Art, S: int, phase: int) -> None:
    """灰狙击 - charged laser.  Crouched trooper with a very long rifle."""
    cx = S // 2
    b = phase
    art.rect(cx - 7, 30, 5, 7, BASE)
    art.rect(cx + 2, 31, 5, 6, DARK)
    art.rect(cx - 8, 35, 7, 2, INK)
    art.rect(cx + 1, 35, 7, 2, INK)
    art.poly([(11, 20), (29, 20), (27, 29), (13, 29)], BASE)
    art.poly([(22, 20), (29, 20), (27, 29), (20, 29)], DARK)
    art.rect(cx - 6, 9 + b, 12, 8, BASE)
    art.rect(cx - 6, 9 + b, 2, 8, DARK)
    art.rect(cx - 5, 12 + b, 10, 2, LAMP)
    art.rect(cx - 7, 6 + b, 14, 3, DARK)
    art.rect(cx - 5, 25, 21, 2, DEEPER)
    art.rect(cx - 3, 21, 9, 4, DARK)
    art.rect(cx - 3, 21, 9, 1, LITE)
    art.rect(cx + 13, 24, 4, 4, DARK)
    art.rect(cx - 13, 24, 5, 4, DARK)
    art.line([(cx - 9, 27), (cx - 11, 34)], DARK, width=1.2)
    art.line([(cx - 5, 27), (cx - 6, 33)], DARK, width=1.2)


def draw_flamer(art: Art, S: int, phase: int) -> None:
    """灰喷火 - cone flame.  Back tank and a wide flared nozzle."""
    cx = 26
    b = phase
    art.rect(7, 14, 10, 17, DARK)
    art.disc(12, 14, 5, DARK)
    art.disc(12, 31, 5, DARK)
    art.rect(10, 18, 2, 9, SLATE)
    art.line([(15, 22), (33, 22)], DEEPER, width=2.0)   # fuel hose
    art.rect(30, 30, 6, 13, BASE)
    art.rect(29, 40, 8, 3, INK)
    art.rect(22, 30, 6, 13, DARK)
    art.rect(21, 40, 8, 3, INK)
    art.poly([(19, 18), (30, 18), (29, 34), (21, 34)], BASE)
    art.poly([(26, 18), (30, 18), (29, 34), (25, 34)], DARK)
    art.rect(20, 6 + b, 12, 10, BASE)
    art.rect(20, 6 + b, 2, 10, DARK)
    art.rect(21, 10 + b, 9, 2, LAMP)
    art.rect(21, 13 + b, 6, 3, DEEPER)
    art.poly([(29, 18), (35, 19), (44, 31), (29, 31)], DEEPER)
    art.poly([(30, 20), (34, 20.5), (41, 29), (30, 29)], DARK)
    art.rect(29, 18, 6, 1, LITE)


def draw_heavy(art: Art, S: int, phase: int) -> None:
    """灰重装 - shotgun spread.  A wall of armour with a flared shotgun."""
    cx = 28
    b = phase
    art.rect(cx - 13, 36, 11, 17, BASE)
    art.rect(cx + 3, 36, 11, 17, DARK)
    art.rect(cx - 15, 49, 15, 4, INK)
    art.rect(cx + 1, 49, 15, 4, INK)
    art.poly([(18, 19), (38, 19), (36, 40), (20, 40)], BASE)
    art.poly([(31, 19), (38, 19), (36, 40), (29, 40)], DARK)
    art.rect(cx - 7, 6 + b, 14, 12, BASE)
    art.rect(cx + 5, 6 + b, 2, 12, DARK)
    art.rect(cx - 6, 10 + b, 12, 2, LAMP)
    art.rect(cx - 6, 14 + b, 10, 3, DEEPER)
    art.rect(6, 15 + b, 16, 15, BASE)
    art.rect(20, 15 + b, 2, 15, DARK)
    art.rect(34, 15 + b, 16, 15, BASE)
    art.rect(48, 15 + b, 2, 15, DARK)
    art.rect(6, 15 + b, 16, 1, LITE)
    art.rect(34, 15 + b, 16, 1, LITE)
    halftone(art, 7, 19, 13, 9, HT, cell=3.2, radius=0.9)
    halftone(art, 35, 19, 13, 9, HT, cell=3.2, radius=0.9)
    art.poly([(19, 26), (37, 26), (43, 45), (13, 45)], DEEPER)
    art.poly([(21, 27), (35, 27), (40, 43), (16, 43)], DARK)
    art.rect(20, 30, 3, 11, DEEPER)
    art.rect(33, 30, 3, 11, DEEPER)
    art.rect(14, 43, 28, 4, BASE)
    art.rect(14, 43, 28, 1, LITE)


def draw_caster(art: Art, S: int, phase: int) -> None:
    """灰术士 - area sigil.  Robed figure under a floating grey sigil."""
    cx = S // 2
    b = phase
    art.poly([(cx - 12, 36), (cx + 12, 36), (cx + 4, 19), (cx - 4, 19)], BASE)
    art.poly([(cx + 3, 36), (cx + 12, 36), (cx + 4, 19), (cx + 1, 19)], DARK)
    art.poly([(cx - 5, 34), (cx + 5, 34), (cx + 2, 22), (cx - 2, 22)], LITE)
    art.rect(cx - 12, 34, 24, 2, DEEPER)
    art.rect(cx + 9, 14, 2, 22, DARK)
    art.disc(cx + 10, 12, 2.6, LITE)
    art.disc(cx + 10, 12, 1.1, DEEPER)
    art.poly([(cx - 8, 20), (cx + 8, 20), (cx + 5, 14), (cx - 5, 14)], DARK)
    art.disc(cx, 16, 6, BASE)
    _half(art, cx, 16, 6, DARK, "r")
    art.disc(cx, 17, 3.4, INK)
    art.rect(cx - 2, 16 + b, 4, 2, LAMP)
    sy = 7 + b
    art.poly([(cx, sy - 4), (cx + 4, sy), (cx, sy + 4), (cx - 4, sy)], LITE)
    art.poly([(cx, sy - 2), (cx + 2, sy), (cx, sy + 2), (cx - 2, sy)], DEEPER)


def draw_brood(art: Art, S: int, phase: int) -> None:
    """灰育母 - spawns mites.  A bulbous sac body crowned with egg sacs."""
    cx = 28
    b = phase
    art.rect(cx - 16, 38, 8, 14, BASE)
    art.rect(cx + 9, 38, 8, 14, DARK)
    art.rect(cx - 18, 48, 11, 5, INK)
    art.rect(cx + 8, 48, 11, 5, INK)
    art.disc(20, 14 - b, 5, LITE)
    art.disc(28, 10 - b, 6, LITE)
    art.disc(37, 14 - b, 4.5, LITE)
    for c in ((20, 14 - b), (28, 10 - b), (37, 14 - b)):
        art.disc(c[0], c[1], 2, DEEPER)
    art.disc(cx, 30 - b, 13.5, BASE)
    _half(art, cx, 30 - b, 13.5, DARK, "r")
    art.rect(cx - 8, 19 - b, 6, 2, LITE)
    halftone(art, cx - 11, 24 - b, 10, 12, HT, cell=3.4, radius=0.9)
    art.poly([(19, 34 - b), (37, 34 - b), (35, 43 - b), (21, 43 - b)], DEEPER)
    art.rect(21, 34 - b, 14, 2, DARK)
    for i in range(4):
        art.rect(21 + i * 4, 35 - b, 2, 3, LITE)
    _lamp(art, cx, 19 - b, 2.0, phase, bright=0)


def draw_stalker(art: Art, S: int, phase: int) -> None:
    """灰潜行者 - blink ambush.  A low, hunched predator with long claws."""
    cx = S // 2
    b = phase
    # digitigrade legs - thigh out, shin back, foot tucked under the body
    art.line([(cx - 3, 27), (cx - 8, 31)], BASE, width=2.2)
    art.line([(cx - 8, 31), (cx - 4, 35)], BASE, width=2.0)
    art.line([(cx + 3, 27), (cx + 8, 31)], DARK, width=2.2)
    art.line([(cx + 8, 31), (cx + 4, 35)], DARK, width=2.0)
    art.rect(cx - 6, 35, 5, 2, INK)
    art.rect(cx + 1, 35, 5, 2, INK)
    # long clawed arms
    art.line([(cx - 7, 19), (cx - 11, 26), (cx - 12, 32)], BASE, width=2.2)
    art.line([(cx + 7, 19), (cx + 11, 26), (cx + 12, 32)], DARK, width=2.2)
    for k in (-1, 0, 1):
        art.line([(cx - 12, 32), (cx - 12 + k * 2, 35)], INK, width=1.1)
        art.line([(cx + 12, 32), (cx + 12 + k * 2, 35)], INK, width=1.1)
    # hunched torso with a dorsal ridge
    art.poly([(cx - 9, 18), (cx + 9, 18), (cx + 5, 28), (cx - 5, 28)], BASE)
    art.poly([(cx + 3, 18), (cx + 9, 18), (cx + 5, 28), (cx - 1, 28)], DARK)
    art.rect(cx - 9, 18, 18, 1, LITE)
    for i in range(4):
        art.poly([(cx - 7 + i * 4, 18), (cx - 5 + i * 4, 13), (cx - 3 + i * 4, 18)],
                 DEEPER)
    # head tucked low between the shoulders
    art.rect(cx - 4, 17 + b, 8, 7, BASE)
    art.rect(cx + 2, 17 + b, 2, 7, DARK)
    art.rect(cx - 3, 20 + b, 6, 2, LAMP if phase == 0 else DEEPER)
    art.rect(cx - 4, 23 + b, 8, 1, DEEPER)
    for i in range(3):
        art.poly([(cx - 2 + i * 2, 13 + b), (cx, 16 + b), (cx + 2 + i * 2, 13 + b)],
                 DEEPER)


def draw_priest(art: Art, S: int, phase: int) -> None:
    """灰祭司 - shields allies.  Tall officiant with a mitre and a halo ring."""
    cx = S // 2
    b = phase
    art.ring(cx, 12 + b, 8.0, LITE, width=1.4)
    art.rect(cx - 9, 16, 2, 20, DARK)
    art.disc(cx - 8, 14, 2.4, LITE)
    art.disc(cx - 8, 14, 1.1, DEEPER)
    art.poly([(cx - 6, 36), (cx + 6, 36), (cx + 3, 19), (cx - 3, 19)], BASE)
    art.poly([(cx + 2, 36), (cx + 6, 36), (cx + 3, 19), (cx + 1, 19)], DARK)
    art.rect(cx - 2, 21, 4, 13, LITE)
    art.rect(cx + 5, 13, 3, 9, DARK)
    art.rect(cx + 5, 10, 3, 3, LITE)
    art.poly([(cx - 5, 13), (cx + 5, 13), (cx, 3)], BASE)
    art.poly([(cx + 1, 13), (cx + 5, 13), (cx, 3)], DARK)
    art.rect(cx - 4, 8, 8, 2, DEEPER)
    art.rect(cx - 3, 13, 6, 4, INK)
    art.rect(cx - 2, 14, 4, 2, LAMP if phase == 0 else DEEPER)


def draw_phantom(art: Art, S: int, phase: int) -> None:
    """灰幻影 - mirrored shots.  Two overlapping doubles of one faded soldier."""
    b = phase
    # the pale echo, offset to the left and clearly lighter than the solid copy
    gx = 12
    art.rect(gx - 6, 18, 12, 13, LITE)
    art.rect(gx + 4, 18, 2, 13, PAPER)
    art.rect(gx - 5, 8, 10, 9, LITE)
    art.rect(gx + 3, 8, 2, 9, PAPER)
    art.rect(gx - 4, 12, 8, 2, DEEPER)
    art.rect(gx - 6, 30, 4, 7, LITE)
    art.rect(gx + 3, 30, 2, 7, LITE)
    art.rect(gx - 7, 35, 6, 2, DEEPER)
    # the solid soldier, offset to the right
    cx = 26
    _legs(art, cx, 27, 10, gap=2, w=4)
    art.rect(cx - 10, 17 + b, 4, 10, BASE)
    art.rect(cx + 6, 17 + b, 4, 10, DARK)
    _torso(art, cx, 13 + b, 28 + b, 13)
    art.rect(cx - 4, 16 + b, 5, 2, LITE)
    _head(art, cx, 5 + b, 12, 9)
    art.rect(cx - 5, 12 + b, 4, 2, DEEPER)


def draw_leech(art: Art, S: int, phase: int) -> None:
    """灰吸色者 - drains pigment.  A ring maw full of drained violet."""
    cx = S // 2
    b = phase
    art.line([(cx - 9, 22), (cx - 13, 30), (cx - 12, 36)], DARK, width=1.6)
    art.line([(cx + 9, 22), (cx + 13, 30), (cx + 12, 36)], DARK, width=1.6)
    art.line([(cx - 6, 27), (cx - 8, 36)], DARK, width=1.4)
    art.line([(cx + 6, 27), (cx + 8, 36)], DARK, width=1.4)
    art.disc(cx, 20 + b, 10.5, BASE)
    _half(art, cx, 20 + b, 10.5, DARK, "r")
    art.rect(cx - 6, 11 + b, 5, 2, LITE)
    art.disc(cx, 20 + b, 6.4, TRIMD)
    art.ring(cx, 20 + b, 6.9, TRIM, width=1.4)
    art.disc(cx, 20 + b, 3.0, DEEPER)
    art.line([(cx, 11 + b), (cx, 6 + b)], DARK, width=1.6)
    _lamp(art, cx, 5 + b, 1.8, phase, bright=0)
    art.rect(cx - 3, 30, 2, 4, DEEPER)
    art.rect(cx + 2, 31, 2, 3, DEEPER)


def draw_warden(art: Art, S: int, phase: int) -> None:
    """灰守望者 - elite, colour shield.  Heavy warden behind a pavise shield."""
    cx = 34
    b = phase
    art.rect(cx - 13, 40, 11, 21, BASE)
    art.rect(cx + 3, 40, 11, 21, DARK)
    art.rect(cx - 15, 57, 15, 4, INK)
    art.rect(cx + 1, 57, 15, 4, INK)
    art.poly([(cx - 14, 24), (cx + 14, 24), (cx + 11, 42), (cx - 11, 42)], BASE)
    art.poly([(cx + 6, 24), (cx + 14, 24), (cx + 11, 42), (cx + 3, 42)], DARK)
    art.rect(cx - 14, 24, 28, 1, LITE)
    art.rect(cx - 5, 28, 10, 12, TRIMD)
    art.poly([(cx, 29), (cx + 4, 34), (cx, 39), (cx - 4, 34)], TRIM)
    art.rect(cx - 4, 6 + b, 16, 15, BASE)
    art.rect(cx + 10, 6 + b, 2, 15, DARK)
    art.rect(cx - 4, 6 + b, 16, 1, LITE)
    art.rect(cx - 3, 13 + b, 12, 3, LAMP)
    art.poly([(cx - 4, 9 + b), (cx - 7, 3), (cx - 9, 5), (cx - 6, 11)], DEEPER)
    art.poly([(cx + 12, 9 + b), (cx + 15, 3), (cx + 17, 5), (cx + 14, 11)], DEEPER)
    art.rect(cx - 19, 18, 20, 17, BASE)
    art.rect(cx - 1, 18, 2, 17, DARK)
    art.rect(cx - 19, 18, 20, 1, LITE)
    art.rect(cx - 19, 32, 20, 3, TRIM)
    art.rect(cx + 1, 18, 20, 17, BASE)
    art.rect(cx + 19, 18, 2, 17, DARK)
    art.rect(cx + 1, 18, 20, 1, LITE)
    art.rect(cx + 1, 32, 20, 3, TRIM)
    halftone(art, cx - 18, 21, 16, 9, HT, cell=3.4, radius=0.9)
    halftone(art, cx + 2, 21, 16, 9, HT, cell=3.4, radius=0.9)
    # pavise shield planted in front
    art.poly([(3, 58), (3, 30), (14, 16), (25, 30), (25, 58)], BASE)
    art.poly([(15, 21), (25, 30), (25, 58), (15, 58)], DARK)
    art.poly([(3, 30), (14, 16), (25, 30), (21, 32), (14, 21), (7, 32)], TRIM)
    art.poly([(14, 28), (19, 36), (14, 45), (9, 36)], TRIMD)
    art.poly([(14, 30), (17, 36), (14, 42), (11, 36)], LITE)
    art.rect(3, 55, 22, 3, TRIM)


def draw_enforcer(art: Art, S: int, phase: int) -> None:
    """灰执法者 - elite, charge and slam.  Huge fists and a burning chest."""
    cx = 32
    b = phase
    art.rect(cx - 15, 38, 12, 23, BASE)
    art.rect(cx + 4, 38, 12, 23, DARK)
    art.rect(cx - 17, 57, 16, 4, INK)
    art.rect(cx + 3, 57, 16, 4, INK)
    art.poly([(cx - 13, 22), (cx + 13, 22), (cx + 10, 42), (cx - 10, 42)], BASE)
    art.poly([(cx + 5, 22), (cx + 13, 22), (cx + 10, 42), (cx + 2, 42)], DARK)
    art.rect(cx - 13, 22, 26, 1, LITE)
    art.rect(cx - 8, 27, 16, 13, DEEPER)
    art.rect(cx - 6, 29, 12, 9, TRIMD)
    art.rect(cx - 4, 31, 8, 5, LAMP if phase == 0 else DARK)
    art.rect(cx - 4, 31, 8, 1, WHITE)
    art.rect(cx - 6, 10 + b, 12, 11, BASE)
    art.rect(cx + 4, 10 + b, 2, 11, DARK)
    art.rect(cx - 5, 14 + b, 10, 2, LAMP)
    art.rect(cx - 5, 17 + b, 8, 2, DEEPER)
    art.rect(6, 19 + b, 17, 15, BASE)
    art.rect(21, 19 + b, 2, 15, DARK)
    art.rect(41, 19 + b, 17, 15, BASE)
    art.rect(56, 19 + b, 2, 15, DARK)
    art.rect(6, 19 + b, 17, 1, LITE)
    art.rect(41, 19 + b, 17, 1, LITE)
    art.rect(6, 31 + b, 17, 3, TRIM)
    art.rect(41, 31 + b, 17, 3, TRIM)
    halftone(art, 7, 23, 14, 7, HT, cell=3.2, radius=0.9)
    halftone(art, 42, 23, 14, 7, HT, cell=3.2, radius=0.9)
    # huge fists held forward, on short heavy forearms
    art.rect(7, 30 + b, 8, 12, BASE)
    art.rect(49, 30 + b, 8, 12, DARK)
    art.rect(3, 41 + b, 18, 16, BASE)
    art.rect(19, 41 + b, 2, 16, DARK)
    art.rect(43, 41 + b, 18, 16, BASE)
    art.rect(59, 41 + b, 2, 16, DARK)
    art.rect(3, 41 + b, 18, 1, LITE)
    art.rect(43, 41 + b, 18, 1, LITE)
    for i in range(3):
        art.rect(6 + i * 5, 43 + b, 3, 7, DEEPER)
        art.rect(46 + i * 5, 43 + b, 3, 7, DEEPER)
    art.rect(17, 43 + b, 3, 6, DARK)
    art.rect(44, 43 + b, 3, 6, DARK)
    art.rect(3, 54 + b, 18, 3, TRIM)
    art.rect(43, 54 + b, 18, 3, TRIM)


def draw_herald(art: Art, S: int, phase: int) -> None:
    """灰传令官 - elite, calls reinforcements.  Cloaked herald with a war horn."""
    cx = 33
    b = phase
    art.rect(cx - 5, 34, 10, 24, DEEPER)
    art.rect(cx - 7, 55, 14, 4, INK)
    art.poly([(cx, 16), (cx + 20, 58), (cx - 20, 58)], BASE)
    art.poly([(cx + 2, 16), (cx + 20, 58), (cx + 1, 58)], DARK)
    art.poly([(cx - 6, 20), (cx + 6, 20), (cx + 8, 56), (cx - 8, 56)], LITE)
    halftone(art, cx - 16, 34, 32, 20, HT, cell=3.6, radius=0.9)
    art.rect(cx - 6, 10 + b, 12, 11, BASE)
    art.rect(cx + 4, 10 + b, 2, 11, DARK)
    art.rect(cx - 5, 14 + b, 10, 2, LAMP)
    art.rect(cx - 5, 17 + b, 8, 2, DEEPER)
    for i in range(3):
        art.poly([(cx - 6 + i * 5, 10 + b), (cx - 4 + i * 5, 4 + b),
                  (cx - 1 + i * 5, 10 + b)], TRIM)
    # war horn
    art.poly([(cx + 6, 28), (cx + 14, 10), (cx + 24, 16), (cx + 14, 32)], DEEPER)
    art.poly([(cx + 8, 27), (cx + 15, 13), (cx + 21, 17), (cx + 14, 29)], LITE)
    art.ellipse(cx + 19, 9, 8, 9, DARK)
    art.ellipse(cx + 20, 10, 6, 7, LITE)
    # banner
    art.rect(12, 16, 3, 40, DARK)
    art.rect(12, 16, 1, 40, SLATE)
    art.poly([(15, 18), (26, 20), (24, 32), (15, 30)], TRIM)
    art.poly([(15, 18), (20, 19), (19, 31), (15, 30)], TRIMD)
    art.disc(cx, 42, 2.6, LITE if phase == 0 else DEEPER)


DRAW = {
    "grunt": draw_grunt,
    "mite": draw_mite,
    "gunner": draw_gunner,
    "hound": draw_hound,
    "bomber": draw_bomber,
    "turret": draw_turret,
    "shielder": draw_shielder,
    "lobber": draw_lobber,
    "drone": draw_drone,
    "saw": draw_saw,
    "weaver": draw_weaver,
    "miner": draw_miner,
    "sniper": draw_sniper,
    "flamer": draw_flamer,
    "heavy": draw_heavy,
    "caster": draw_caster,
    "brood": draw_brood,
    "stalker": draw_stalker,
    "priest": draw_priest,
    "phantom": draw_phantom,
    "leech": draw_leech,
    "warden": draw_warden,
    "enforcer": draw_enforcer,
    "herald": draw_herald,
}


# --- pixel font (project font.bin) ----------------------------------------


class PixelFont:
    """Minimal renderer for the project's baked CNWF pixel font."""

    def __init__(self, path: Path):
        data = path.read_bytes()
        (_magic, _ver, self.cell_w, self.cell_h, _r0, count, index_off,
         data_off, self.bpg, _r1) = struct.unpack_from("<4sHHHHIIIII", data, 0)
        self.data = data
        self.data_off = data_off
        self.glyphs: dict[int, tuple[int, int]] = {}
        for i in range(count):
            cp, gi, adv, _res = struct.unpack_from("<IHBB", data, index_off + i * 8)
            self.glyphs[cp] = (gi, adv)
        self.row_bytes = (self.cell_w + 7) // 8

    def text_mask(self, text: str, scale: int = 1) -> Image.Image:
        w = self.cell_w * len(text) * scale
        h = self.cell_h * scale
        mask = Image.new("L", (max(w, 1), max(h, 1)), 0)
        px = mask.load()
        for i, ch in enumerate(text):
            entry = self.glyphs.get(ord(ch))
            if entry is None:
                continue
            gi, _adv = entry
            off = self.data_off + gi * self.bpg
            ox = i * self.cell_w
            for ry in range(self.cell_h):
                start = off + ry * self.row_bytes
                row = self.data[start:start + self.row_bytes]
                if not row:
                    break
                for rx in range(self.cell_w):
                    if row[rx >> 3] & (1 << (7 - (rx & 7))):
                        for sy in range(scale):
                            for sx in range(scale):
                                px[ox + rx * scale + sx, ry * scale + sy] = 255
        return mask


# --- roster ----------------------------------------------------------------


def load_roster() -> list[dict]:
    data = json.loads(ROSTER_PATH.read_text(encoding="utf-8"))
    return data["enemies"]


def build_enemy(key: str, size: int) -> list[Sprite]:
    draw = DRAW[key]
    frames = []
    for phase in (0, 1):
        art = Art(size, size)
        draw(art, size, phase)
        frames.append(Sprite(f"enemy_{key}_{phase}", art.pixels(), size // 2, size - 1))
    return frames


# --- contact sheet ---------------------------------------------------------


def build_sheet(entries: list[dict], font: PixelFont | None) -> Image.Image:
    """Grid of every enemy: frame 0 and 1 at 1x, frame 0 at 3x, with names."""
    cols = 4
    block_w = 200
    pad = 10
    rows: list[list[dict]] = [entries[i:i + cols] for i in range(0, len(entries), cols)]
    row_h = []
    for row in rows:
        biggest = max(e["size"] for e in row)
        row_h.append(78 + biggest * 3 + 6 + 16)
    width = pad * 2 + cols * block_w
    height = pad * 2 + sum(row_h)
    sheet = Image.new("RGB", (width, height), NIGHT)

    y = pad
    for row, rh in zip(rows, row_h):
        for col, entry in enumerate(row):
            bx = pad + col * block_w
            size = entry["size"]
            strip_w = size * 2 + 6
            sx = bx + (block_w - strip_w) // 2
            for i in range(2):
                img = Image.fromarray(entry["frames"][i])
                sheet.paste(img, (sx + i * (size + 6), y + 4))
            zoom = Image.fromarray(entry["frames"][0]).resize(
                (size * 3, size * 3), Image.NEAREST)
            sheet.paste(zoom, (bx + (block_w - size * 3) // 2, y + 78))
            if font is not None:
                # the baked font is ASCII only, so the CJK name and role live
                # in the legend file next to this sheet
                label = f"{entry['key']} {entry['size']}px"
                mask = font.text_mask(label, 1)
                sheet.paste(PAPER, (bx + 4, y + rh - 14), mask)
        y += rh
    return sheet


def write_legend(entries: list[dict], path: Path) -> None:
    lines = [
        "ChromaNightwalk - enemy sprite contact sheet",
        "",
        f"{'key':<10} {'size':>4}  {'name':<10} role",
        "-" * 70,
    ]
    for e in entries:
        lines.append(f"{e['key']:<10} {e['size']:>4}  {e['name']:<10} {e['role']}")
    lines.append("")
    lines.append("Sprites: art/gen/sprites/enemy_<key>_0.png / enemy_<key>_1.png")
    lines.append("Each sprite is two idle frames: same silhouette, 1px bob / blink.")
    lines.append("Transparent pixels are exactly RGB(0,0,0); darkest colour is INK(16,12,28).")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


# --- validation ------------------------------------------------------------


def validate(entries: list[dict]) -> list[str]:
    """Check size, RGB, transparent key, no pure black, and edge margin."""
    problems: list[str] = []
    for e in entries:
        size = e["size"]
        for i, px in enumerate(e["frames"]):
            if px.shape != (size, size, 3):
                problems.append(f"{e['key']}_{i}: shape {px.shape} != ({size},{size},3)")
                continue
            opaque = px.sum(axis=2) > 0
            if (px[opaque] == 0).any():
                problems.append(f"{e['key']}_{i}: pure black in opaque pixels")
            transparent = px[~opaque]
            if transparent.size and not (transparent == 0).all():
                problems.append(f"{e['key']}_{i}: transparent pixels are not exactly (0,0,0)")
            ys, xs = np.nonzero(opaque)
            if len(xs) == 0:
                problems.append(f"{e['key']}_{i}: empty sprite")
                continue
            # the 1px sticker outline is part of the opaque area, so a margin
            # of one transparent pixel means the outline sits on column 0
            margin = min(xs.min(), ys.min(), size - 1 - xs.max(), size - 1 - ys.max())
            e["margin"] = int(margin) if "margin" not in e else min(e["margin"], int(margin))
            if margin < 1:
                problems.append(
                    f"{e['key']}_{i}: touches edge (bbox x {xs.min()}..{xs.max()}, "
                    f"y {ys.min()}..{ys.max()})")
        f0, f1 = e["frames"]
        if f0.shape == f1.shape:
            diff = int((f0.astype(np.int32) != f1.astype(np.int32)).any(axis=2).sum())
            if diff < 3:
                problems.append(f"{e['key']}: frames are nearly identical ({diff} px)")
            # registration: the planted bottom edge must not move between frames
            bottom = []
            for px in (f0, f1):
                rows = np.nonzero((px.sum(axis=2) > 0).any(axis=1))[0]
                bottom.append(int(rows.max()) if len(rows) else -1)
            if bottom[0] != bottom[1]:
                problems.append(
                    f"{e['key']}: bottom edge moves between frames ({bottom[0]} vs {bottom[1]})")
    return problems


# --- main ------------------------------------------------------------------


def main() -> int:
    roster = load_roster()
    SPRITE_DIR.mkdir(parents=True, exist_ok=True)
    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    ZOOM_DIR.mkdir(parents=True, exist_ok=True)

    entries = []
    problems: list[str] = []
    for item in roster:
        key = item["key"]
        size = int(item["size"])
        if key not in DRAW:
            raise SystemExit(f"no drawing routine for enemy '{key}'")
        frames = build_enemy(key, size)
        for i, frame in enumerate(frames):
            path = SPRITE_DIR / f"enemy_{key}_{i}.png"
            Image.fromarray(frame.pixels).save(path)
            with Image.open(path) as saved:
                if saved.mode != "RGB":
                    problems.append(f"{path.name}: saved as {saved.mode}, expected RGB")
                if saved.size != (size, size):
                    problems.append(f"{path.name}: saved as {saved.size}, expected {(size, size)}")
            Image.fromarray(frame.pixels).resize((size * 4, size * 4), Image.NEAREST).save(
                ZOOM_DIR / f"enemy_{key}_{i}_4x.png")
        entries.append({"key": key, "name": item["name"], "role": item["role"],
                        "size": size, "frames": [f.pixels for f in frames]})

    font = None
    if FONT_PATH.exists():
        try:
            font = PixelFont(FONT_PATH)
        except Exception as exc:  # pragma: no cover - defensive
            print(f"font: could not load {FONT_PATH.name}: {exc}")

    sheet = build_sheet(entries, font)
    sheet.save(BUILD_DIR / "enemies_sheet.png")
    write_legend(entries, BUILD_DIR / "enemies_sheet.txt")

    problems = validate(entries)
    tight = [f"{e['key']}({e['margin']}px)" for e in entries if e["margin"] < 2]
    print(f"enemies: {len(entries)} enemies, {len(entries) * 2} sprites -> {SPRITE_DIR}")
    print(f"sheet: {BUILD_DIR / 'enemies_sheet.png'} ({sheet.width}x{sheet.height})")
    print(f"margins: 1px transparent border on {len(tight)} sprites {', '.join(tight)}"
          if tight else "margins: 2px+ transparent border on every sprite")
    if problems:
        print("VALIDATION PROBLEMS:")
        for p in problems:
            print("  -", p)
    else:
        print("validation: ok (size, RGB, transparent key, no pure black, margins)")
    return 1 if problems else 0


if __name__ == "__main__":
    raise SystemExit(main())
