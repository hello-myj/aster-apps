"""ChromaNightwalk asset packer.

Container format (little endian):

    0   char[4]  magic "CNPK"
    4   u16      version (1)
    6   u16      count
    8   u32      index offset (16)
    12  u32      data offset
    16  index    count * 16 bytes:
                     u16 id
                     u16 width
                     u16 height
                     u16 flags   (bit0 = RLE16 payload)
                     u32 offset  (relative to data offset)
                     u32 size    (payload bytes)
    ..  data     concatenated payloads

Payload is either raw RGB565 rows (w*h*2 bytes) or an RLE16 stream:

    u16 n (n >= 1)  -> n copies of the following u16 pixel
    u16 0           -> literal block: u16 count, then count u16 pixels

Images are added by name; ids are assigned in insertion order and written to a
manifest so the game code can be generated from it.
"""

from __future__ import annotations

import argparse
import json
import struct
from pathlib import Path

import numpy as np
from PIL import Image

MAGIC = b"CNPK"
VERSION = 1
FLAG_RLE = 1
HEADER = 16
ENTRY = 16


def to_rgb565(pixels: np.ndarray) -> np.ndarray:
    """Convert an HxWx3 uint8 array (or HxW uint16 already-packed) to HxW uint16."""
    if pixels.ndim == 2 and pixels.dtype == np.uint16:
        return pixels
    if pixels.ndim == 3 and pixels.shape[2] == 4:
        pixels = pixels[:, :, :3]
    if pixels.ndim != 3 or pixels.shape[2] != 3:
        raise ValueError(f"expected HxWx3 RGB, got {pixels.shape}")
    r = (pixels[:, :, 0].astype(np.uint16) >> 3) & 0x1F
    g = (pixels[:, :, 1].astype(np.uint16) >> 2) & 0x3F
    b = (pixels[:, :, 2].astype(np.uint16) >> 3) & 0x1F
    return (r << 11) | (g << 5) | b


def rle16(pixels: np.ndarray) -> np.ndarray:
    """Encode a flat uint16 array as an RLE16 stream."""
    flat = np.asarray(pixels, dtype=np.uint16).reshape(-1)
    out: list[int] = []
    i = 0
    n = int(flat.size)
    while i < n:
        j = i
        limit = min(n, i + 0xFFFF)
        while j + 1 < limit and flat[j + 1] == flat[i]:
            j += 1
        run = j - i + 1
        if run >= 2:
            out.append(run)
            out.append(int(flat[i]))
            i = j + 1
            continue
        k = i
        literal: list[int] = []
        while k < n and len(literal) < 0xFFFF:
            if k + 2 < n and flat[k] == flat[k + 1] == flat[k + 2]:
                break
            literal.append(int(flat[k]))
            k += 1
        out.append(0)
        out.append(len(literal))
        out.extend(literal)
        i = k
    return np.asarray(out, dtype=np.uint16)


class Pack:
    def __init__(self) -> None:
        self._entries: list[dict] = []
        self._payloads: list[bytes] = []

    def add(self, name: str, pixels: np.ndarray, *, rle: bool | None = None) -> int:
        """Add an image. pixels: HxWx3 uint8, HxW uint16 (already RGB565) or HxWx4."""
        data = to_rgb565(pixels)
        height, width = data.shape
        raw = data.astype("<u2").tobytes()
        use_rle = rle if rle is not None else len(raw) > 64
        payload = raw
        flags = 0
        if use_rle:
            encoded = rle16(data).astype("<u2").tobytes()
            if len(encoded) < len(raw):
                payload = encoded
                flags |= FLAG_RLE
        ident = len(self._entries)
        self._entries.append(
            {"name": name, "id": ident, "w": int(width), "h": int(height),
             "flags": flags, "size": len(payload)}
        )
        self._payloads.append(payload)
        return ident

    def add_png(self, name: str, path: str | Path, *, rle: bool | None = None) -> int:
        image = Image.open(path).convert("RGB")
        return self.add(name, np.asarray(image), rle=rle)

    def write(self, pack_path: str | Path, manifest_path: str | Path | None = None) -> None:
        index = bytearray()
        data = bytearray()
        for entry, payload in zip(self._entries, self._payloads):
            index += struct.pack(
                "<HHHHII", entry["id"], entry["w"], entry["h"], entry["flags"],
                len(data), len(payload),
            )
            data += payload
        header = struct.pack("<4sHHII", MAGIC, VERSION, len(self._entries), HEADER,
                             HEADER + len(index))
        pack_path = Path(pack_path)
        pack_path.parent.mkdir(parents=True, exist_ok=True)
        pack_path.write_bytes(bytes(header) + bytes(index) + bytes(data))

        if manifest_path is not None:
            manifest = {
                "pack": pack_path.name,
                "count": len(self._entries),
                "images": [
                    {"name": e["name"], "id": e["id"], "w": e["w"], "h": e["h"],
                     "flags": e["flags"], "size": e["size"]}
                    for e in self._entries
                ],
            }
            manifest_path = Path(manifest_path)
            manifest_path.parent.mkdir(parents=True, exist_ok=True)
            manifest_path.write_text(json.dumps(manifest, ensure_ascii=False, indent=1),
                                     encoding="utf-8")

    def __len__(self) -> int:
        return len(self._entries)


def main() -> int:
    parser = argparse.ArgumentParser(description="Pack PNG files into a CNPK asset pack.")
    parser.add_argument("out", help="output .pak path")
    parser.add_argument("images", nargs="+", help="PNG files; name = file stem")
    parser.add_argument("--manifest", help="manifest json path")
    args = parser.parse_args()

    pack = Pack()
    for image in args.images:
        path = Path(image)
        pack.add_png(path.stem, path)
    pack.write(args.out, args.manifest)
    print(f"packed {len(pack)} images -> {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
