"""Build and verify the redistributable AST from the checked-in resources."""
import os
from pathlib import Path
import shutil
import subprocess
import sys

project = Path(__file__).resolve().parents[1]


def run():
    env = os.environ.copy()
    env.setdefault("PYTHONUTF8", "1")
    sdk = Path(env.get("ASTER_SDK", project.parents[1] / "aster-sdk")).resolve()
    exe = "aster.exe" if os.name == "nt" else "aster"
    if (sdk / exe).is_file():
        command = [str(sdk / exe)]
    elif (sdk / "tools/aster.py").is_file():
        command = [sys.executable, str(sdk / "tools/aster.py")]
        if os.name == "nt":
            cache = sdk / "build/windows-downloads"
            wasi = cache / "wasi-sdk-app"
            aot = cache / "wamrc-riscv-aster-llvm18/wamrc.exe"
            if (wasi / "bin/clang.exe").is_file():
                env.setdefault("ASTER_WASI_SDK", str(wasi))
            if aot.is_file() and not env.get("ASTER_WAMRC_WSL"):
                env.setdefault("ASTER_WAMRC", str(aot))
    elif shutil.which(exe):
        command = [exe]
    else:
        raise SystemExit("Set ASTER_SDK to the Aster SDK checkout or install the aster CLI.")
    out = "dist/riscv/osptek-p4/aster.postaldrift.ast"
    for arguments in (["build", ".", "--target", "riscv", "--hardware", "osptek-p4", "--aot"],
                      ["verify", out, "--target", "riscv"]):
        subprocess.run(command + arguments, cwd=project, env=env, check=True)


if __name__ == "__main__":
    run()
