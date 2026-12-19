"""Playable cast: 48 px cel-shaded stickers, seen from just above eye level."""

from __future__ import annotations

import sys
from dataclasses import dataclass, field
from math import hypot
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from artlib import (CYAN, GREEN, INK, MAGENTA, ORANGE, PAPER, PURPLE, YELLOW,
                    Art, Sprite, contact_sheet, mix)

SIZE = 48


@dataclass
class CharacterSpec:
    key: str
    hair: tuple[int, int, int]
    hair_style: str
    jacket: tuple[int, int, int]
    accent: tuple[int, int, int]
    pants: tuple[int, int, int]
    skin: tuple[int, int, int] = (255, 214, 190)
    gear: str = "pistols"
    goggles: bool = True
    extras: dict = field(default_factory=dict)


CAST = [
    CharacterSpec("rei", CYAN, "bob", (28, 32, 72), MAGENTA, (40, 44, 84), gear="pistols"),
    CharacterSpec("ryo", MAGENTA, "spiky", (58, 20, 48), YELLOW, (34, 26, 52), gear="blade"),
    CharacterSpec("hina", YELLOW, "twin", (30, 36, 70), CYAN, (44, 48, 90), gear="drone"),
    CharacterSpec("saku", ORANGE, "pony", (46, 30, 40), GREEN, (36, 34, 58), gear="hook"),
    CharacterSpec("sui", GREEN, "long", (24, 44, 52), MAGENTA, (30, 40, 60), gear="spray"),
    CharacterSpec("shion", PURPLE, "short", (34, 24, 62), CYAN, (26, 22, 48), gear="phase"),
]

# Each saturated spot ink is flanked by a cool shadow and a warm crown light.
DYES = {
    CYAN: ((14, 130, 175), (145, 252, 244)),
    MAGENTA: ((161, 28, 113), (255, 132, 177)),
    YELLOW: ((184, 111, 16), (255, 249, 151)),
    ORANGE: ((170, 58, 36), (255, 188, 88)),
    GREEN: ((15, 135, 110), (146, 255, 190)),
    PURPLE: ((79, 35, 164), (201, 147, 255)),
}
HARDWARE = (40, 43, 78)
METAL = (86, 104, 139)
GLINT = (166, 199, 215)
BLUSH = (191, 109, 126)
LIP = (121, 57, 84)


def _dye(hue):
    return DYES.get(hue, (mix(hue, HARDWARE, .46), mix(hue, PAPER, .60)))


def _p(art, color, *points):
    art.poly(points, color)


def _l(art, color, *points, width=1):
    art.line(points, color, width)


# Leg roots stay fixed in both idles. The different toe lines are intentional:
# a full-height forward foot plus a slightly higher back foot sells the tilt.
FEET = {
    "pistols": ((19, 43), (28, 43)), "blade": ((17, 43), (31, 43)),
    "drone": ((20, 43), (28, 42)), "hook": ((18, 42), (29, 43)),
    "spray": ((20, 43), (28, 43)), "phase": ((21, 42), (28, 43)),
}


def _legs(art, spec):
    shadow, light = _dye(spec.hair)
    for side, (x, y) in zip((-1, 1), FEET[spec.gear]):
        root = 24 + side * 4
        toe = x + side
        cloth = mix(spec.pants, METAL, .49)
        seam = mix(spec.pants, GLINT, .42)
        _p(art, mix(spec.pants, HARDWARE, .24), (root - 3, 33), (root + 3, 33),
           (x + 3, y - 3), (x - 3, y - 3))
        _p(art, cloth, (root - 3, 35), (root + 1, 35), (x, y - 3), (x - 2, y - 3))
        art.rect(x - 2, y - 6, 2, 2, seam)
        _p(art, HARDWARE, (x - 3, y - 4), (x + 2, y - 4), (toe + 3, y - 2),
           (toe + 3, y), (toe - 3, y), (toe - 4, y - 1))
        _p(art, METAL, (x - 2, y - 3), (x + 1, y - 3), (toe + 2, y - 2), (toe - 3, y - 2))
        art.rect(x - 1, y - 3, 2, 1, spec.hair if side < 0 else shadow)
        art.rect(toe - 3, y, 5, 1, GLINT if side < 0 else METAL)
        if spec.gear in ("blade", "hook"):
            art.rect(toe - 3, y - 1, 2, 1, light)


