"""ChromaNightwalk procedural art library.

Everything visual in the game is drawn by code with this module. The house
style is: high-saturation clashing colours, hard ink outlines, flat cel shading
with hard-edged shadows, halftone dots, screen-print poster feel.

Rules the whole project relies on:

* Sprites are drawn at SS x supersampling and reduced with nearest sampling, so
  every edge is hard - no anti-aliasing anywhere.
* Transparent pixels are exactly RGB (0, 0, 0). Art never uses pure black; the
  darkest colour is INK.
* Coordinates passed to the drawing helpers are in *target* pixels and may be
  fractional.
"""

from __future__ import annotations

import math
from dataclasses import dataclass

import numpy as np
from PIL import Image, ImageDraw

SS = 4  # supersampling factor

# --- palette ---------------------------------------------------------------

INK = (16, 12, 28)
NIGHT = (12, 10, 32)
DEEP = (26, 20, 56)
VIOLET = (58, 34, 110)
SLATE = (72, 78, 110)
STEEL = (120, 124, 132)      # the "faded army" grey
ASH = (168, 172, 180)
PAPER = (236, 232, 220)
WHITE = (255, 255, 255)

CYAN = (0, 229, 255)
MAGENTA = (255, 0, 128)
YELLOW = (255, 221, 0)
GREEN = (0, 255, 140)
ORANGE = (255, 122, 0)
PURPLE = (150, 60, 255)
RED = (255, 40, 60)
BLUE = (40, 110, 255)

HUES = {"cyan": CYAN, "magenta": MAGENTA, "yellow": YELLOW,
        "green": GREEN, "orange": ORANGE, "purple": PURPLE}


def shade(color: tuple[int, int, int], factor: float) -> tuple[int, int, int]:
    """Darken (factor < 1) or lighten (factor > 1) a colour, clamped."""
    out = []
    for c in color:
        v = int(round(c * factor))
        out.append(max(0, min(255, v)))
    return tuple(out)  # type: ignore[return-value]


def mix(a: tuple[int, int, int], b: tuple[int, int, int], t: float) -> tuple[int, int, int]:
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))  # type: ignore


def rgb565(color: tuple[int, int, int]) -> int:
    r, g, b = color
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


# --- canvas ----------------------------------------------------------------


class Art:
    """A supersampled RGBA canvas addressed in target pixels."""

    def __init__(self, width: int, height: int, background: tuple[int, int, int] | None = None):
        self.w = width
        self.h = height
        self._img = Image.new("RGBA", (width * SS, height * SS),
                              (0, 0, 0, 0) if background is None else (*background, 255))
        self._draw = ImageDraw.Draw(self._img)

    # -- primitives (target coordinates) --
    def rect(self, x, y, w, h, color, outline: tuple[int, int, int] | None = None,
             width: float = 1.0):
        box = [x * SS, y * SS, (x + w) * SS - 1, (y + h) * SS - 1]
        self._draw.rectangle(box, fill=(*color, 255) if color else None,
                             outline=(*outline, 255) if outline else None,
                             width=max(1, int(round(width * SS))))
        return self

    def ellipse(self, x, y, w, h, color, outline=None, width: float = 1.0):
        box = [x * SS, y * SS, (x + w) * SS - 1, (y + h) * SS - 1]
        self._draw.ellipse(box, fill=(*color, 255) if color else None,
                           outline=(*outline, 255) if outline else None,
                           width=max(1, int(round(width * SS))))
        return self

    def disc(self, cx, cy, r, color, outline=None, width: float = 1.0):
        return self.ellipse(cx - r, cy - r, 2 * r, 2 * r, color, outline, width)

    def ring(self, cx, cy, r, color, width: float = 1.0):
        box = [(cx - r) * SS, (cy - r) * SS, (cx + r) * SS - 1, (cy + r) * SS - 1]
        self._draw.ellipse(box, outline=(*color, 255),
                           width=max(1, int(round(width * SS))))
        return self

    def poly(self, points, color, outline=None, width: float = 1.0):
        pts = [(px * SS, py * SS) for px, py in points]
        self._draw.polygon(pts, fill=(*color, 255) if color else None,
                           outline=(*outline, 255) if outline else None,
                           width=max(1, int(round(width * SS))))
        return self

    def line(self, points, color, width: float = 1.0):
        pts = [(px * SS, py * SS) for px, py in points]
        self._draw.line(pts, fill=(*color, 255), width=max(1, int(round(width * SS))),
                        joint="curve")
        return self

    def arc(self, x, y, w, h, start, end, color, width: float = 1.0):
        box = [x * SS, y * SS, (x + w) * SS - 1, (y + h) * SS - 1]
        self._draw.arc(box, start, end, fill=(*color, 255),
                       width=max(1, int(round(width * SS))))
        return self

    def paste(self, other: "Art", x: int, y: int):
        """Composite another canvas (already finished or not) at target x, y."""
        img = other._img if isinstance(other, Art) else other
        self._img.alpha_composite(img, (int(x * SS), int(y * SS)))
        self._draw = ImageDraw.Draw(self._img)
        return self

    def pixels(self, outline: tuple[int, int, int] | None = INK,
               outline_px: int = 1) -> np.ndarray:
        """Finish: optional sticker outline, nearest downsample, RGBA -> RGB array.

        Transparent pixels become exactly (0, 0, 0); pure black in the art is
        replaced by INK so it never collides with the transparent key.
        """
        arr = np.asarray(self._img, dtype=np.uint8).copy()
        alpha = arr[:, :, 3] > 0
        if outline is not None and outline_px > 0:
            grown = dilate(alpha, SS * outline_px)
            edge = grown & ~alpha
            arr[edge] = (*outline, 255)
            alpha = grown
        small = arr[::SS, ::SS]
        rgb = small[:, :, :3].copy()
        a = small[:, :, 3] > 0
        rgb[a & (rgb.sum(axis=2) == 0)] = INK
        rgb[~a] = (0, 0, 0)
        return rgb

    def image(self, **kwargs) -> Image.Image:
        return Image.fromarray(self.pixels(**kwargs))


