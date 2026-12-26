# SPDX-License-Identifier: GPL-3.0-or-later
"""Build the pinned, fixed point libopus archive for the Aster wasm32 target."""
from argparse import ArgumentParser
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import os
from pathlib import Path
import subprocess
import tarfile
import urllib.request

ROOT = Path(__file__).resolve().parents[2] / "build" / "xiaozhi"
RELEASE = "opus-1.5.2"
SHA256 = "65c1d2f78b9f2fb20082c38cbe47c951ad5839345876e46941612ee87f9a7ce1"
SOURCE = ROOT / RELEASE

# The Aster toolchain ships Clang's freestanding headers, without a WASI
# runtime. Provide only the declarations needed by the integer codec build.
HEADERS = {
    "stdlib.h": """#include <stddef.h>
void *malloc(size_t);
void *realloc(void *, size_t);
void free(void *);
#define abs __builtin_abs
""",
    "string.h": """#include <stddef.h>
#define memcpy __builtin_memcpy
#define memmove __builtin_memmove
#define memset __builtin_memset
int memcmp(const void *, const void *, size_t);
""",
    "assert.h": "#define assert(x) ((void)0)\n",
    "math.h": "#define lrintf __builtin_lrintf\n",
    "stdio.h": "",
}


def files():
    for name in ("opus", "silk", "celt"):
        makefile = (SOURCE / f"{name}_sources.mk").read_text()
        for row in makefile.replace("\\\n", " ").splitlines():
            key, _, paths = row.partition("=")
            if key.strip() in ("OPUS_SOURCES", "SILK_SOURCES", "SILK_SOURCES_FIXED", "CELT_SOURCES"):
                yield from paths.split()


def main():
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("--archive", type=Path, default=ROOT / f"{RELEASE}.tar.gz")
    cli.add_argument("--download", action="store_true", help="fetch missing Xiph release via HTTPS")
    args = cli.parse_args()
    ROOT.mkdir(parents=True, exist_ok=True)
    if not args.archive.is_file() and args.download:
        url = f"https://downloads.xiph.org/releases/opus/{RELEASE}.tar.gz"
        with urllib.request.urlopen(url, timeout=60) as response:
            args.archive.write_bytes(response.read())
    if not args.archive.is_file():
        cli.error(f"Missing {args.archive}. Use --archive PATH or --download.")
    if sha256(args.archive.read_bytes()).hexdigest() != SHA256:
        cli.error("libopus release checksum mismatch")
    with tarfile.open(args.archive) as tar:
        tar.extractall(ROOT, filter="data")
    if (SOURCE / "COPYING").read_text() != (Path(__file__).resolve().parents[1] / "OPUS-LICENSE.txt").read_text():
        cli.error("libopus license differs from the bundled notice")
    tools = Path(os.environ["ASTER_WASI_SDK"]) / "bin"
    suffix = ".exe" if os.name == "nt" else ""
    includes = ROOT / "freestanding"
    includes.mkdir(exist_ok=True)
    for name, content in HEADERS.items():
        (includes / name).write_text(content)
    objects = ROOT / "objects"
    objects.mkdir(exist_ok=True)

    def compile_source(name):
        out = objects / (name.replace("/", "_") + ".o")
        subprocess.run([
            tools / ("clang" + suffix), "--target=wasm32-unknown-unknown", "-O3",
            "-ffreestanding", "-fvisibility=hidden", "-ffunction-sections", "-fdata-sections",
            "-DOPUS_BUILD", "-DFIXED_POINT=1", "-DDISABLE_FLOAT_API", "-DVAR_ARRAYS",
            "-DNDEBUG", "-DHAVE_LRINTF", '-DPACKAGE_VERSION="1.5.2"', "-I", includes, "-Iinclude",
            "-Icelt", "-Isilk", "-Isilk/fixed", "-I.", "-c", name, "-o", out,
        ], cwd=SOURCE, check=True)
        return out

    with ThreadPoolExecutor(max_workers=6) as pool:
        objects_list = list(pool.map(compile_source, files()))
    archive = ROOT / "libopus.a"
    subprocess.run([tools / ("llvm-ar" + suffix), "rcs", archive, *objects_list], check=True)
    print(f"{RELEASE} {len(objects_list)} objects -> {archive}")


if __name__ == "__main__":
    main()