# Shoulder, elbow, fist. Reuse the same arm construction, not the same pose.
ARMS = {
    "pistols": (((18, 25, 15, 28, 16, 32), (30, 25, 33, 28, 32, 32)),
                ((18, 25, 15, 27, 15, 26), (30, 25, 33, 27, 33, 26))),
    "blade": (((17, 25, 13, 29, 14, 34), (31, 25, 34, 29, 34, 33)),
              ((17, 25, 13, 27, 14, 31), (31, 25, 35, 25, 32, 28))),
    "drone": (((18, 25, 14, 28, 17, 32), (30, 25, 32, 28, 30, 32)),
              ((18, 25, 14, 28, 17, 30), (30, 25, 32, 27, 29, 29))),
    "hook": (((18, 25, 15, 28, 16, 34), (31, 25, 32, 30, 35, 30)),
             ((18, 25, 14, 28, 15, 32), (31, 25, 34, 25, 35, 26))),
    "spray": (((18, 25, 15, 27, 13, 32), (30, 25, 33, 29, 32, 35)),
              ((18, 25, 15, 28, 11, 28), (30, 25, 33, 29, 32, 35))),
    "phase": (((18, 25, 16, 29, 19, 32), (30, 25, 32, 29, 29, 32)),
              ((18, 25, 14, 27, 15, 24), (30, 25, 34, 27, 33, 24))),
}


def _arm(art, spec, joints, near):
    sx, sy, ex, ey, x, y = joints
    vx, vy = x - sx, y - sy
    length = hypot(vx, vy)
    nx, ny = -vy / length, vx / length
    if nx + ny > 0:
        nx, ny = -nx, -ny

    def edge(px, py, d):
        return (px + d * nx, py + d * ny)

    shadow, light = _dye(spec.hair)
    cut = 3.7 if spec.gear == "blade" else 2.8
    fabric = mix(spec.jacket, shadow, .66 if near else .40)
    welt = mix(fabric, light, .50)
    a, b, c = edge(sx, sy - 1, cut), edge(ex, ey, cut - .6), edge(x, y, 1.9)
    d, e, f = edge(x, y, -2), edge(ex, ey, -cut + .5), edge(sx, sy + 1, -cut)
    _p(art, INK, a, b, c, d, e, f)
    _p(art, fabric, a, b, c, edge(x, y, -1), edge(ex, ey, -cut + 1.5), f)
    _p(art, welt, a, b, edge(ex, ey, .7), edge(sx, sy, 1))
    _l(art, spec.hair if near else shadow, edge(ex, ey, 1.2), edge(x, y, 1.2))
    # Chamfered glove: lit knuckle on the crown; darker thumb at bottom right.
    glove = mix(spec.skin, PAPER, .20) if spec.gear in ("drone", "hook") else GLINT
    art.rect(x - 2, y - 2, 4, 4, HARDWARE)
    art.rect(x - 2, y - 1, 3, 2, glove)
    art.rect(x - 1, y - 2, 2, 1, PAPER)
    art.rect(x + 1, y, 1, 2, METAL if glove == GLINT else BLUSH)


def _belt(art, x, y, w, hue, buckle):
    art.rect(x, y, w, 2, HARDWARE)
    art.rect(x, y, w - 2, 1, hue)
    art.rect(buckle, y - 1, 3, 3, INK)
    art.rect(buckle, y - 1, 2, 2, PAPER)


