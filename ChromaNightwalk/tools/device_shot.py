"""Save a device screenshot with time for a full frame over the serial port."""

import argparse
import os
from pathlib import Path
import sys

sdk = Path(os.environ.get("ASTER_SDK") or Path(__file__).resolve().parents[3] / "aster-sdk")
sys.path.insert(0, str(sdk / "tools"))
import screenshot


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--page", choices=("home", "apps"))
    args = parser.parse_args()

    try:
        width, height, raw = screenshot.capture(args.port, args.page, timeout=240)
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_bytes(screenshot.png_bytes(width, height, raw))
    except Exception as error:
        print(error, file=sys.stderr)
        return 1

    print(f"{width}x{height} {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
