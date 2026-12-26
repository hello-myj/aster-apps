"""Build the original playback tile with the SDK's ASTI encoder."""
from pathlib import Path
import sys
from PIL import Image, ImageDraw

sys.path.insert(0, str(Path(sys.argv[1]) / "tools"))
from icon_convert import CF_RGB565A8, encode

tile = Image.new("RGBA", (384, 384))
draw = ImageDraw.Draw(tile)
draw.rounded_rectangle((0, 0, 383, 383), radius=96, fill="#142735")
draw.rounded_rectangle((42, 76, 342, 308), radius=52, fill="#5be5ba")
draw.rounded_rectangle((56, 91, 328, 293), radius=40, fill="#163f4c")
draw.polygon(((157, 128), (157, 256), (259, 192)), fill="#dcfff4")
draw.rounded_rectangle((86, 267, 298, 276), radius=4, fill="#446971")
draw.rounded_rectangle((86, 267, 166, 276), radius=4, fill="#ffb966")
small = tile.resize((96, 96), Image.Resampling.LANCZOS)
(Path(__file__).resolve().parents[1] / "icon.bin").write_bytes(encode(small, CF_RGB565A8))
