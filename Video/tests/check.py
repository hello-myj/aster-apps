# SPDX-License-Identifier: GPL-3.0-or-later
"""Exercise the packaged ABI 5 guest using only locally generated silent bars."""
from argparse import ArgumentParser
from pathlib import Path
import os
import re
import subprocess

TESTS = Path(__file__).resolve().parent
OUT = TESTS.parents[1] / "build" / "video"
PKG = OUT / "dist" / "riscv" / "aster.video.ast"
COLORS = [bytes(rgb) for rgb in [(235, 42, 14), (22, 208, 63), (22, 58, 236), (255, 221, 63)]]


def encode(ffmpeg, width, height, frames, fps=10, refs=1, profile="baseline"):
    """Four stripes with a moving white rectangle over a dark footer."""
    stripe = b"".join(c * (width // 4) for c in COLORS)
    raw = bytearray()
    for i in range(frames):
        raw.extend(stripe * (height - 24))
        x = i * 12 % (width - 16)
        raw.extend((b"\0\0\0" * x + b"\xff\xff\xff" * 16 +
                    b"\0\0\0" * (width - x - 16)) * 24)
    return subprocess.run([
        ffmpeg, "-hide_banner", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24",
        "-video_size", f"{width}x{height}", "-framerate", str(fps), "-i", "pipe:0", "-an",
        "-c:v", "libx264", "-pix_fmt", "yuv420p", "-threads", "1", "-profile:v", profile,
        "-x264-params", f"ref={refs}:keyint=6:min-keyint=6:bframes=0:scenecut=0:repeat-headers=1:aud=1",
        "-f", "h264", "pipe:1",
    ], input=raw, capture_output=True, check=True).stdout


def main():
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("--sdk", type=Path, required=True, help="ABI 5 SDK checkout")
    cli.add_argument("--sim", type=Path, required=True, help="ABI 5 simulator checkout")
    cli.add_argument("--ffmpeg", default=os.getenv("FFMPEG", "ffmpeg"))
    args = cli.parse_args()
    clips = OUT / "fixtures"
    clips.mkdir(parents=True, exist_ok=True)
    sdk = args.sdk.resolve()
    clang = Path(os.environ["ASTER_WASI_SDK"]) / "bin" / ("clang.exe" if os.name == "nt" else "clang")
    subprocess.run([
        clang, "--target=wasm32-unknown-unknown", "-O2", "-ffunction-sections", "-fdata-sections",
        "-ffreestanding", "-nostdlib", "-I", OUT / "include", "-I", sdk / "lib/aster", "-I", sdk / "include",
        TESTS / "decoder.c", sdk / "lib/aster/crt.c", OUT / "libaster_video.a",
        "-Wl,--gc-sections,--no-entry,--export=test_buffer,--export=test_decode",
        "-Wl,--initial-memory=2097152,--max-memory=2097152", "-o", OUT / "decoder.wasm",
    ], check=True)
    data = encode(args.ffmpeg, 160, 90, 12)
    (clips / "bars.h264").write_bytes(data)
    (clips / "limit.264").write_bytes(encode(args.ffmpeg, 480, 320, 4, 15, 3))
    (clips / "wide.h264").write_bytes(encode(args.ffmpeg, 496, 320, 1))
    (clips / "main.h264").write_bytes(encode(args.ffmpeg, 160, 96, 1, profile="main"))
    (clips / "fraction.h264").write_bytes(encode(args.ffmpeg, 320, 240, 30, "30000/1001"))
    # Cut through the first IDR rather than at a valid picture boundary.
    first = re.search(rb"\x00\x00\x01\x65", data).end()
    (clips / "cut.h264").write_bytes(data[:first + 12])
    (clips / "bad.h264").write_bytes(b"\x00\x00\x01\x67\x42\0")
    (clips / "large.h264").write_bytes(b"\x00\x00\x01\x06" + b"\x55" * 131072)
    subprocess.run(["node", TESTS / "sim.cjs", args.sim.resolve(), PKG, clips], check=True)


if __name__ == "__main__":
    main()
