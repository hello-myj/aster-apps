"""Render the original Aster keyboard tile into the SDK's 96px ASTI format."""
from pathlib import Path
import sys
from PIL import Image, ImageDraw

sys.path.insert(0, str(Path(sys.argv[1]) / "tools"))
from icon_convert import CF_RGB565A8, encode

grid = 4
side = 96 * grid
icon = Image.new("RGBA", (side, side))
draw = ImageDraw.Draw(icon)


def box(x, y, w, h, radius, color):
    draw.rounded_rectangle((x * grid, y * grid, (x + w) * grid - 1, (y + h) * grid - 1),
                           radius=radius * grid, fill=color)


for y in range(side):
    t = y / (side - 1)
    draw.line((0, y, side, y), fill=(round(58 - 44 * t), round(222 - 101 * t),
                                     round(182 + 10 * t), 255))
mask = Image.new("L", icon.size)
ImageDraw.Draw(mask).rounded_rectangle((0, 0, side - 1, side - 1), radius=24 * grid, fill=255)
icon.putalpha(mask)
box(13, 28, 70, 48, 11, "#0a7991")
box(13, 24, 70, 48, 11, "#f2fffc")
for row in range(2):
    for key in range(5):
        box(22 + key * 11, 33 + row * 11, 8, 7, 2, "#17425d")
box(22, 56, 8, 7, 2, "#17425d")
box(33, 56, 30, 7, 2, "#17425d")
box(66, 56, 8, 7, 2, "#00b698")
tile = icon.resize((96, 96), Image.Resampling.LANCZOS)
assets = Path(__file__).resolve().parents[1] / "assets"
assets.mkdir(exist_ok=True)
(assets / "icon.bin").write_bytes(encode(tile, CF_RGB565A8))