def _uniform(art, spec):
    h, acc, base = spec.hair, spec.accent, spec.jacket
    dark, light = _dye(h)
    mid = mix(base, dark, .58)
    # Each costume is built in overlapping cels: base cut, underfold, trim.
    if spec.gear == "pistols":                       # cropped technician bomber
        _p(art, mid, (15, 25), (20, 22), (28, 22), (33, 25), (30, 36), (18, 36))
        _p(art, base, (25, 23), (31, 24), (31, 33), (28, 36), (24, 36))
        _p(art, h, (15, 25), (20, 23), (23, 26), (20, 31), (17, 31))
        _p(art, light, (15, 25), (20, 23), (21, 24), (17, 27), (15, 27))
        _p(art, dark, (27, 23), (32, 25), (30, 29), (27, 29))
        _l(art, GLINT, (23, 27), (22, 33), (22, 35))
        art.rect(17, 31, 4, 3, base)
        art.rect(17, 31, 3, 1, acc)
        art.rect(26, 27, 3, 7, INK)                 # stolen sample vial
        art.rect(26, 28, 2, 5, h)
        art.rect(26, 28, 1, 3, light)
        _belt(art, 18, 35, 12, dark, 23)
    elif spec.gear == "blade":                       # heavy shoulder / wrapped dojo vest
        _p(art, mid, (14, 24), (21, 22), (28, 22), (34, 24), (32, 30), (29, 37), (18, 37), (16, 31))
        _p(art, base, (28, 23), (33, 25), (30, 33), (29, 37), (23, 37), (23, 30))
        _p(art, dark, (12, 26), (15, 23), (21, 24), (21, 27), (17, 30), (13, 30))
        _p(art, h, (12, 26), (15, 23), (19, 24), (20, 26), (16, 28), (12, 28))
        _l(art, light, (13, 26), (15, 24), (17, 24), width=1.5)
        _p(art, h, (23, 25), (28, 23), (31, 24), (26, 28), (21, 31), (18, 31))
        _l(art, light, (25, 25), (22, 28), (20, 29))
        art.rect(25, 29, 4, 3, base)
        art.rect(26, 29, 2, 1, acc)
        art.rect(18, 33, 12, 3, dark)
        art.rect(18, 33, 8, 1, h)
        art.rect(25, 34, 4, 1, acc)
    elif spec.gear == "drone":                       # bee mechanic's shortalls
        _p(art, dark, (16, 24), (22, 22), (27, 22), (32, 24), (31, 29), (29, 32), (19, 32), (16, 30))
        _p(art, h, (17, 24), (22, 22), (29, 23), (31, 25), (29, 28), (17, 28))
        _l(art, light, (17, 25), (20, 24), (23, 24), width=1.5)
        _p(art, mix(base, METAL, .48), (18, 36), (19, 29), (20, 27), (27, 27), (29, 30), (30, 36), (27, 38), (24, 36), (20, 38))
        _p(art, base, (26, 28), (28, 28), (30, 36), (27, 38), (25, 36))
        art.rect(19, 25, 2, 5, base)
        art.rect(26, 25, 2, 5, base)
        art.rect(19, 28, 2, 1, acc)
        art.rect(26, 28, 2, 1, acc)
        art.rect(21, 29, 5, 3, HARDWARE)
        art.rect(21, 29, 4, 1, GLINT)
        art.rect(22, 30, 2, 1, h)
        _belt(art, 19, 34, 10, METAL, 23)
    elif spec.gear == "hook":                        # waist pack, courier harness, flying scarf
        _p(art, mid, (15, 25), (19, 22), (30, 23), (33, 25), (30, 35), (18, 37))
        _p(art, h, (16, 24), (22, 23), (22, 29), (18, 33), (16, 28))
        _p(art, dark, (25, 24), (32, 24), (31, 29), (28, 33), (24, 31))
        _p(art, light, (20, 23), (23, 24), (17, 26), (14, 28), (9, 27), (12, 24), (16, 24))
        _p(art, h, (9, 27), (14, 26), (18, 24), (22, 23), (19, 26), (14, 29))
        _l(art, base, (30, 24), (25, 27), (22, 30), (19, 32), width=3)
        _l(art, acc, (29, 24), (24, 27), (21, 30), (18, 32), width=1.5)
        _belt(art, 17, 34, 13, dark, 25)
        _p(art, INK, (15, 31), (20, 31), (22, 35), (20, 38), (15, 37), (14, 34))
        _p(art, dark, (15, 32), (20, 32), (21, 35), (19, 37), (15, 36))
        _p(art, h, (15, 32), (19, 32), (20, 34), (15, 34))
        art.rect(17, 34, 2, 1, light)
    elif spec.gear == "spray":                       # splitting lab smock, reagent pocket
        _p(art, dark, (16, 25), (20, 22), (28, 22), (32, 25), (32, 32), (33, 38), (28, 39), (24, 36), (20, 39), (15, 38))
        _p(art, h, (17, 25), (21, 23), (24, 27), (22, 34), (20, 38), (16, 37))
        _p(art, base, (26, 23), (29, 24), (28, 30), (26, 34), (32, 36), (32, 38), (28, 38), (24, 35))
        _p(art, light, (17, 25), (20, 23), (23, 25), (21, 29), (19, 28), (20, 25))
        _p(art, mid, (25, 25), (28, 23), (30, 25), (26, 29), (24, 29))
        _belt(art, 17, 33, 13, base, 22)
        art.rect(26, 29, 5, 4, base)
        art.rect(27, 29, 2, 2, acc)
        art.rect(27, 29, 1, 1, PAPER)
        art.rect(17, 36, 3, 1, light)
    else:                                            # angular phase mantle and clasp
        _p(art, dark, (14, 25), (20, 20), (29, 21), (35, 25), (34, 30), (37, 35), (31, 34), (29, 38), (24, 36), (20, 38), (17, 34), (12, 35))
        _p(art, h, (13, 26), (20, 21), (24, 23), (21, 27), (19, 33), (13, 34))
        _p(art, light, (14, 26), (20, 22), (22, 23), (17, 27), (14, 28))
        _p(art, mid, (25, 24), (29, 22), (34, 25), (33, 30), (36, 34), (30, 32), (29, 36), (25, 34))
        _l(art, h, (34, 27), (33, 30), (35, 33), width=1.5)
        _l(art, base, (23, 26), (22, 29), (20, 33), width=1.5)
        _belt(art, 20, 34, 9, mid, 24)
        art.rect(22, 26, 4, 2, base)
        art.rect(23, 26, 2, 1, acc)


