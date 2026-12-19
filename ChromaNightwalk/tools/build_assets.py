"""Build and verify the game's CNPK packs in data_gen.h asset ID order."""

from __future__ import annotations

import argparse
import json
import re
import struct
import sys
from dataclasses import dataclass
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np
from PIL import Image, ImageDraw

import pack


ROOT = Path(__file__).resolve().parents[1]
HEADER = struct.Struct("<4sHHII")
INDEX_ENTRY = struct.Struct("<HHHHII")
PACK_SIZE_WARNING = 1536 * 1024


@dataclass(frozen=True)
class PackSpec:
    enum: str
    enum_prefix: str
    source_dir: str
    file_prefix: str = ""
    native_size: tuple[int, int] | None = None
    transparent: bool = False

    def source(self, name: str) -> Path:
        return ROOT / self.source_dir / f"{self.file_prefix}{name}.png"


PACKS = {
    "sprites": PackSpec("CnSpriteId", "CN_SPR_", "art/gen/sprites", transparent=True),
    "icons": PackSpec("CnIconId", "CN_ICO_", "art/gen/icons", native_size=(32, 32),
                      transparent=True),
    "tiles": PackSpec("CnTileId", "CN_TILE_", "art/gen/tiles", "tile_", native_size=(24, 24)),
    "props": PackSpec("CnPropId", "CN_PROP_", "art/gen/props", transparent=True),
}


def enum_names(enums: dict[str, str], spec: PackSpec) -> list[str]:
    if spec.enum not in enums:
        raise ValueError(f"data_gen.h: missing enum {spec.enum}")

    names_by_id = {}
    count = None
    for member in enums[spec.enum].split(","):
        if not member.strip():
            continue
        match = re.fullmatch(r"\s*(\w+)\s*=\s*([0-9]+)\s*", member)
        if not match:
            raise ValueError(f"{spec.enum}: invalid enum member {member.strip()!r}")
        constant, value = match.groups()
        asset_id = int(value)
        if constant == f"{spec.enum}_COUNT":
            count = asset_id
        elif constant.startswith(spec.enum_prefix) and asset_id not in names_by_id:
            names_by_id[asset_id] = constant[len(spec.enum_prefix):].lower()
        else:
            raise ValueError(f"{spec.enum}: unexpected constant or duplicate ID for {constant}")

    if (count is None or not 1 <= count <= 0xFFFF
            or sorted(names_by_id) != list(range(count))
            or len(set(names_by_id.values())) != count):
        raise ValueError(f"{spec.enum}: expected unique names with IDs 0 through COUNT-1")
    return [names_by_id[asset_id] for asset_id in range(count)]


def placeholder_sizes(pack_name: str, names: list[str]) -> dict[str, tuple[int, int]]:
    """Look up dimensions for missing art whose size varies by image."""
    if pack_name == "props":
        if (ROOT / "tools/art/props.py").is_file():
            from art.props import PROPS

            return {name: (width, height) for name, width, height, _ in PROPS}
        return {}

    enemies_path = ROOT / "data/enemies.json"
    enemy_sizes = {}
    if any(name.startswith("enemy_") for name in names) and enemies_path.is_file():
        enemies = json.loads(enemies_path.read_text(encoding="utf-8"))["enemies"]
        enemy_sizes = {enemy["key"]: enemy["size"] for enemy in enemies}

    sizes = {}
    for name in names:
        # The character and boss generators use 48px and 128px square canvases.
        side = 48
        if name.startswith("boss_"):
            side = 128
        elif name.startswith("enemy_"):
            key = name[len("enemy_"):].rsplit("_", 1)[0]
            side = enemy_sizes.get(key, side)
        sizes[name] = (side, side)
    return sizes


def placeholder(size: tuple[int, int], transparent: bool) -> Image.Image:
    if transparent:
        return Image.new("RGB", size, (0, 0, 0))
    image = Image.new("RGB", size, (24, 16, 40))
    width, height = size
    ImageDraw.Draw(image).rectangle((0, 0, width - 1, height - 1), outline=(76, 48, 108))
    return image


def load_image(path: Path, spec: PackSpec) -> Image.Image:
    with Image.open(path) as source:
        if spec.native_size is not None and source.size != spec.native_size:
            width, height = spec.native_size
            raise ValueError(f"{path.relative_to(ROOT)}: expected {width}x{height}, "
                             f"got {source.width}x{source.height}")
        return source.convert("RGB")


def resolve_sources(pack_name: str, names: list[str]) -> dict[str, Path | np.ndarray]:
    spec = PACKS[pack_name]
    sources: dict[str, Path | np.ndarray] = {name: spec.source(name) for name in names}
    if pack_name == "icons":
        for name in names:
            if name.startswith("node_") and not spec.source(name).is_file():
                generated = spec.source(f"ui_{name}")
                if generated.is_file():
                    sources[name] = generated
    elif pack_name == "sprites":
        missing_players = {name for name in names if name.startswith("player_")
                           and not spec.source(name).is_file()}
        if missing_players and (ROOT / "tools/art/characters.py").is_file():
            from art.characters import build_cast

            for sprite in build_cast():
                if sprite.name in missing_players:
                    sources[sprite.name] = sprite.pixels
    return sources


