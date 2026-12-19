r"""Procedural world props for ChromaNightwalk (極彩夜行).

Every prop is drawn on a transparent background (transparency is exactly
RGB(0,0,0); the darkest colour used in the art is INK) with hard ink outlines,
flat cel shading and the house palette.

Objects that stand on the floor get a hard-edged contact shadow so they sit
on the dark district tiles (see build/art/tiles_room_d1.png) instead of
floating.  Structures stay in the STEEL / ASH / SLATE greys; colour is spent
where it has to be read at a glance - the shop awning, the glowing screens,
the rift and the pickups.

Sizes (engine facing):
    crate 24x24   barrel 24x24   terminal 24x32  chest_closed 32x32
    chest_open 32x32  shop 48x48  rift0/rift1 48x48  door_closed 24x24
    door_open 24x24  door_boss 24x24  rest 32x32  event 32x40  exit 48x48
    pick_pigment / pick_heal / pick_chip / pick_weapon / pick_key  16x16

Every drawing is kept two pixels inside its canvas so the 1 px sticker outline
that Art.pixels() adds always has room and never gets clipped.

Run from the project root:

    python tools\art\props.py

Outputs: art/gen/props/*.png
         build/art/props_sheet.png (+ props_sheet_1x.png, props_sheet_4x.png)
         build/art/props_sheet.txt
"""

from __future__ import annotations

import math
import random
import sys
import zlib
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from artlib import (ASH, CYAN, GREEN, INK, MAGENTA, NIGHT, PAPER, PURPLE, SLATE,
                    STEEL, VIOLET, WHITE, YELLOW, Art, Sprite, mix, shade)

ROOT = Path(__file__).resolve().parent.parent.parent
OUT_DIR = ROOT / "art" / "gen" / "props"
BUILD_DIR = ROOT / "build" / "art"
TILE_DIR = ROOT / "art" / "gen" / "tiles"

# --- the prop palette -------------------------------------------------------

METAL = STEEL                    # structural grey
METAL_D = shade(STEEL, 0.62)     # side faces / shadow
METAL_L = ASH                    # top faces / highlights
DEEP = shade(STEEL, 0.40)        # dark interior
SHADOW = mix(INK, NIGHT, 0.40)   # contact shadow on the floor


# --- helpers ----------------------------------------------------------------


def _seeded(*parts) -> random.Random:
    """Deterministic RNG (hash() is randomised per process, so use crc32)."""
    key = "|".join(str(p) for p in parts).encode("utf-8")
    return random.Random(zlib.crc32(key))


def _shadow(art: Art, cx: float, cy: float, rx: float, ry: float) -> None:
    """Hard-edged contact shadow so a prop sits on the floor."""
    art.ellipse(cx - rx, cy - ry, rx * 2, ry * 2, SHADOW)


def _box(art: Art, x: float, y: float, w: float, h: float, d: float,
         top=METAL_L, front=METAL, side=METAL_D) -> None:
    """Oblique three-quarter box: front face (x, y+d)-(x+w, y+h)."""
    art.poly([(x, y + d), (x + d, y), (x + w + d, y), (x + w, y + d)], top)
    art.poly([(x + w, y + d), (x + w + d, y), (x + w + d, y + h - d),
              (x + w, y + h)], side)
    art.rect(x, y + d, w, h - d, front)


def _rivets(art: Art, color, positions, size: int = 2) -> None:
    for px, py in positions:
        art.rect(px, py, size, size, color)


# ============================================================================
#  world props
# ============================================================================


def draw_crate(art: Art, S: int) -> None:
    """A steel cargo crate with plank seams and a violet stencil."""
    _shadow(art, 12, 19, 9, 2)
    _box(art, 3, 3, 14, 16, 3, top=METAL_L, front=METAL, side=METAL_D)
    # plank seams on the front face
    art.rect(3, 9, 14, 1, DEEP)
    art.rect(3, 13, 14, 1, DEEP)
    art.rect(3, 10, 14, 1, METAL_L)
    art.rect(3, 14, 14, 1, METAL_L)
    # corner posts
    art.rect(3, 6, 2, 13, METAL_D)
    art.rect(15, 6, 2, 13, METAL_D)
    # top face detail
    art.rect(6, 4, 8, 1, METAL)
    # stencil
    art.rect(7, 10, 7, 3, VIOLET)
    art.rect(8, 11, 5, 1, mix(VIOLET, PAPER, 0.30))
    # bottom lip
    art.rect(3, 18, 14, 1, DEEP)