def _hair_back(art, spec):
    h = spec.hair
    dark, light = _dye(h)
    style = spec.hair_style
    if style == "bob":
        _p(art, dark, (14, 11), (18, 8), (32, 8), (34, 12), (34, 20), (32, 24),
           (29, 22), (18, 22), (14, 23), (12, 20), (13, 16))
        _p(art, h, (13, 13), (16, 11), (17, 16), (16, 21), (14, 22), (13, 20))
        _l(art, light, (14, 14), (14, 18))
    elif style == "twin":
        _p(art, dark, (13, 11), (17, 12), (17, 17), (15, 20), (16, 25), (13, 27), (9, 24), (8, 20), (9, 15))
        _p(art, h, (13, 12), (15, 13), (13, 17), (12, 21), (14, 24), (11, 24), (9, 22), (9, 18))
        _l(art, light, (11, 15), (10, 19), (10, 21), width=1.5)
        _p(art, dark, (31, 11), (35, 11), (38, 15), (39, 20), (37, 24), (33, 26), (32, 23), (34, 20), (33, 17), (31, 16))
        _p(art, h, (33, 12), (36, 14), (38, 19), (36, 23), (34, 24), (35, 20), (33, 17))
        _l(art, light, (35, 14), (36, 17), (36, 19))
        art.rect(13, 12, 3, 3, HARDWARE)
        art.rect(13, 12, 2, 2, spec.accent)
        art.rect(32, 12, 3, 3, HARDWARE)
        art.rect(33, 12, 2, 2, spec.accent)
    elif style == "pony":
        _p(art, dark, (19, 10), (15, 6), (11, 7), (8, 12), (7, 17), (8, 22), (12, 20), (15, 15), (19, 14))
        _p(art, h, (17, 10), (14, 7), (11, 8), (9, 12), (8, 18), (9, 20), (12, 17), (12, 13), (14, 11))
        _l(art, light, (13, 8), (11, 11), (10, 15), width=1.5)
        art.rect(15, 10, 3, 4, HARDWARE)
        art.rect(15, 10, 2, 3, spec.accent)
    elif style == "long":
        _p(art, dark, (13, 12), (18, 7), (30, 7), (34, 11), (35, 17), (34, 22),
           (36, 27), (34, 31), (30, 29), (27, 24), (18, 23), (15, 30), (10, 31), (11, 27), (11, 22))
        _p(art, h, (13, 13), (16, 11), (16, 18), (15, 22), (16, 26), (14, 29), (11, 30), (13, 26), (12, 21))
        _p(art, h, (31, 13), (33, 15), (32, 23), (34, 27), (33, 29), (30, 26), (30, 21))
        _l(art, light, (14, 16), (13, 21), (14, 25), (13, 27), width=1.3)
        _l(art, light, (32, 23), (33, 26))
    elif style == "short":
        _p(art, dark, (15, 11), (21, 7), (30, 9), (34, 14), (34, 22), (30, 25), (18, 24), (14, 21), (13, 17))
        _p(art, h, (15, 12), (18, 13), (17, 19), (15, 21), (13, 17))


