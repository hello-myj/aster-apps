"""Rebuild device framebuffer snapshots from a console log.

The verify build streams one frozen frame as base64 `CNDUMP` log lines.
This also works on older firmware without screenshot support. Usage:

    python tools/device_frame.py build/device/console_verify.log --out build/device/frame
"""

import argparse
import base64
import re
import struct
import zlib
from pathlib import Path

LINE_RAW = 96  # must match DUMP_LINE_RAW in src/verify_dump.c

TOKEN = re.compile(
    r"CNDUMP (?:"
    r"begin id=(\d+) w=(\d+) h=(\d+) step=(\d+) bytes=(\d+) scene=(\S+) t=(\d+)"
    r"|(\d+) (\d+) "
    r"|end id=(\d+) lines=(\d+) sum=(\d+)"
    r")"
)


def parse(text):
    dumps = {}
    for match in TOKEN.finditer(text):
        if match.group(1) is not None:
            dump_id = int(match.group(1))
            dumps[dump_id] = {
                "w": int(match.group(2)),
                "h": int(match.group(3)),
                "step": int(match.group(4)),
                "total": int(match.group(5)),
                "scene": match.group(6),
                "t": int(match.group(7)),
                "lines": {},
                "end": None,
            }
        elif match.group(8) is not None:
            dump = dumps.get(int(match.group(8)))
            if dump is None:
                continue
            index = int(match.group(9))
            raw = min(LINE_RAW, dump["total"] - index * LINE_RAW)
            if raw <= 0:
                continue
            width = 4 * ((raw + 2) // 3)
            dump["lines"][index] = text[match.end():match.end() + width]
        else:
            dump = dumps.get(int(match.group(10)))
            if dump is not None:
                dump["end"] = (int(match.group(11)), int(match.group(12)))
    return dumps


def png_bytes(width, height, rgb565):
    rows = bytearray()
    for y in range(height):
        rows.append(0)
        base = y * width * 2
        for x in range(width):
            pos = base + x * 2
            value = rgb565[pos] | (rgb565[pos + 1] << 8)
            r = (value >> 11) & 31
            g = (value >> 5) & 63
            b = value & 31
            rows.extend((r * 255 // 31, g * 255 // 63, b * 255 // 31))

    def chunk(kind, data):
        return (struct.pack(">I", len(data)) + kind + data +
                struct.pack(">I", zlib.crc32(kind + data)))

    return (b"\x89PNG\r\n\x1a\n" +
            chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(bytes(rows), 9)) +
            chunk(b"IEND", b""))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--out", type=Path, required=True,
                        help="output prefix; one <prefix>_<id>.png per snapshot")
    args = parser.parse_args()

    text = args.log.read_text(encoding="utf-8", errors="replace")
    dumps = parse(text)
    if not dumps:
        print("no CNDUMP snapshots found")
        return 1

    args.out.parent.mkdir(parents=True, exist_ok=True)
    failures = 0
    for dump_id in sorted(dumps):
        dump = dumps[dump_id]
        expected_lines = (dump["total"] + LINE_RAW - 1) // LINE_RAW
        missing = [i for i in range(expected_lines) if i not in dump["lines"]]
        if missing:
            print(f"dump {dump_id}: missing {len(missing)}/{expected_lines} lines")
            failures += 1
            continue
        try:
            payload = b"".join(base64.b64decode(dump["lines"][i], validate=True)
                               for i in range(expected_lines))
        except ValueError as error:
            print(f"dump {dump_id}: base64 error: {error}")
            failures += 1
            continue
        if len(payload) != dump["total"]:
            print(f"dump {dump_id}: {len(payload)} bytes, expected {dump['total']}")
            failures += 1
            continue
        checksum = sum(payload)
        if dump["end"] and dump["end"][1] != checksum:
            print(f"dump {dump_id}: checksum {checksum} != {dump['end'][1]}")
            failures += 1
            continue
        path = args.out.with_name(f"{args.out.name}_{dump_id}.png")
        path.write_bytes(png_bytes(dump["w"], dump["h"], payload))
        print(f"dump {dump_id}: {dump['w']}x{dump['h']} step={dump['step']} "
              f"scene={dump['scene']} t={dump['t']} -> {path}")
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
