"""Send optional shell commands and then record the device console for N seconds.

The device exposes logs, shell and file transfer on one shared UART, so a
second reader would steal bytes. This keeps a single connection open for
"send commands, then watch" so the first startup lines are not lost.
"""

import argparse
import os
from pathlib import Path
import sys
import time

sdk = Path(os.environ.get("ASTER_SDK") or Path(__file__).resolve().parents[3] / "aster-sdk")
sys.path.insert(0, str(sdk / "tools"))
from aster_send import open_serial  # noqa: E402


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True)
    parser.add_argument("--seconds", type=float, default=20.0)
    parser.add_argument("--out", type=Path)
    parser.add_argument("--cmd", action="append", default=[],
                        help="shell command to send before watching")
    parser.add_argument("--gap", type=float, default=0.4,
                        help="seconds to wait after each command")
    parser.add_argument("--quiet", action="store_true")
    args = parser.parse_args()

    chunks = []
    with open_serial(args.port, timeout=0.2, write_timeout=5) as link:
        link.write(b"\x03\n")
        time.sleep(0.3)
        link.reset_input_buffer()
        for command in args.cmd:
            link.write((command + "\n").encode("utf-8"))
            link.flush()
            time.sleep(args.gap)
        deadline = time.monotonic() + args.seconds
        while time.monotonic() < deadline:
            data = link.read(4096)
            if data:
                chunks.append(data)

    text = b"".join(chunks).decode("utf-8", errors="replace")
    if args.out:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(text, encoding="utf-8")
    if not args.quiet:
        sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
