#!/usr/bin/env python3
"""Cross-check res/audio/ against the names the game actually references.

Parses k_music_paths / k_cue_paths out of src/platform_aster.c and verifies
every referenced asset exists with the expected format and size limits.

Usage:  python tools/audio/verify_assets.py
Exit code 0 = all checks passed.
"""

from __future__ import annotations

import os
import re
import sys
import wave

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SRC = os.path.join(ROOT, "src", "platform_aster.c")
ASSETS = os.path.join(ROOT, "res", "audio")

SR = 22050
MAX_WAV_BYTES = 64 * 1024
MAX_SECONDS = 1.4


def referenced_paths(var: str) -> list[str]:
    with open(SRC, "r", encoding="utf-8") as f:
        text = f.read()
    m = re.search(var + r"\[\]\s*=\s*\{(.*?)\};", text, re.S)
    if not m:
        return []
    return re.findall(r'"([^"]+)"', m.group(1))


def main() -> int:
    music = referenced_paths("k_music_paths")
    cues = referenced_paths("k_cue_paths")
    problems: list[str] = []

    if len(music) != 9:
        problems.append(f"expected 9 music paths in source, found {len(music)}")
    if len(cues) != 13:
        problems.append(f"expected 13 cue paths in source, found {len(cues)}")

    print("== BGM ==")
    for rel in music:
        name = os.path.basename(rel)
        path = os.path.join(ASSETS, name)
        if not os.path.isfile(path):
            problems.append(f"missing BGM: {rel}")
            print(f"  {name:<18} MISSING")
            continue
        size = os.path.getsize(path)
        with open(path, "rb") as f:
            blob = f.read(65536)
        # MP3 = optional ID3v2 tag, then MPEG audio frames (0xFF Ex/Fx).
        has_id3 = blob[:3] == b"ID3"
        body = blob[3:] if has_id3 else blob
        has_frame = any(body[i] == 0xFF and (body[i + 1] & 0xE0) == 0xE0 for i in range(len(body) - 1))
        if not has_frame:
            problems.append(f"{name}: no MPEG audio frame sync found")
        print(f"  {name:<18} {size:>9} bytes  id3={has_id3} frame_sync={has_frame}")

    print("== SFX ==")
    for rel in cues:
        name = os.path.basename(rel)
        path = os.path.join(ASSETS, name)
        if not os.path.isfile(path):
            problems.append(f"missing SFX: {rel}")
            print(f"  {name:<18} MISSING")
            continue
        size = os.path.getsize(path)
        with wave.open(path, "rb") as w:
            ch, sw, fr, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
            dur = n / fr
        ok = (ch == 1 and sw == 2 and fr == SR and dur <= MAX_SECONDS and size <= MAX_WAV_BYTES)
        if not ok:
            problems.append(
                f"{name}: ch={ch} width={sw} rate={fr} dur={dur:.3f} size={size}")
        print(f"  {name:<18} {size:>6} B  {ch}ch/{sw * 8}bit/{fr}Hz  {dur:.3f}s  "
              f"{'OK' if ok else 'FAIL'}")

    expected = {os.path.basename(p) for p in music + cues}
    extra = sorted(f for f in os.listdir(ASSETS) if f not in expected)
    if extra:
        print("== EXTRA FILES (not referenced by the game) ==")
        for f in extra:
            print(f"  {f}")

    print()
    if problems:
        print("FAILED:")
        for p in problems:
            print(f"  - {p}")
        return 1
    print(f"OK: {len(music)} MP3 + {len(cues)} WAV verified against {os.path.relpath(SRC, ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