# Crown silhouettes, underside wedges and highlight bands. The wedge tips cut
# across the temples; they aren't concentric copies of the outer hair shape.
CROWNS = {
    "bob": (
        ((13, 12), (15, 8), (18, 5), (24, 4), (30, 5), (34, 8), (36, 13), (35, 17), (32, 17), (30, 13), (25, 14), (26, 11), (21, 14), (17, 14), (16, 18), (13, 17)),
        ((29, 5), (34, 8), (36, 13), (35, 17), (32, 17), (30, 13), (25, 14), (27, 10), (31, 11)),
        ((15, 11), (18, 7), (24, 6), (29, 7), (26, 8), (21, 8), (17, 11))),
    "spiky": (
        ((12, 14), (15, 8), (15, 6), (20, 8), (22, 3), (25, 6), (31, 4), (30, 8), (36, 7), (34, 11), (37, 13), (33, 17), (31, 13), (26, 13), (27, 10), (20, 15), (20, 12), (15, 16)),
        ((31, 4), (30, 8), (36, 7), (34, 11), (37, 13), (33, 17), (31, 13), (26, 13), (30, 9), (25, 10)),
        ((15, 12), (18, 9), (20, 10), (22, 6), (24, 8), (21, 12), (19, 11))),
    "twin": (
        ((14, 11), (16, 7), (21, 5), (25, 6), (27, 4), (27, 6), (32, 8), (34, 12), (33, 16), (29, 13), (25, 15), (23, 12), (20, 15), (17, 13), (15, 16)),
        ((28, 7), (32, 8), (34, 12), (33, 16), (29, 13), (25, 15), (25, 12), (29, 11)),
        ((16, 10), (19, 7), (24, 7), (26, 8), (21, 8), (18, 11))),
    "pony": (
        ((15, 12), (17, 7), (21, 5), (28, 5), (31, 6), (34, 9), (37, 10), (34, 12), (34, 17), (31, 15), (28, 12), (24, 13), (21, 15), (21, 12), (17, 16)),
        ((29, 6), (34, 9), (37, 10), (34, 12), (34, 17), (31, 15), (28, 12), (24, 13), (28, 10), (31, 10)),
        ((17, 11), (20, 7), (25, 6), (28, 7), (24, 8), (20, 9), (19, 11))),
    "long": (
        ((12, 13), (14, 8), (18, 5), (23, 4), (28, 5), (32, 7), (35, 12), (34, 18), (31, 16), (29, 12), (25, 11), (26, 14), (22, 12), (18, 15), (15, 18), (13, 17)),
        ((27, 5), (32, 7), (35, 12), (34, 18), (31, 16), (29, 12), (25, 11), (26, 14), (22, 12), (26, 9), (31, 10)),
        ((14, 13), (16, 9), (20, 7), (24, 6), (27, 7), (22, 8), (18, 10), (16, 13))),
    "short": (
        ((12, 13), (15, 9), (21, 5), (28, 4), (28, 6), (33, 8), (35, 12), (33, 16), (30, 14), (27, 12), (23, 14), (24, 11), (18, 15), (18, 12), (14, 16)),
        ((28, 6), (33, 8), (35, 12), (33, 16), (30, 14), (27, 12), (23, 14), (27, 9), (31, 11)),
        ((15, 12), (18, 9), (22, 7), (27, 6), (26, 8), (22, 9), (19, 11))),
}


def _face(art, spec):
    h, skin = spec.hair, spec.skin
    shadow, light = _dye(h)
    masked = spec.gear == "phase"
    gleam = mix(skin, PAPER, .45)
    _hair_back(art, spec)
    # Neck and angled chin; the cut on the far cheek makes room for the turn.
    art.rect(21, 20, 7, 6, INK)
    art.rect(22, 22, 5, 3, shadow if masked else BLUSH)
    art.rect(22, 22, 3, 2, h if masked else skin)
    _p(art, HARDWARE if masked else BLUSH, (16, 11), (30, 11), (33, 15), (32, 19),
       (29, 22), (25, 24), (21, 23), (17, 21), (15, 17))
    _p(art, mix(shadow, METAL, .52) if masked else skin, (16, 12), (29, 11), (31, 16), (30, 19),
       (26, 22), (21, 22), (18, 20), (17, 18), (15, 17))
    art.rect(18, 19, 3, 1, light if masked else gleam)
    art.rect(24, 22, 3, 1, shadow if masked else BLUSH)

    crown, underside, band = CROWNS[spec.hair_style]
    _p(art, h, *crown)
    _p(art, shadow, *underside)
    _p(art, light, *band)
    # A short second lock, rather than noise across the whole crown.
    _l(art, light, (20, 10), (18, 12))
    if masked:
        _p(art, INK, (15, 15), (24, 14), (32, 14), (33, 16), (30, 19), (23, 20), (17, 19))
        _p(art, shadow, (16, 15), (24, 14), (31, 15), (30, 17), (25, 18), (17, 18))
        _p(art, h, (17, 15), (24, 14), (27, 15), (23, 16), (17, 16))
        if spec.goggles:
            _l(art, spec.accent, (18, 16), (22, 15), (25, 15))
            art.rect(19, 15, 2, 1, PAPER)
            art.rect(27, 16, 2, 1, light)
        _l(art, HARDWARE, (21, 20), (24, 21), (27, 20))
        return

    _eyes(art, spec)
    if spec.gear == "spray":
        art.rect(18, 20, 1, 1, BLUSH)
        art.rect(29, 19, 1, 1, BLUSH)
    art.rect(23, 19, 1, 1, gleam)                    # nose bridge
    art.rect(23, 21, 3 if spec.gear == "drone" else 2, 1, LIP)
    if spec.gear in ("drone", "hook"):
        art.rect(25, 20, 1, 1, LIP)                  # raised corner of smile


