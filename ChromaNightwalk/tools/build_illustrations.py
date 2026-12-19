"""Build the 48-color device PNGs and matching host RGB565 rasters."""

import argparse
from pathlib import Path

import numpy as np
from PIL import Image

from artlib import INK
from pack import to_rgb565


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "art" / "source" / "ai"
PNG_DIR = ROOT / "res" / "illus"
RGB565_DIR = ROOT / "build" / "host" / "illus"

BACKGROUNDS = ("title", "bg_hub", "bg_district1", "bg_district2", "bg_district3",
               "bg_district4", "bg_district5", "bg_boss", "bg_ending")
PORTRAITS = tuple(f"portrait_{name}" for name in ("rei", "ryo", "hina", "saku", "sui", "shion"))
CGS = tuple(f"cg_{number:02d}" for number in range(1, 13))


def build_image(name: str, size: tuple[int, int], portrait: bool) -> None:
    with Image.open(SOURCE / f"{name}.png") as source:
        if portrait:
            unit = min(source.width // 3, source.height // 4)
            width, height = unit * 3, unit * 4
            left = (source.width - width) // 2
            top = (source.height - height) // 2
            source_image = source.crop((left, top, left + width, top + height))
        else:
            source_image = source

        rgba = source_image.convert("RGBA")
        rgb = Image.new("RGB", rgba.size)
        rgb.paste(rgba, mask=rgba.getchannel("A"))

    resized = rgb.resize(size, Image.Resampling.LANCZOS)
    palette = resized.quantize(colors=48, method=Image.Quantize.MEDIANCUT,
                               dither=Image.Dither.NONE)

    # The blitter reserves RGB565 zero for transparency.
    colors = np.array(palette.getpalette()[:48 * 3], dtype=np.uint8).reshape(1, -1, 3)
    transparent_colors = to_rgb565(colors) == 0x0000
    if transparent_colors.any():
        colors[transparent_colors] = INK
    # Keep the original 256-entry PLTE even on Pillow versions that trim it.
    palette.putpalette(colors.tobytes().ljust(256 * 3, b"\0"))

    png_path = PNG_DIR / f"{name}.png"
    palette.save(png_path, optimize=True, bits=8)


def export_host_image(name: str, size: tuple[int, int]) -> None:
    png_path = PNG_DIR / f"{name}.png"
    with Image.open(png_path) as image:
        if image.size != size:
            raise ValueError(f"{name}: expected {size}, got {image.size}")
        rgb565 = to_rgb565(np.asarray(image.convert("RGB"))).astype("<u2", copy=False)
    raw_path = RGB565_DIR / f"{name}.rgb565"
    raw_path.write_bytes(rgb565.tobytes())
    print(f"{name:<18} {size[0]:>3}x{size[1]:<3} {png_path.stat().st_size:>11} "
          f"{raw_path.stat().st_size:>12}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host-only", action="store_true",
                        help="read the bundled PNGs without re-quantizing the source art")
    args = parser.parse_args()
    PNG_DIR.mkdir(parents=True, exist_ok=True)
    RGB565_DIR.mkdir(parents=True, exist_ok=True)
    print(f"{'Name':<18} {'Size':^7} {'PNG bytes':>11} {'RGB565 bytes':>12}")
    for names, size, portrait in ((BACKGROUNDS, (480, 480), False),
                                  (PORTRAITS, (240, 320), True),
                                  (CGS, (480, 320), False)):
        for name in names:
            if not args.host_only:
                build_image(name, size, portrait)
            export_host_image(name, size)


if __name__ == "__main__":
    main()
