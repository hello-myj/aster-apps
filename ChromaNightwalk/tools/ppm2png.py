"""Convert host snapshots (PPM) to PNG so they can be inspected.

    python tools/ppm2png.py build/host/shot.ppm [more.ppm ...]
"""

from __future__ import annotations

import sys
from pathlib import Path

from PIL import Image


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    for name in sys.argv[1:]:
        path = Path(name)
        out = path.with_suffix(".png")
        Image.open(path).save(out)
        print(out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