def _eyes(art, spec):
    a = spec.accent
    rim, light = _dye(a)
    glass = mix(rim, GLINT, .66)
    if spec.goggles:
        art.rect(15, 16, 18, 1, HARDWARE)           # strap and raised bridge
        for x, w in ((16, 7), (25, 6)):
            if spec.gear == "drone":               # square mechanic spectacles
                art.rect(x - 1, 14, w + 2, 5, INK)
                art.rect(x, 15, w, 3, glass)
                art.rect(x, 14, w - 1, 1, rim)
                art.rect(x, 15, 2, 1, a)
            elif spec.gear == "hook":              # rounded courier aviators
                art.ellipse(x - 1, 14, w + 2, 6, INK)
                art.ellipse(x, 15, w, 4, rim)
                art.rect(x + 1, 16, w - 2, 2, glass)
                art.rect(x + 1, 15, 2, 1, a)
            elif spec.gear == "blade":             # sloping amber safety lenses
                t = 1 if x < 24 else -1
                _p(art, INK, (x - 1, 15 + t), (x + w, 15), (x + w, 18), (x + 1, 19))
                art.rect(x + 1, 16, w - 1, 2, glass)
                art.rect(x + 1, 16, 2, 1, a)
            else:                                    # split-lens splash goggles
                _p(art, INK, (x - 1, 15), (x + w, 15), (x + w, 18), (x + w - 2, 19), (x + 1, 19), (x - 1, 17))
                art.rect(x, 16, w, 2, glass)
                art.rect(x, 15, min(w - 1, 3), 1, rim)
                art.rect(x, 16, 2, 1, a)
            art.rect(x + 1, 16, 1, 1, light)         # reflection off the glass
    for x in (20, 28):
        art.rect(x, 16, 2, 2, INK)
        art.rect(x, 16, 1, 1, PAPER)                # separate eye catchlight
    if spec.gear == "blade":
        _l(art, INK, (17, 14), (21, 15))
        _l(art, INK, (27, 15), (30, 14))


def _along(x, y, dx, dy):
    """Weapon-local coordinates: u points at the tip, v toward the grip side."""
    length = hypot(dx, dy)
    dx, dy = dx / length, dy / length
    side = 1 if dx > 0 else -1
    return lambda u, v: (x + u * dx - v * dy * side, y + u * dy + v * dx * side)


def _pistol(art, spec, x, y, side, attack):
    at = _along(x, y, side, -.65 if attack else .12)
    h, acc = spec.hair, spec.accent
    dark, light = _dye(h)
    _p(art, INK, *(at(u, v) for u, v in ((-3, -3), (5, -3), (7, -2), (7, 1), (2, 1), (1, 4), (-2, 4), (-1, 1), (-3, 0))))
    _p(art, METAL, at(-2, -3), at(5, -3), at(6, -2), at(6, 0), at(-2, 0))
    _l(art, light, at(-2, -3), at(4, -3))
    _l(art, h, at(0, -2), at(3, -2))
    _l(art, GLINT, at(5, -2), at(5, 0), width=1.5)   # muzzle cap with dark bore
    _l(art, dark, at(5, 0), at(7, 0), width=1.3)
    _l(art, HARDWARE, at(6, -1), at(7, -1), width=1.4)
    _p(art, HARDWARE, at(-2, 1), at(1, 1), at(0, 4), at(-2, 4))
    _l(art, GLINT, at(-1, 2), at(0, 3), width=1.3)   # thumb around grip
    if attack:
        _p(art, acc, at(7, -1), at(9, -3), at(10, -5), at(10, -2), at(13, -2),
           at(11, -1), at(12, 2), at(10, 1), at(9, 3), at(9, 1))
        _p(art, YELLOW, at(7, -1), at(9, -2), at(11, -2), at(10, -1), at(10, 1), at(9, 0))
        _l(art, PAPER, at(7, -1), at(9, -1), width=1.3)


