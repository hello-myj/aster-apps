"""Build an auto-exiting benchmark without changing the interactive package."""
from pathlib import Path
import argparse
import json
import os
import subprocess
import sys

app = Path(__file__).resolve().parent.parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--sdk", type=Path, default=os.environ.get("ASTER_SDK"), required="ASTER_SDK" not in os.environ)
args = parser.parse_args()
target = Path(os.environ.get("ASTER_WORKSPACE", app.parent / "build" / "nes")).resolve() / "bench"
target.mkdir(parents=True, exist_ok=True)
sources = [str(app / name) for name in ("src/nes.c", "src/demo.c", "tests/bench.c")]
(target / "app.toml").write_text(f"""
[app]
id = "aster.nes"
name = "NES Bench"
version = "0.1.0"
abi = "5.0.0"
abi_min = "5.0"
supported_boards = ["osptek-p4-st7102"]
requires = ["display"]
sources = {json.dumps(sources)}
aot = true
optimize = "O3"
stack = 16384
initial_memory = 327680
max_memory = 1048576
heap = 655360
""", encoding="utf-8")
subprocess.run(
    [sys.executable, str(args.sdk / "tools/build.py"), str(target), "--target", "riscv", "--aot"],
    env={**os.environ, "ASTER_WORKSPACE": str(target)},
    check=True,
)