def dilate(mask: np.ndarray, iterations: int) -> np.ndarray:
    out = mask.copy()
    for _ in range(iterations):
        grown = out.copy()
        grown[1:, :] |= out[:-1, :]
        grown[:-1, :] |= out[1:, :]
        grown[:, 1:] |= out[:, :-1]
        grown[:, :-1] |= out[:, 1:]
        grown[1:, 1:] |= out[:-1, :-1]
        grown[:-1, :-1] |= out[1:, 1:]
        grown[1:, :-1] |= out[:-1, 1:]
        grown[:-1, 1:] |= out[1:, :-1]
        out = grown
    return out


# --- pattern helpers -------------------------------------------------------


def halftone(art: Art, x, y, w, h, color, cell: float = 3.0, radius: float = 1.1,
             phase: float = 0.0, angle: float = 45.0):
    """Draw a dot screen inside a rectangle (target coordinates)."""
    rad = math.radians(angle)
    cos_a, sin_a = math.cos(rad), math.sin(rad)
    span = int((w + h) / cell) + 4
    for i in range(-span, span):
        for j in range(-span, span):
            px = x + w / 2 + (i * cell) * cos_a - (j * cell) * sin_a
            py = y + h / 2 + (i * cell) * sin_a + (j * cell) * cos_a + phase
            if px < x or px > x + w or py < y or py > y + h:
                continue
            art.disc(px, py, radius, color)
    return art


def dither_gradient(art: Art, x, y, w, h, top, bottom, bayer: int = 4):
    """Vertical two-colour gradient with ordered dithering (retro print look)."""
    bayer4 = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]],
                      dtype=np.float32) / 16.0
    for row in range(int(h)):
        t = row / max(1.0, h - 1)
        for col in range(int(w)):
            threshold = bayer4[row % bayer, col % bayer]
            color = bottom if t > threshold else top
            art.rect(x + col, y + row, 1, 1, color)
    return art


def scanlines(pixels: np.ndarray, strength: float = 0.12, step: int = 2) -> np.ndarray:
    out = pixels.astype(np.float32)
    out[::step, :, :] *= (1.0 - strength)
    return np.clip(out, 0, 255).astype(np.uint8)


def grain(pixels: np.ndarray, amount: float = 6.0, seed: int = 7) -> np.ndarray:
    rng = np.random.default_rng(seed)
    noise = rng.normal(0.0, amount, pixels.shape[:2])[:, :, None]
    out = pixels.astype(np.float32) + noise
    return np.clip(out, 0, 255).astype(np.uint8)


# --- fisheye ---------------------------------------------------------------


def fisheye(pixels: np.ndarray, strength: float = 0.55, zoom: float = 1.0) -> np.ndarray:
    """Barrel distortion: bulges the centre, squeezes the rim."""
    h, w = pixels.shape[:2]
    ys, xs = np.mgrid[0:h, 0:w].astype(np.float32)
    cx, cy = (w - 1) / 2.0, (h - 1) / 2.0
    nx = (xs - cx) / cx
    ny = (ys - cy) / cy
    r = np.sqrt(nx * nx + ny * ny)
    k = 1.0 + strength
    scale = np.where(r > 1e-6, (k * r) / (1.0 + (k - 1.0) * r * r), 1.0) / zoom
    sx = cx + nx * scale * cx
    sy = cy + ny * scale * cy
    return remap(pixels, sx, sy)


def remap(pixels: np.ndarray, sx: np.ndarray, sy: np.ndarray) -> np.ndarray:
    h, w = pixels.shape[:2]
    sx = np.clip(np.rint(sx), 0, w - 1).astype(np.int32)
    sy = np.clip(np.rint(sy), 0, h - 1).astype(np.int32)
    return pixels[sy, sx]


def vignette(pixels: np.ndarray, strength: float = 0.45) -> np.ndarray:
    h, w = pixels.shape[:2]
    ys, xs = np.mgrid[0:h, 0:w].astype(np.float32)
    nx = (xs - w / 2) / (w / 2)
    ny = (ys - h / 2) / (h / 2)
    r = np.sqrt(nx * nx + ny * ny)
    factor = 1.0 - strength * np.clip(r - 0.55, 0, 1) ** 1.5 * 2.0
    out = pixels.astype(np.float32) * factor[:, :, None]
    return np.clip(out, 0, 255).astype(np.uint8)


# --- sprite helpers --------------------------------------------------------


@dataclass
class Sprite:
    """A finished sprite: RGB pixels plus the anchor used when blitting."""

    name: str
    pixels: np.ndarray
    anchor_x: int = 0
    anchor_y: int = 0

    @property
    def width(self) -> int:
        return int(self.pixels.shape[1])

    @property
    def height(self) -> int:
        return int(self.pixels.shape[0])


def contact_sheet(sprites: list[Sprite], columns: int = 8, cell: int = 64,
                  background: tuple[int, int, int] = NIGHT) -> Image.Image:
    """Preview sheet: every sprite in a grid, for eyeballing a batch."""
    rows = (len(sprites) + columns - 1) // columns
    sheet = Image.new("RGB", (columns * cell, rows * cell), background)
    for i, sprite in enumerate(sprites):
        img = Image.fromarray(sprite.pixels)
        x = (i % columns) * cell + (cell - sprite.width) // 2
        y = (i // columns) * cell + (cell - sprite.height) // 2
        sheet.paste(img, (x, y))
    return sheet