def _sword(art, spec, x, y, attack):
    at = _along(x, y, -21 if attack else 5, 9 if attack else -20)
    dark, light = _dye(spec.hair)
    _p(art, INK, at(3, -2), at(17, -2), at(23, -.6), at(21, 1), at(5, 2), at(3, 2))
    _p(art, dark, at(4, -2), at(17, -2), at(23, -.6), at(18, 1), at(4, 1))
    _p(art, spec.hair, at(5, -1), at(19, -1), at(22, 0), at(17, 1), at(5, 1))
    _l(art, PAPER, at(5, -2), at(16, -2), at(22, -.7), width=1.35)
    _l(art, HARDWARE, at(-3, 0), at(4, 0), width=3)
    _l(art, light, at(-2, 0), at(1, 0), width=1.2)
    _l(art, INK, at(3, -3), at(3, 3), width=3)
    _l(art, spec.accent, at(3, -3), at(3, 3), width=1.6)
    _l(art, PAPER, at(3, -3), at(3, -2), width=1.2)
    if attack:
        _p(art, dark, (5, 31), (7, 36), (12, 40), (19, 41), (28, 38), (23, 42), (17, 43), (10, 41), (6, 37))
        _l(art, spec.hair, (6, 34), (9, 39), (14, 42), (20, 42), (25, 40), width=1.4)
        _l(art, light, (7, 37), (10, 40), (13, 41), width=1.2)


def _drone(art, spec, attack):
    h, a = spec.hair, spec.accent
    # The little controller sits between the gloves; the drone is in front of her.
    y = 27 if attack else 30
    art.rect(18, y, 11, 4, INK)
    art.rect(19, y, 9, 3, METAL)
    art.rect(21, y + 1, 4, 1, a)
    art.rect(26, y + 1, 1, 1, h)
    x, y = (35, 22) if attack else (33, 35)
    art.rect(x - 6, y, 12, 2, HARDWARE)
    for cx in (x - 5, x + 5):
        art.ellipse(cx - 3, y - 2, 6, 3, METAL)
        art.rect(cx - 2, y - 2, 4, 1, GLINT if cx < x else a)
        art.rect(cx, y - 1, 1, 2, PAPER if cx < x else h)
    _p(art, INK, (x - 4, y - 1), (x + 3, y - 1), (x + 5, y + 2), (x + 3, y + 5),
       (x - 2, y + 5), (x - 5, y + 2))
    _p(art, h, (x - 4, y + 1), (x - 2, y - 1), (x + 2, y - 1), (x + 3, y + 1), (x + 2, y + 4), (x - 2, y + 4))
    art.rect(x - 2, y - 1, 4, 1, _dye(h)[1])
    art.rect(x - 2, y + 1, 4, 2, HARDWARE)
    art.rect(x - 1, y + 1, 2, 2, a)
    art.rect(x - 1, y + 1, 1, 1, PAPER)
    if attack:
        _p(art, h, (x + 3, y + 3), (x + 6, y + 1), (x + 6, y + 3), (x + 9, y + 5), (x + 5, y + 5), (x + 5, y + 6))
        _l(art, PAPER, (x + 3, y + 3), (x + 6, y + 4))
        art.rect(x + 10, y + 5, 1, 1, a)
        _l(art, a, (x - 4, y - 4), (x + 1, y - 4), width=1.4)


def _hook(art, spec, x, y, attack):
    h, a = spec.hair, spec.accent
    if attack:
        trail = ((x + 1, y - 1), (x + 5, y - 4), (x + 6, y - 10), (x + 5, y - 13))
        cx, cy = x + 5, y - 16
        _l(art, h, (x + 3, y - 7), (x + 4, y - 11), (x + 4, y - 13), width=1.2)
    else:
        trail = ((x, y - 1), (x + 3, y + 1), (x + 4, y), (x + 3, y - 2))
        cx, cy = x + 3, y - 5
    _l(art, METAL, *trail, width=2)
    _l(art, GLINT, *trail)
    dark, light = _dye(h)
    # Squared C jaw: the notch stays open even with the sticker outline.
    _p(art, dark, (cx - 2, cy + 4), (cx + 1, cy + 4), (cx + 4, cy + 1), (cx + 4, cy - 2),
       (cx + 2, cy - 4), (cx - 1, cy - 4), (cx - 3, cy - 2), (cx - 1, cy - 2),
       (cx + 1, cy - 2), (cx + 2, cy - 1), (cx + 2, cy + 1), (cx, cy + 2), (cx - 2, cy + 2))
    _l(art, h, (cx - 2, cy - 3), (cx + 1, cy - 4), (cx + 3, cy - 2),
       (cx + 3, cy + 1), (cx + 1, cy + 3), (cx - 2, cy + 3), width=1.6)
    _l(art, light, (cx - 1, cy - 3), (cx + 1, cy - 3), (cx + 2, cy - 2))
    art.disc(x, y - 1, 3.4, HARDWARE)
    art.disc(x - .3, y - 1.3, 2.35, h)
    art.rect(x - 2, y - 3, 3, 1, PAPER)
    art.rect(x, y - 1, 2, 1, a)