def draw_barrel(art: Art, S: int) -> None:
    """A ribbed steel drum with a hazard stencil."""
    _shadow(art, 12, 19, 9, 2)
    art.ellipse(5, 14, 14, 6, METAL_D)      # rounded base
    art.rect(5, 5, 14, 12, METAL)           # body
    art.rect(14, 5, 5, 12, METAL_D)         # right-hand shadow
    art.ellipse(5, 2, 14, 6, METAL_L)       # top rim
    art.ellipse(8, 3, 8, 4, mix(METAL_L, WHITE, 0.35))
    # hoops
    art.rect(5, 8, 14, 2, METAL_D)
    art.rect(5, 8, 14, 1, METAL_L)
    art.rect(5, 13, 14, 2, METAL_D)
    art.rect(5, 13, 14, 1, METAL_L)
    # hazard stencil
    art.poly([(9, 18), (12, 12), (15, 18)], YELLOW)
    art.poly([(10.5, 18), (12, 15), (13.5, 18)], mix(YELLOW, INK, 0.45))


def draw_terminal(art: Art, S: int) -> None:
    """A small console with a cyan screen."""
    _shadow(art, 12, 27, 9, 2)
    _box(art, 4, 21, 12, 7, 3, top=METAL_L, front=METAL, side=METAL_D)
    art.rect(9, 12, 6, 10, METAL)            # post
    art.rect(13, 12, 2, 10, METAL_D)
    # angled screen housing
    art.poly([(3, 3), (20, 3), (20, 12), (3, 12)], DEEP)
    art.poly([(4, 4), (19, 4), (19, 11), (4, 11)], CYAN)
    art.rect(4, 4, 15, 2, mix(CYAN, WHITE, 0.55))
    art.rect(4, 9, 15, 2, mix(CYAN, INK, 0.45))
    art.rect(6, 6, 5, 1, mix(CYAN, WHITE, 0.30))
    # bezel rivets
    _rivets(art, METAL_L, [(3, 3), (18, 3)])
    # keypad
    art.rect(7, 19, 10, 6, DEEP)
    for r in range(2):
        for c in range(3):
            art.rect(8 + c * 3, 20 + r * 3, 2, 2, METAL_L)


def draw_chest_closed(art: Art, S: int) -> None:
    """A pigment canister crate, locked."""
    _shadow(art, 16, 27, 12, 2)
    # the crate the canister is bolted into
    _box(art, 2, 19, 23, 8, 4, top=METAL_L, front=METAL, side=METAL_D)
    art.rect(2, 26, 23, 1, DEEP)
    # the canister standing in the crate
    art.rect(9, 5, 13, 13, METAL)
    art.rect(17, 5, 5, 13, METAL_D)
    art.rect(9, 8, 13, 2, METAL_D)
    art.rect(9, 8, 13, 1, METAL_L)
    art.ellipse(9, 2, 13, 6, METAL_L)
    art.ellipse(11, 3, 9, 4, mix(METAL_L, WHITE, 0.40))
    # label plate
    art.rect(10, 11, 10, 4, VIOLET)
    art.rect(11, 12, 8, 1, mix(VIOLET, PAPER, 0.30))
    # the padlock on the crate front
    art.rect(11, 20, 10, 7, DEEP)
    art.rect(11, 20, 10, 1, METAL_D)
    art.rect(11, 20, 2, 7, METAL_D)
    art.rect(19, 20, 2, 7, METAL_D)
    art.arc(12, 14, 8, 8, 180, 360, METAL_L, 2)
    art.disc(16, 22, 2.0, INK)


