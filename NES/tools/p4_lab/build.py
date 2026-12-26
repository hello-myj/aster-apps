"""Build the two lab-only clients alongside the standalone AOT benchmark."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

here = Path(__file__).resolve().parent
app = here.parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--sdk", type=Path, required=True)
args = parser.parse_args()
sdk = args.sdk.resolve()
base = Path(os.environ.get("ASTER_WORKSPACE", app.parent / "build/nes")).resolve()
out = base / "p4_lab"
for mode in ("native", "hybrid"):
    project = out / mode
    project.mkdir(parents=True, exist_ok=True)
    sources = [here / "guest.c"]
    if mode == "hybrid":
        sources.extend([app / "src/nes.c", app / "src/demo.c"])
    (project / "app.toml").write_text(f"""[app]
id = "aster.nes.lab.{mode}"
name = "NES Lab {mode}"
version = "0.1.0"
supported_boards = ["osptek-p4-st7102"]
requires = ["display"]
sources = {json.dumps(list(map(str, sources)))}
optimize = "O3"
stack = 16384
initial_memory = 327680
max_memory = 1572864
heap = 655360

[build]
defines = {json.dumps(["NATIVE_MARKER"] if mode == "native" else [])}
""", encoding="utf-8")
    subprocess.run([sys.executable, str(sdk / "tools/build.py"), "--target", "riscv", "--aot",
                    str(project)], env={**os.environ, "ASTER_WORKSPACE": str(out)}, check=True)