def _sprayer(art, spec, x, y, attack):
    h, a = spec.hair, spec.accent
    dark, light = _dye(h)
    x -= 2
    _p(art, HARDWARE, (x - 2, y - 4), (x + 2, y - 4), (x + 3, y - 2), (x + 3, y + 4),
       (x + 1, y + 5), (x - 2, y + 5), (x - 3, y + 3), (x - 3, y - 2))
    art.rect(x - 2, y - 2, 4, 5, h)
    art.rect(x - 2, y - 2, 1, 4, light)
    art.rect(x + 1, y - 2, 1, 5, dark)
    art.rect(x - 1, y + 1, 3, 1, INK)
    art.rect(x, y + 1, 1, 1, a)
    art.rect(x - 2, y + 4, 4, 1, METAL)
    art.rect(x - 2, y - 5, 4, 1, GLINT)
    art.rect(x - 2, y - 7, 3, 2, a)
    art.rect(x - 3, y - 7, 1, 1, PAPER)
    if attack:
        _p(art, dark, (x - 3, y - 7), (5, 22), (3, 21), (2, 19), (3, 17), (5, 16), (8, 18), (8, 20))
        _p(art, h, (x - 3, y - 7), (5, 21), (3, 20), (3, 18), (5, 17), (7, 18), (7, 20))
        art.rect(4, 18, 2, 1, light)
        art.rect(3, 19, 1, 1, light)
        art.rect(5, 20, 1, 1, dark)
        art.rect(2, 15, 2, 1, h)


def _phase(art, spec, attack):
    h, a = spec.hair, spec.accent
    dark, light = _dye(h)
    if attack:
        # Broken orbit: leave windows for her face and the tips of the mantle.
        art.arc(7, 9, 34, 31, 192, 251, dark, width=2)
        art.arc(7, 9, 34, 31, 9, 64, a, width=1.5)
        art.arc(7, 9, 34, 31, 114, 165, h, width=2)
        art.rect(9, 21, 2, 2, a)
        art.rect(37, 32, 2, 2, light)
    y = 26 if attack else 30
    r = 6 if attack else 4
    _p(art, INK, (24, y - r - 1), (25 + r, y), (24, y + r + 1), (23 - r, y))
    _p(art, h, (24, y - r), (24 + r, y), (24, y + r), (24 - r, y))
    _p(art, a, (24, y - r), (24, y), (24 - r, y))
    _p(art, dark, (24, y), (24 + r, y), (24, y + r))
    _l(art, PAPER, (24, y - r + 1), (22, y - 1), (24, y - 1))
    _l(art, light, (25, y + 1), (25 + r / 2, y + 1))


def _upper(art, spec, attack):
    left, right = ARMS[spec.gear][attack]
    _arm(art, spec, left, near=True)
    _arm(art, spec, right, near=False)
    _uniform(art, spec)
    _face(art, spec)
    if spec.gear == "pistols":
        _pistol(art, spec, *left[-2:], -1, attack)
        _pistol(art, spec, *right[-2:], 1, attack)
    elif spec.gear == "blade":
        _sword(art, spec, *right[-2:], attack)
    elif spec.gear == "drone":
        _drone(art, spec, attack)
    elif spec.gear == "hook":
        _hook(art, spec, *right[-2:], attack)
    elif spec.gear == "spray":
        _sprayer(art, spec, *left[-2:], attack)
    else:
        _phase(art, spec, attack)


def build_character(spec: CharacterSpec) -> list[Sprite]:
    legs, idle, strike = (Art(SIZE, SIZE) for _ in range(3))
    _legs(legs, spec)
    _upper(idle, spec, attack=False)
    _upper(strike, spec, attack=True)
    frames = []
    for name, upper, bob in (("idle0", idle, 0), ("idle1", idle, 1), ("atk", strike, 0)):
        art = Art(SIZE, SIZE)
        art.paste(legs, 0, 0).paste(upper, 0, bob)
        frames.append(Sprite(f"player_{spec.key}_{name}", art.pixels(outline=INK), SIZE // 2, 44))
    return frames


def build_cast() -> list[Sprite]:
    return [sprite for spec in CAST for sprite in build_character(spec)]


def main() -> int:
    out = Path(__file__).resolve().parent.parent.parent / "build" / "art"
    out.mkdir(parents=True, exist_ok=True)
    sprites = build_cast()
    contact_sheet(sprites, columns=6, cell=64).save(out / "characters_sheet.png")
    for sprite in sprites:
        Image.fromarray(sprite.pixels).resize((sprite.width * 4, sprite.height * 4),
                                              Image.NEAREST).save(out / f"{sprite.name}.png")
    print(f"characters: {len(sprites)} sprites -> {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
