#!/usr/bin/env python3
"""Check local P4C5 AOT packages against their source manifests and SDK 5."""
import argparse
import hashlib
import os
from pathlib import Path
import struct
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[2]


def check_package(project, directory):
    import aster_board
    import build
    import target_checks
    import verify_ast
    from aot_memory import require_interruptible_unshared

    board = aster_board.get_hardware("osptek-p4", "riscv")
    app = build.App(ROOT / project)
    path = directory / (app.id + ".ast")
    manifest = verify_ast.check(path, board="riscv")
    target_checks.validate_manifest(manifest, board)
    assert manifest["id"] == app.id and manifest["version"] == app.version, project
    assert manifest["abi"] == {"target": app.abi, "min": app.abi_min} == {
        "target": "5.0.0", "min": "5.0"
    }, project
    for key in ("permissions", "requires", "supported_boards", "file_types"):
        assert manifest.get(key, []) == getattr(app, key), f"{project}: stale {key}"
    assert manifest.get("input_method", False) == app.input_method, f"{project}: stale input_method"
    assert set(app.requires) <= set(board["capabilities"]), project
    assert not app.supported_boards or board["board_id"] in app.supported_boards, project

    raw = path.read_bytes()
    wo, wl, ao, al = struct.unpack_from("<IIII", raw, 20)
    assert al and manifest.get("aot_sha256"), f"{project}: missing AOT"
    with tempfile.TemporaryDirectory() as temp:
        aot = Path(temp) / "app.aot"
        aot.write_bytes(raw[ao:ao + al])
        require_interruptible_unshared(aot)
    imports, exports = verify_ast.wasm_io_symbols(raw[wo:wo + wl])
    domains = sorted(name for _, name, _ in imports if name.startswith("aster_"))
    assert domains and set(domains) <= set(aster_board.API["domains"]), project
    for capability, permission, domain in (
        ("audio-in", "mic", "aster_media_call"),
        ("camera", "camera", "aster_hw_call"),
        ("websocket", "net", "aster_net_call"),
        ("http", "net", "aster_net_call"),
    ):
        if capability in app.requires:
            assert permission in app.permissions, f"{project}: missing {permission} permission"
            assert domain in domains, f"{project}: missing {domain}"

    memory = manifest["memory"]
    if memory.get("max") and memory["max"] - memory["initial"] <= 65536:
        assert "__aster_event_slot" in exports, f"{project}: missing event slot"
    return dict(project=project, package=path.name, id=app.id, version=app.version,
                abi=manifest["abi"], target=manifest["target_id"], permissions=app.permissions,
                aot_bytes=al, wasm_bytes=wl, domains=domains, sha256=hashlib.sha256(raw).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("projects", nargs="+", help="app directories relative to this repository")
    parser.add_argument("--packages", required=True, type=Path, help="directory containing the ASTs")
    parser.add_argument("--sdk", type=Path, default=os.environ.get("ASTER_SDK", ROOT.parent / "aster-sdk"))
    args = parser.parse_args()
    sys.path.insert(0, str(args.sdk.resolve() / "tools"))
    sys.path.insert(1, str(ROOT))
    import aster_board
    from StoreServer.server import ABI_MAJOR, FEATURES, PERMISSIONS
    assert int(aster_board.API["abi"].split(".")[0]) == ABI_MAJOR
    assert aster_board.API["feature_bits"] == FEATURES, "Store capability bits differ from SDK"
    assert set(aster_board.API["permissions"]) == PERMISSIONS, "Store permissions differ from SDK"
    for project in args.projects:
        check_package(project, args.packages)


if __name__ == "__main__":
    main()