def verify_pack(path: Path, count: int) -> tuple[int, int, int, int, int, int]:
    """Check the index and return packed size, decoded bytes and largest image stats."""
    with path.open("rb") as binary:
        file_size = binary.seek(0, 2)
        binary.seek(0)
        header = binary.read(HEADER.size)
        if len(header) != HEADER.size:
            raise ValueError(f"{path.name}: truncated CNPK header")
        magic, version, actual_count, index_offset, data_offset = HEADER.unpack(header)
        if magic != pack.MAGIC or version != pack.VERSION:
            raise ValueError(f"{path.name}: invalid CNPK magic or version")
        if actual_count != count:
            raise ValueError(f"{path.name}: expected {count} images, found {actual_count}")
        index_size = count * INDEX_ENTRY.size
        if (index_offset != HEADER.size or data_offset != index_offset + index_size
                or data_offset > file_size):
            raise ValueError(f"{path.name}: invalid CNPK index or data offset")
        index = binary.read(index_size)
        if len(index) != index_size:
            raise ValueError(f"{path.name}: truncated CNPK index")
        entries = list(INDEX_ENTRY.iter_unpack(index))

    for expected_id, (asset_id, _, _, _, offset, size) in enumerate(entries):
        if asset_id != expected_id:
            raise ValueError(f"{path.name}: expected index ID {expected_id}, found {asset_id}")
        if data_offset + offset + size > file_size:
            raise ValueError(f"{path.name}: image {asset_id} extends past end of pack")
    asset_id, width, height, _, _, payload_size = max(entries, key=lambda entry: entry[-1])
    decoded_bytes = sum(w * h * 2 for _, w, h, _, _, _ in entries)
    return file_size, decoded_bytes, asset_id, width, height, payload_size


def build_packs(selected: list[str], allow_missing: bool) -> int:
    header = (ROOT / "src/data/data_gen.h").read_text(encoding="utf-8")
    header = re.sub(r"/\*.*?\*/|//[^\n]*", " ", header, flags=re.DOTALL)
    blocks = re.findall(r"\btypedef\s+enum\s*\{([^{}]*)\}\s*(\w+)\s*;", header)
    enums = {name: body for body, name in blocks}
    names_by_pack = {name: enum_names(enums, PACKS[name]) for name in selected}
    sources_by_pack = {name: resolve_sources(name, names) for name, names in names_by_pack.items()}
    missing = {
        source
        for sources in sources_by_pack.values()
        for source in sources.values()
        if isinstance(source, Path) and not source.is_file()
    }
    if missing and not allow_missing:
        print(f"Missing source files ({len(missing)}):", file=sys.stderr)
        for path in sorted(missing):
            print(f"  {path.relative_to(ROOT).as_posix()}", file=sys.stderr)
        print("Use --allow-missing to build with placeholders.", file=sys.stderr)
        return 1
    if missing:
        print(f"Using placeholders for {len(missing)} missing source files.")

    output = ROOT / "res" / "packs"
    output.mkdir(parents=True, exist_ok=True)
    rows = []
    with TemporaryDirectory(prefix="chroma-packs-") as work_dir:
        staging = Path(work_dir)
        for pack_name, names in names_by_pack.items():
            spec = PACKS[pack_name]
            sources = sources_by_pack[pack_name]
            fixed_size = spec.native_size
            missing_names = [name for name in names if spec.source(name) in missing]
            variable_sizes = {}
            if missing_names and fixed_size is None:
                variable_sizes = placeholder_sizes(pack_name, missing_names)

            writer = pack.Pack()
            for name in names:
                source = sources[name]
                if isinstance(source, np.ndarray):
                    writer.add(name, source)
                    continue
                if source in missing:
                    size = fixed_size or variable_sizes.get(name, (24, 24))
                    image = placeholder(size, spec.transparent)
                else:
                    image = load_image(source, spec)
                writer.add(name, np.asarray(image))

            pack_path = staging / f"{pack_name}.pak"
            writer.write(pack_path)
            file_size, decoded_bytes, asset_id, width, height, payload_size = verify_pack(
                pack_path, len(names)
            )
            largest = f"{names[asset_id]} ({width}x{height}, {payload_size / 1024:.2f} KiB)"
            rows.append((pack_path.name, len(names), file_size, decoded_bytes, largest))

        # Publish only after every selected pack has been written and verified.
        for filename, _, _, _, _ in rows:
            (output / filename).write_bytes((staging / filename).read_bytes())

    print(f"{'Pack':<17} {'Images':>6} {'Pack bytes':>11} {'RGB565 bytes':>12}  Largest image (packed)")
    for filename, count, file_size, decoded_bytes, largest in rows:
        print(f"{filename:<17} {count:>6} {file_size:>11} {decoded_bytes:>12}  {largest}")
        if file_size > PACK_SIZE_WARNING:
            print(f"Warning: {filename} exceeds 1.5 MiB.", file=sys.stderr)
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--allow-missing", action="store_true",
                        help="use placeholders for missing source PNGs")
    parser.add_argument("--only", metavar="PACKS",
                        help=f"comma-separated pack names ({', '.join(PACKS)})")
    args = parser.parse_args()

    selected = list(PACKS)
    if args.only is not None:
        requested = {name.strip() for name in args.only.split(",")}
        unknown = requested - PACKS.keys()
        if unknown:
            parser.error(f"unknown pack name(s) in --only: {', '.join(map(repr, sorted(unknown)))}")
        selected = [name for name in PACKS if name in requested]

    try:
        return build_packs(selected, args.allow_missing)
    except (OSError, ValueError, struct.error) as error:
        print(f"Asset build failed: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
