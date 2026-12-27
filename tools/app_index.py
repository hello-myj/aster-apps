#!/usr/bin/env python3
"""Generate or check the public first-party project index from tracked manifests."""
import argparse
from pathlib import Path
import subprocess
import tomllib

ROOT = Path(__file__).resolve().parents[1]
INDEX = ROOT / "docs/app-index.zh-CN.md"


def render():
    rows = [
        "# 应用版本与构建目标", "",
        "表中版本来自各项目的 `app.toml`，CPU 列列出 `store.toml` 的原生构建变体。"
        "没有商城变体的项目按各自手册构建。实际可下载范围由[ABI 5 发布清单]"
        "(https://github.com/hello-myj/aster-releases/blob/main/publication-abi5.json)和设备能力决定。", "",
        "| 工程 | 应用 ID | 版本 | 目标 ABI | 最低 ABI | CPU |",
        "| --- | --- | --- | --- | --- | --- |",
    ]
    names = subprocess.check_output(["git", "ls-files", "-z", "*/app.toml"], cwd=ROOT)
    for name in sorted(names.decode().split("\0")):
        if name.count("/") != 1:
            continue
        project = name.split("/")[0]
        directory = ROOT / project
        manifest = tomllib.loads((ROOT / name).read_text("utf-8-sig"))
        app = manifest["app"]
        store = directory / "store.toml"
        if store.is_file():
            spec = tomllib.loads(store.read_text("utf-8-sig"))
            if spec["id"] != app["id"]:
                raise ValueError(f"{project} store and package IDs differ")
            targets = sorted({v["target"] for v in spec["variants"] if v["target"] != "wasm"})
            cpu = " / ".join(targets)
        else:
            cpu = "按工程配置"
        if not (directory / "README.md").is_file():
            raise ValueError(f"Missing {project}/README.md")
        rows.append(f'| [{project}](../{project}/README.md) | `{app["id"]}` | {app["version"]} | '
                    f'{app["abi"]} | {app["abi_min"]} | {cpu} |')
    if len(rows) == 6:
        raise ValueError("No tracked application manifests")
    return "\n".join(rows) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()
    expected = render()
    if args.write:
        INDEX.write_text(expected, encoding="utf-8", newline="\n")
    elif not INDEX.exists() or INDEX.read_text("utf-8") != expected:
        parser.error("Refresh application versions with python tools/app_index.py --write")
    print("Verified project index", INDEX.relative_to(ROOT))


if __name__ == "__main__":
    main()
