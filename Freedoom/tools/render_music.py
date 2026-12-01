"""Render Freedoom's MIDI lumps to compact MP3s with FluidSynth and FFmpeg."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import re
import struct
import subprocess
import tempfile


PROJECT = Path(__file__).resolve().parents[1]
DEFAULT_WAD = PROJECT / "artifacts/free-data/freedoom1.wad"
RATE = 24000


def tracks(wad: bytes) -> dict[str, bytes]:
    if len(wad) < 12:
        raise ValueError("Truncated Freedoom WAD header")
    magic, count, offset = struct.unpack_from("<4sII", wad)
    if magic != b"IWAD" or offset > len(wad) or count > (len(wad) - offset) // 16:
        raise ValueError("Invalid Freedoom IWAD directory")

    result = {}
    for position, size, raw_name in struct.iter_unpack("<II8s", wad[offset:offset + count * 16]):
        name = raw_name.rstrip(b"\0")
        if not name.startswith(b"D_"):
            continue
        if not re.fullmatch(rb"D_[A-Z0-9_]{1,6}", name) or position > len(wad) or size > len(wad) - position:
            raise ValueError(f"Invalid music lump {raw_name!r}")
        midi = wad[position:position + size]
        if not midi.startswith(b"MThd"):
            raise ValueError(f"Music lump {raw_name!r} does not contain MIDI")
        result[name.decode("ascii").lower()] = midi
    if not result:
        raise ValueError("No MIDI tracks found in the WAD")
    return result


def is_windows_path(value: str) -> bool:
    return value.startswith("\\\\") or bool(re.match(r"^[A-Za-z]:", value))


def wsl_path(value: str, launcher: list[str]) -> str:
    if not launcher or not is_windows_path(value):
        return value
    # Forward slashes avoid sending Windows separator escaping through WSL.
    return subprocess.check_output([*launcher, "wslpath", "-a", value.replace("\\", "/")],
                                   text=True).strip()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--wad", type=Path, default=DEFAULT_WAD)
    parser.add_argument("--soundfont", required=True, help="Free General MIDI SF2, e.g. TimGM6mb.sf2")
    parser.add_argument("--fluidsynth", default="fluidsynth", help="Executable or WSL wrapper")
    parser.add_argument("--ffmpeg", default="ffmpeg")
    parser.add_argument("--wsl-distro", default="Ubuntu-22.04", help="WSL distribution on Windows")
    parser.add_argument("--output", type=Path, default=PROJECT / "music")
    parser.add_argument("--jobs", type=int, default=min(4, os.cpu_count() or 1))
    args = parser.parse_args()
    if not 1 <= args.jobs <= 16:
        parser.error("--jobs must be between 1 and 16")

    data = tracks(args.wad.read_bytes())
    launcher = ["wsl", "-d", args.wsl_distro, "--exec"] if os.name == "nt" else []
    soundfont = wsl_path(args.soundfont, launcher)
    synth = wsl_path(args.fluidsynth, launcher)
    ffmpeg = wsl_path(args.ffmpeg, launcher)
    args.output.mkdir(parents=True, exist_ok=True)
    print(f"Rendering {len(data)} Freedoom MIDI tracks at {RATE} Hz", flush=True)

    with tempfile.TemporaryDirectory(prefix="render-", dir=args.output) as tmp:
        source_dir = Path(tmp).resolve()
        command_dir = wsl_path(str(source_dir), launcher)

        def render(item: tuple[str, bytes]) -> int:
            name, midi = item
            (source_dir / f"{name}.mid").write_bytes(midi)
            base = f"{command_dir}/{name}"
            subprocess.run([*launcher, synth, "-n", "-i", "-q", "-g", "0.45", "-r", str(RATE),
                            "-F", base + ".wav", "-T", "wav", soundfont, base + ".mid"], check=True)
            subprocess.run([*launcher, ffmpeg, "-nostdin", "-hide_banner", "-loglevel", "error",
                            "-i", base + ".wav", "-map_metadata", "-1", "-ac", "1", "-ar", str(RATE),
                            "-c:a", "libmp3lame", "-b:a", "48k", base + ".mp3"], check=True)
            mp3 = source_dir / f"{name}.mp3"
            size = mp3.stat().st_size
            print(f"{name}.mp3 {size:,} bytes", flush=True)
            return size

        with ThreadPoolExecutor(max_workers=args.jobs) as workers:
            total = sum(workers.map(render, sorted(data.items())))
        if total > 62 * 1024 * 1024:
            raise ValueError(f"Music bundle exceeds the local deployment budget: {total} bytes")
        for name in sorted(data):
            (source_dir / f"{name}.mp3").replace(args.output / f"{name}.mp3")
    print(f"All {len(data)} tracks rendered, {total:,} bytes", flush=True)


if __name__ == "__main__":
    main()