def draw_chest_open(art: Art, S: int) -> None:
    """The same canister crate, opened and glowing."""
    _shadow(art, 16, 27, 12, 2)
    _box(art, 2, 19, 23, 8, 4, top=METAL_L, front=METAL, side=METAL_D)
    art.rect(2, 26, 23, 1, DEEP)
    # the lid, thrown back
    art.ellipse(7, 2, 14, 6, METAL_L)
    art.ellipse(9, 3, 10, 4, mix(METAL_L, WHITE, 0.40))
    # the open canister
    art.rect(9, 9, 13, 9, METAL)
    art.rect(17, 9, 5, 9, METAL_D)
    art.rect(9, 11, 13, 2, METAL_D)
    art.rect(9, 11, 13, 1, METAL_L)
    # the glowing pigment inside
    art.ellipse(9, 5, 13, 7, DEEP)
    art.ellipse(10, 6, 11, 5, YELLOW)
    art.ellipse(12, 7, 7, 3, mix(YELLOW, WHITE, 0.70))
    # rays
    art.rect(15, 3, 2, 4, mix(YELLOW, PAPER, 0.40))
    art.poly([(10, 6), (12, 2), (14, 6)], mix(YELLOW, WHITE, 0.40))
    # the padlock, hanging open
    art.rect(3, 15, 6, 5, DEEP)
    art.rect(3, 15, 6, 1, METAL_D)
    art.arc(4, 11, 5, 6, 200, 340, METAL_L, 2)


