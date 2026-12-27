#!/usr/bin/env python3
"""Build the Store variants using a sibling Aster 5.0 SDK.

Build GoldMiner resources for both CPU targets and prepare Freedoom's engine,
IWAD and music as described in its README. Set ASTER_WASI_SDK, ASTER_WAMRC_RISCV
and ASTER_WAMRC_XTENSA to the local toolchains when building from source.
Run this script, then prepare-publication.py --skip-build. The original app.toml
files and standalone packages keep their own ABI and embedded-asset settings.
"""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tomllib


ROOT = Path(__file__).resolve().parents[1]
PROJECTS = ("NovelReader", "VoiceRecorder", "TidalRecords", "GraphicsBench",
            "ChromaImpact", "Freedoom", "GoldMinerParty", "PostalDrift")


def freedoom_data(project):
    data = project / "artifacts/free-data"
    wad = data / "freedoom1.wad"
    if hashlib.sha256(wad.read_bytes()).hexdigest() != (
            "7323bcc168c5a45ff10749b339960e98314740a734c30d4b9f3337001f9e703d"):
        raise ValueError("Expected the official Freedoom Phase 1 0.13.0 IWAD")
    yield wad.name, wad
    music = sorted((project / "music").glob("d_*.mp3"))
    if len(music) != 41:
        raise ValueError("Prepare all 41 Freedoom music tracks before publication")
    for song in music:
        yield "music/" + song.name, song
    for notice in ("COPYING.txt", "CREDITS.txt", "CREDITS-MUSIC.txt"):
        yield "licenses/" + notice, data / notice
    yield "licenses/MUSIC-NOTICE.md", project / "MUSIC-NOTICE.md"
    yield "licenses/FusionPixel-OFL.txt", ROOT / "PAL/port/font-sources/OFL.txt"
    yield "licenses/GPL.txt", ROOT / "LICENSE"


def validate_boards(app, variant):
    import aster_board
    from target_checks import validate_app

    names = {info.get("board_id", name): name for name, info in aster_board.hardware().items()}
    for board in variant["boards"]:
        hardware = aster_board.get_hardware(names[board], variant["target"])
        validate_app(app, hardware)
        if app.supported_boards and board not in app.supported_boards:
            raise ValueError(f"{board} is not supported by {app.id}")
        missing = set(app.requires) - set(hardware["capabilities"])
        if missing:
            raise ValueError(f"{board} lacks {missing} required by {app.id}")
        panel = hardware["display"]
        size = [panel["width"], panel["height"]]
        if size not in variant["screens"] and size[::-1] not in variant["screens"]:
            raise ValueError(f"{board} screen size does not match {app.id}")


def build_variant(project, config, variant):
    import build
    import aster_board
    from target_checks import validate_app
    from verify_ast import check

    target = variant["target"]
    compiler = aster_board.get(target)
    source = project
    resources = []
    compiled = None
    if project.name == "GoldMinerParty":
        # The game needs different cache sizes, layouts and graphics for S3 and P4.
        subprocess.run([sys.executable, project / "tools/build.py", "--target", target,
                        "--reuse-assets"], cwd=project, check=True)
        source = project / "build/configured" / target
        tree = project / "dist" / target / "resources"
        compiled = tree.parent / (config["id"] + ".ast")
        resources = [(f.relative_to(tree).as_posix(), f) for f in sorted(tree.rglob("*")) if f.is_file()]
        if not (tree / "assets/game.gma").is_file():
            raise ValueError("GoldMinerParty graphics are missing")
    elif project.name == "Freedoom":
        resources = list(freedoom_data(project))

    app = build.App(source)
    if app.id != config["id"]:
        raise ValueError("Store and application IDs differ")
    app.target = compiler
    validate_app(app, compiler)
    validate_boards(app, variant)
    if compiled and app.assets:
        raise ValueError("Prebuilt Store packages must keep assets in the resource tree")
    if "resources" in variant:
        # The installer reads the AST into RAM. Transfer large assets separately.
        resources.extend(build.collect_assets(app))
        app.assets = []
        if not resources:
            raise ValueError("Expected external resources")
    elif resources:
        raise ValueError("Missing Store resource directory")

    build.BUILD_ROOT = project / "build/market" / target
    build.OUT_DIR = project / "dist/market" / target
    if compiled:
        # The game's build already emitted the native, resource-free package.
        build.OUT_DIR.mkdir(parents=True, exist_ok=True)
        package = build.OUT_DIR / compiled.name
        shutil.copyfile(compiled, package)
    else:
        package = build.build_app(app, True, compiler["aot_target"])
    if package != project / variant["package"]:
        raise ValueError("Unexpected Store package path")
    manifest = check(package, board=target)
    if manifest["id"] != app.id or not manifest.get("aot_sha256") or manifest["version"] != app.version:
        raise ValueError("Expected an AOT package with the current version")
    if resources:
        dest = build.OUT_DIR / "resources"
        if dest != project / variant["resources"]:
            raise ValueError("Unexpected Store resource path")
        names = set()
        for name, src in resources:
            if (name in names or not src.is_file() or src.is_symlink() or not src.stat().st_size
                    or not (dest / name).resolve().is_relative_to(dest.resolve())):
                raise ValueError(f"Missing, duplicate or invalid asset: {name}")
            names.add(name)
            out = dest / name
            out.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(src, out)
        if names != {f.relative_to(dest).as_posix() for f in dest.rglob("*") if f.is_file()}:
            raise ValueError(f"Unexpected files in {dest}, check stale outputs")
    print("Store:", package, len(resources), "external resources", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("projects", nargs="*")
    parser.add_argument("--sdk", type=Path, default=os.environ.get("ASTER_SDK", ROOT.parent / "aster-sdk"))
    args = parser.parse_args()
    sdk = args.sdk.resolve()
    sys.path.insert(0, str(sdk / "tools"))
    os.environ["ASTER_SDK"] = str(sdk)
    default = os.environ.get("ASTER_WAMRC", "")
    for name in args.projects or PROJECTS:
        if name not in PROJECTS:
            parser.error(f"Unknown Store project: {name}")
        project = ROOT / name
        config = tomllib.loads((project / "store.toml").read_text(encoding="utf-8"))
        for variant in config["variants"]:
            compiler = os.environ.get("ASTER_WAMRC_" + variant["target"].upper(), default)
            if compiler:
                os.environ["ASTER_WAMRC"] = compiler
            else:
                os.environ.pop("ASTER_WAMRC", None)
            build_variant(project, config, variant)


if __name__ == "__main__":
    main()