def draw_shop(art: Art, S: int) -> None:
    """A street stall with a striped awning."""
    _shadow(art, 24, 40, 19, 3)
    # counter
    _box(art, 6, 25, 30, 14, 4, top=METAL_L, front=METAL, side=METAL_D)
    art.rect(6, 31, 30, 1, METAL_D)
    for cx in range(10, 36, 8):
        art.rect(cx, 33, 4, 5, METAL_D)
    # dark stall interior
    art.rect(7, 13, 29, 13, DEEP)
    # wares on the counter
    art.rect(10, 21, 6, 5, CYAN)
    art.rect(10, 21, 6, 1, mix(CYAN, WHITE, 0.5))
    art.rect(20, 20, 5, 6, YELLOW)
    art.rect(20, 20, 5, 1, mix(YELLOW, WHITE, 0.5))
    art.rect(28, 22, 4, 4, MAGENTA)
    # posts
    art.rect(6, 11, 4, 14, METAL_D)
    art.rect(35, 11, 4, 14, METAL_D)
    # --- the striped awning ---
    for x in range(3, 45):
        if 10 <= x <= 38:
            top = 4.0
        elif x < 10:
            top = 4.0 + (10 - x) * 1.4
        else:
            top = 4.0 + (x - 38) * 1.4
        top = min(top, 14.0)
        tone = MAGENTA if ((x - 2) // 4) % 2 == 0 else PAPER
        art.rect(x, top, 1, 16 - top, tone)
    # scalloped valance
    for i in range(8):
        x = 7 + i * 5
        tone = MAGENTA if i % 2 == 0 else PAPER
        art.disc(x, 16, 2.5, tone)
    art.rect(3, 14, 40, 1, DEEP)


def _rift(art: Art, S: int, frame: int) -> None:
    """A swirling tear in the air - two frames."""
    _shadow(art, 24, 38, 14, 3.5)
    rng = _seeded("rift", frame)
    base = frame * 2.1

    # outer jagged tear
    pts = []
    for i in range(16):
        a = 2 * math.pi * i / 16
        r = 14 + rng.uniform(-2.0, 2.0)
        pts.append((24 + r * 0.80 * math.cos(a), 21 + r * 1.05 * math.sin(a)))
    art.poly(pts, VIOLET)
    # inner tear
    art.poly([(24 + (p[0] - 24) * 0.74, 21 + (p[1] - 21) * 0.74) for p in pts], DEEP)
    # the swirl
    for t in np.linspace(0.0, 1.0, 46):
        rr = 11.0 * (1.0 - 0.86 * t)
        a = base + t * 5.2
        px = 24 + rr * 0.80 * math.cos(a)
        py = 21 + rr * 1.05 * math.sin(a)
        rad = 2.4 * (1.0 - 0.7 * t)
        tone = PAPER if t < 0.55 else mix(ASH, VIOLET, 0.35)
        art.disc(px, py, rad, tone)
    # bright eye of the tear
    art.disc(24, 21, 3.4, PAPER)
    art.disc(24, 21, 1.6, WHITE)
    # drifting motes
    for i in range(10):
        a = base * 0.7 + i * 0.9
        rr = 16 + (i % 3) * 1.5
        art.disc(24 + rr * 0.85 * math.cos(a), 21 + rr * 0.95 * math.sin(a),
                 1.0, mix(PAPER, VIOLET, 0.45))


def draw_rift0(art: Art, S: int) -> None:
    _rift(art, S, 0)


def draw_rift1(art: Art, S: int) -> None:
    _rift(art, S, 1)


def draw_door_closed(art: Art, S: int) -> None:
    """A heavy sliding door, shut."""
    _shadow(art, 12, 19, 9, 2)
    art.rect(2, 2, 20, 19, DEEP)             # frame
    art.rect(3, 3, 17, 17, METAL)             # door slab
    art.rect(16, 3, 4, 17, METAL_D)           # right shadow
    art.rect(3, 3, 13, 1, METAL_L)
    art.rect(3, 5, 17, 3, METAL_D)            # lintel band
    art.rect(3, 5, 17, 1, METAL_L)
    art.rect(10, 9, 1, 11, DEEP)              # centre seam
    art.rect(12, 12, 4, 2, METAL_D)           # handle
    _rivets(art, METAL_L, [(4, 3), (16, 3), (4, 18), (16, 18)])
    art.rect(2, 20, 20, 2, DEEP)


def draw_door_open(art: Art, S: int) -> None:
    """The same door, swung open on a dark passage."""
    _shadow(art, 12, 19, 9, 2)
    art.rect(2, 2, 20, 19, DEEP)
    art.rect(3, 3, 11, 17, INK)               # the passage
    art.rect(4, 6, 9, 1, mix(DEEP, SLATE, 0.5))
    art.rect(4, 11, 9, 1, mix(DEEP, SLATE, 0.5))
    # the open leaf, seen edge on
    art.poly([(15, 3), (20, 3), (20, 20), (15, 20)], METAL)
    art.poly([(18, 3), (20, 3), (20, 20), (18, 20)], METAL_D)
    art.rect(15, 3, 1, 17, METAL_L)
    art.rect(16, 11, 3, 2, DEEP)
    art.rect(2, 20, 20, 2, DEEP)


def draw_door_boss(art: Art, S: int) -> None:
    """A heavier boss door with a skull mark."""
    _shadow(art, 12, 19, 9, 2)
    art.rect(2, 2, 20, 19, DEEP)
    art.rect(3, 3, 18, 18, METAL_D)
    art.rect(3, 3, 15, 18, METAL)
    art.rect(3, 3, 15, 1, METAL_L)
    art.rect(3, 5, 18, 2, VIOLET)
    _rivets(art, METAL_L, [(4, 3), (18, 3), (4, 19), (18, 19)])
    # skull mark
    art.disc(11, 10, 4.4, PAPER)
    art.rect(8, 12, 7, 3, PAPER)
    art.disc(9, 9, 1.5, INK)
    art.disc(13, 9, 1.5, INK)
    art.poly([(10, 11), (12, 11), (11, 13)], INK)
    art.rect(9, 14, 1, 2, INK)
    art.rect(12, 14, 1, 2, INK)
    art.rect(2, 20, 20, 2, DEEP)


def draw_rest(art: Art, S: int) -> None:
    """A bench with a lantern on a post."""
    _shadow(art, 15, 27, 12, 2)
    # bench
    art.rect(3, 17, 20, 4, METAL)
    art.rect(3, 17, 20, 1, METAL_L)
    art.rect(3, 20, 20, 1, METAL_D)
    art.rect(4, 21, 4, 6, METAL_D)
    art.rect(18, 21, 4, 6, METAL_D)
    art.rect(3, 26, 5, 1, DEEP)
    art.rect(18, 26, 5, 1, DEEP)
    # lantern post and bracket
    art.rect(25, 12, 3, 15, METAL_D)
    art.rect(25, 12, 1, 15, METAL_L)
    art.rect(22, 11, 6, 2, METAL_D)
    art.rect(22, 26, 7, 1, DEEP)
    # the glow pool behind the lantern
    art.poly([(25, 2), (29, 8), (25, 15), (21, 8)], mix(SLATE, YELLOW, 0.28))
    # the lantern
    art.poly([(21, 6), (29, 6), (27, 3), (23, 3)], METAL_D)
    art.rect(22, 6, 7, 8, DEEP)
    art.rect(23, 7, 5, 6, YELLOW)
    art.rect(24, 8, 3, 4, mix(YELLOW, WHITE, 0.60))
    art.rect(22, 14, 7, 2, METAL_D)


def draw_event(art: Art, S: int) -> None:
    """A strange vending machine / fortune terminal."""
    _shadow(art, 15, 33, 12, 3)
    # antenna
    art.rect(14, 3, 2, 5, METAL_D)
    art.disc(15, 4, 2.0, VIOLET)
    _box(art, 3, 7, 21, 27, 4, top=METAL_L, front=METAL, side=METAL_D)
    # screen
    art.rect(6, 14, 16, 13, DEEP)
    art.rect(7, 15, 14, 11, VIOLET)
    art.disc(14, 20, 4.4, PAPER)
    art.disc(14, 20, 2.1, INK)
    art.rect(8, 16, 12, 1, mix(VIOLET, PAPER, 0.35))
    # keypad
    art.rect(7, 28, 14, 4, DEEP)
    for c in range(4):
        art.rect(8 + c * 3, 29, 2, 2, METAL_L)
    # dispensing slot
    art.rect(7, 32, 14, 3, INK)
    art.rect(7, 32, 14, 1, METAL_D)
    # trim
    art.rect(6, 12, 16, 1, VIOLET)


def draw_exit(art: Art, S: int) -> None:
    """A glowing floor hatch / portal ring."""
    _shadow(art, 24, 32, 18, 6)
    # outer ring
    art.ellipse(6, 13, 36, 22, CYAN)
    art.ellipse(9, 15, 30, 18, mix(CYAN, SLATE, 0.45))
    art.ellipse(11, 16, 26, 16, INK)
    art.ellipse(13, 17, 22, 14, mix(CYAN, INK, 0.55))
    art.ellipse(16, 19, 16, 10, mix(CYAN, WHITE, 0.35))
    # hatch bars across the ring
    for gx in range(12, 37, 6):
        art.rect(gx, 16, 3, 16, mix(CYAN, SLATE, 0.30))
    # the bright middle
    art.ellipse(18, 21, 12, 6, WHITE)
    # inner bright ring
    art.ellipse(12, 17, 24, 14, None, outline=mix(CYAN, WHITE, 0.40), width=1)
    # rim highlight
    art.ellipse(6, 13, 36, 22, None, outline=mix(CYAN, WHITE, 0.55), width=1)


def draw_pick_pigment(art: Art, S: int) -> None:
    """A small jar of yellow pigment."""
    _shadow(art, 8, 12, 5, 1.5)
    art.rect(3, 6, 10, 8, DEEP)
    art.rect(4, 7, 8, 6, YELLOW)
    art.rect(5, 8, 3, 4, mix(YELLOW, WHITE, 0.60))
    art.rect(4, 12, 8, 1, mix(YELLOW, INK, 0.35))
    art.rect(3, 3, 10, 3, METAL)
    art.rect(3, 3, 10, 1, METAL_L)
    art.rect(6, 2, 4, 1, METAL_D)


def draw_pick_heal(art: Art, S: int) -> None:
    """A green healing capsule."""
    _shadow(art, 8, 12, 5, 1.5)
    art.ellipse(2, 4, 12, 8, GREEN)
    art.ellipse(4, 5, 5, 3, mix(GREEN, WHITE, 0.55))
    art.rect(7, 5, 2, 6, mix(GREEN, WHITE, 0.80))
    art.rect(5, 7, 6, 2, mix(GREEN, WHITE, 0.80))
    art.rect(3, 11, 10, 1, mix(GREEN, INK, 0.40))


def draw_pick_chip(art: Art, S: int) -> None:
    """A purple plug-in chip."""
    _shadow(art, 8, 12, 5, 1.5)
    art.rect(3, 2, 10, 9, PURPLE)
    art.rect(3, 2, 10, 1, mix(PURPLE, WHITE, 0.45))
    art.rect(5, 4, 6, 5, shade(PURPLE, 0.62))
    art.rect(6, 5, 4, 3, mix(PURPLE, INK, 0.35))
    art.rect(3, 8, 10, 1, shade(PURPLE, 0.70))
    for c in range(4):
        art.rect(4 + c * 2, 11, 1, 3, ASH)


def draw_pick_weapon(art: Art, S: int) -> None:
    """A cyan weapon case."""
    _shadow(art, 8, 12, 5, 1.5)
    art.rect(6, 2, 4, 3, METAL_D)
    art.rect(2, 5, 12, 8, CYAN)
    art.rect(2, 5, 12, 1, mix(CYAN, WHITE, 0.55))
    art.rect(2, 11, 12, 2, mix(CYAN, INK, 0.45))
    art.rect(7, 6, 2, 4, DEEP)
    art.rect(3, 12, 10, 1, DEEP)


def draw_pick_key(art: Art, S: int) -> None:
    """A metal key."""
    _shadow(art, 8, 12, 5, 1.5)
    art.disc(6, 5, 3.0, ASH)
    art.disc(6, 5, 1.4, INK)
    art.disc(5, 4, 1.0, mix(ASH, WHITE, 0.6))
    art.poly([(8, 7), (10, 7), (13, 10), (11, 12)], ASH)
    art.poly([(10, 8), (13, 11), (12, 12), (9, 9)], mix(ASH, METAL_D, 0.5))
    art.rect(10, 10, 2, 3, ASH)
    art.rect(11, 9, 2, 2, ASH)


# ============================================================================
#  roster
# ============================================================================

PROPS: list[tuple[str, int, int, object]] = [
    ("crate", 24, 24, draw_crate),
    ("barrel", 24, 24, draw_barrel),
    ("terminal", 24, 32, draw_terminal),
    ("chest_closed", 32, 32, draw_chest_closed),
    ("chest_open", 32, 32, draw_chest_open),
    ("shop", 48, 48, draw_shop),
    ("rift0", 48, 48, draw_rift0),
    ("rift1", 48, 48, draw_rift1),
    ("door_closed", 24, 24, draw_door_closed),
    ("door_open", 24, 24, draw_door_open),
    ("door_boss", 24, 24, draw_door_boss),
    ("rest", 32, 32, draw_rest),
    ("event", 32, 40, draw_event),
    ("exit", 48, 48, draw_exit),
    ("pick_pigment", 16, 16, draw_pick_pigment),
    ("pick_heal", 16, 16, draw_pick_heal),
    ("pick_chip", 16, 16, draw_pick_chip),
    ("pick_weapon", 16, 16, draw_pick_weapon),
    ("pick_key", 16, 16, draw_pick_key),
]


def build_prop(name: str, w: int, h: int) -> Sprite:
    art = Art(w, h)
    for entry in PROPS:
        if entry[0] == name:
            entry[3](art, w)
            break
    else:
        raise SystemExit(f"no drawing routine for prop '{name}'")
    return Sprite(f"prop_{name}", art.pixels(), w // 2, h - 1)


# ---------------------------------------------------------------- validation


def validate(props: list[Sprite]) -> list[str]:
    """Size, RGB, transparent key, no pure black, edge margin."""
    problems: list[str] = []
    for s in props:
        px = s.pixels
        if px.shape != (s.height, s.width, 3):
            problems.append(f"{s.name}: shape {px.shape}")
            continue
        opaque = px.sum(axis=2) > 0
        black = px[opaque]
        if len(black) and (black == 0).all(axis=1).any():
            problems.append(f"{s.name}: pure black in opaque pixels")
        transparent = px[~opaque]
        if transparent.size and not (transparent == 0).all():
            problems.append(f"{s.name}: transparent pixels are not exactly (0,0,0)")
        ys, xs = np.nonzero(opaque)
        if len(xs) == 0:
            problems.append(f"{s.name}: empty sprite")
            continue
        margin = int(min(xs.min(), ys.min(), s.width - 1 - xs.max(), s.height - 1 - ys.max()))
        if margin < 1:
            problems.append(f"{s.name}: touches the edge (bbox x {xs.min()}..{xs.max()}, "
                            f"y {ys.min()}..{ys.max()})")
    return problems


# ------------------------------------------------------------- contact sheet


def _font(size: int):
    for name in ("consola.ttf", "arial.ttf", "segoeui.ttf"):
        try:
            return ImageFont.truetype(f"C:/Windows/Fonts/{name}", size)
        except OSError:
            continue
    return ImageFont.load_default()


def floor_background(w: int, h: int) -> Image.Image:
    """A dark tiled floor, so the props can be judged in place."""
    bg = Image.new("RGB", (w, h), NIGHT)
    floors = []
    for i in range(4):
        path = TILE_DIR / f"tile_d1_floor{i}.png"
        if path.exists():
            with Image.open(path) as img:
                floors.append(img.convert("RGB"))
    if not floors:
        return bg
    tw, th = floors[0].size
    rng = _seeded("props_bg", w, h)
    for ty in range(0, h + th, th):
        for tx in range(0, w + tw, tw):
            bg.paste(floors[rng.randrange(len(floors))], (tx, ty))
    return bg


def build_sheet(props: list[Sprite], zoom: int) -> Image.Image:
    """Every prop on a dark tiled floor: zoom=1 actual size, zoom=4 nearest."""
    cols = 5
    pad = 6
    label_h = 14
    cell_w = max(48 * zoom + pad * 2, 96)
    cell_h = 48 * zoom + pad * 2
    rows = (len(props) + cols - 1) // cols
    width = cols * cell_w
    height = rows * (cell_h + label_h)
    sheet = floor_background(width, height)
    draw = ImageDraw.Draw(sheet)
    f_small = _font(11 if zoom != 1 else 9)

    for i, s in enumerate(props):
        cx = (i % cols) * cell_w
        cy = (i // cols) * (cell_h + label_h)
        alpha = Image.fromarray((s.pixels.sum(axis=2) > 0).astype(np.uint8) * 255)
        img = Image.fromarray(s.pixels).convert("RGBA")
        if zoom != 1:
            img = img.resize((s.width * zoom, s.height * zoom), Image.NEAREST)
            alpha = alpha.resize((s.width * zoom, s.height * zoom), Image.NEAREST)
        img.putalpha(alpha)
        px = cx + (cell_w - s.width * zoom) // 2
        py = cy + (cell_h - s.height * zoom) // 2
        sheet.paste(img, (px, py), img)
        draw.rectangle([cx + 1, cy + 1, cx + cell_w - 2, cy + cell_h - 2],
                       outline=(40, 34, 62))
        draw.text((cx + 3, cy + cell_h + 2),
                  f"{s.name.replace('prop_', '')} {s.width}x{s.height}",
                  font=f_small, fill=(196, 200, 210))
    return sheet


def build_combined(props: list[Sprite]) -> Image.Image:
    top = build_sheet(props, 1)
    bottom = build_sheet(props, 4)
    head = 26
    width = max(top.width, bottom.width)
    out = floor_background(width, head + top.height + bottom.height)
    draw = ImageDraw.Draw(out)
    draw.rectangle([0, 0, width, head], fill=NIGHT)
    draw.text((8, 5), "CHROMA NIGHTWALK - WORLD PROPS  (top: actual size, "
                       "bottom: 4x nearest, on district 1 floor)",
              font=_font(15), fill=(236, 232, 220))
    out.paste(top, (0, head))
    out.paste(bottom, (0, head + top.height))
    return out


def write_legend(props: list[Sprite], path: Path) -> None:
    lines = [
        "ChromaNightwalk - world prop contact sheet",
        "",
        f"{'name':<16} {'size':>8}",
        "-" * 40,
    ]
    for s in props:
        lines.append(f"{s.name:<16} {s.width:>4}x{s.height:<4}")
    lines += [
        "",
        "Sprites: art/gen/props/<name>.png",
        "Transparent pixels are exactly RGB(0,0,0); darkest colour is INK(16,12,28).",
        "Props are drawn three-quarter top-down with the base at the bottom edge.",
    ]
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


# ------------------------------------------------------------------- main


def main() -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    BUILD_DIR.mkdir(parents=True, exist_ok=True)

    props: list[Sprite] = []
    problems: list[str] = []
    for name, w, h, _fn in PROPS:
        sprite = build_prop(name, w, h)
        path = OUT_DIR / f"{name}.png"
        Image.fromarray(sprite.pixels).save(path)
        with Image.open(path) as saved:
            if saved.mode != "RGB":
                problems.append(f"{path.name}: saved as {saved.mode}, expected RGB")
            if saved.size != (w, h):
                problems.append(f"{path.name}: saved as {saved.size}, expected {(w, h)}")
        props.append(sprite)

    build_sheet(props, 1).save(BUILD_DIR / "props_sheet_1x.png")
    build_sheet(props, 4).save(BUILD_DIR / "props_sheet_4x.png")
    build_combined(props).save(BUILD_DIR / "props_sheet.png")
    write_legend(props, BUILD_DIR / "props_sheet.txt")

    problems = validate(props)
    print(f"props: {len(props)} props -> {OUT_DIR}")
    print(f"sheet: {BUILD_DIR / 'props_sheet.png'}")
    if problems:
        print("VALIDATION PROBLEMS:")
        for p in problems:
            print("  -", p)
    else:
        print("validation: ok (size, RGB, transparent key, no pure black, margins)")
    return 1 if problems else 0


if __name__ == "__main__":
    raise SystemExit(main())
