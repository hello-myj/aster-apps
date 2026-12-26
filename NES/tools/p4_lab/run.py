"""Run the three modes on an idle P4C5 with the local comparison image."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import secrets
import statistics
import sys
import time
import zlib

from serial.tools.list_ports import comports


def require(value, message):
    if not value:
        raise RuntimeError(message)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", required=True, type=Path)
    parser.add_argument("--workspace", required=True, type=Path)
    parser.add_argument("--usb-serial", required=True)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--aot-only", action="store_true",
                        help="Measure only the standalone client without a native lab core")
    args = parser.parse_args()
    require(1 <= args.runs <= 10, "runs must be 1..10")
    sys.path.insert(0, str(args.sdk.resolve() / "tools"))
    from aster_send import _probe, open_serial, send_file
    import aster_board
    from deploy import shell_command
    from verify_ast import check

    target = aster_board.get("riscv")
    packages = {"native": "aster.nes.lab.native", "aot": "aster.nes",
                "hybrid": "aster.nes.lab.hybrid"}
    if args.aot_only:
        packages = {"aot": packages["aot"]}
    paths = {}
    for mode, ident in packages.items():
        subdir = "bench" if mode == "aot" else "p4_lab"
        path = args.workspace / subdir / "dist/riscv" / (ident + ".ast")
        m = check(path, board="riscv")
        require(m["id"] == ident and m["supported_boards"] == ["osptek-p4-st7102"]
                and m["abi"]["target"] == "5.0.0" and not m.get("permissions"), "wrong package")
        paths[ident] = path
    devices = [p for p in comports() if (p.vid, p.pid, p.serial_number) ==
               (0x1a86, 0x55d3, args.usb_serial)]
    require(len(devices) == 1, "select one CH343 bridge")
    port = devices[0].device
    args.output.mkdir(parents=True, exist_ok=False)
    rows = []
    with (open_serial(port, timeout=0.1, write_timeout=5) as link,
          (args.output / "serial.log").open("x", encoding="utf-8") as log):
        def save(t):
            log.write(t)
            log.flush()
            return t

        def check_board():
            pong = _probe(link) or ""
            if not pong:
                time.sleep(4)
                pong = _probe(link) or ""
            save(pong + "\n")
            require({"board=osptek-p4-st7102", "target=riscv", "abi=5.0", "sd=1",
                     "drop=crc32", "product=aster"} <= set(pong.split()), "unexpected board")

        def sh(command):
            return save(shell_command(port, command, 16, connection=link))

        def apps():
            state = sh("aster app list")
            require("APP command result=0" in state and not re.search(r"state=[12]\b", state),
                    "application worker busy")
            return set(re.findall(r"(?m)^([\w.-]+) \| ", state))

        def run(mode):
            ident = packages[mode]
            check_board()
            reply = sh("aster app start " + ident)
            require("started " + ident in reply, "launch failed")
            deadline = time.monotonic() + 55
            while "finished, result=" not in reply and time.monotonic() < deadline:
                reply += save(link.read(4096).decode(errors="replace"))
                require("ESP-ROM:" not in reply and "Guru Meditation" not in reply, "board reset")
            require(("runtime: AOT ready:" in reply) == (mode != "native"), "wrong execution mode")
            require("APP " + ident + " finished, result=0" in reply, "unexpected exit")
            match = re.search(r"nes PASS frames=240 core_ms=(\d+) present_ms=(\d+) elapsed_ms=(\d+)"
                              r" fps=([0-9.]+) hash=e708183b", reply)
            require(match, "missing metrics or wrong final frame")
            row = {"mode": mode, "core_ms": int(match[1]), "present_ms": int(match[2]),
                   "elapsed_ms": int(match[3]), "reported_fps": float(match[4])}
            rows.append(row)
            print(row, flush=True)
            (args.output / "runs.json").write_text(json.dumps(rows, indent=2) + "\n")
            time.sleep(0.6)

        check_board()
        before = apps()
        require(before.isdisjoint(paths), "existing application IDs must be preserved")
        uploads = {}
        attempted = set()
        try:
            for ident, path in paths.items():
                check_board()
                data = path.read_bytes()
                remote = "/SD:/aster/install/" + secrets.token_hex(12) + ".ast"
                save(f"\n{ident} {remote} {len(data)} {zlib.crc32(data):08x} "
                     f"{hashlib.sha256(data).hexdigest()}\n")
                require(send_file(port, path, remote, target=target, connection=link) == "OK",
                        "transfer failed")
                uploads[remote] = (len(data), zlib.crc32(data))
                attempted.add(ident)
                require("installed OK" in sh("aster app install " + remote), "install failed")
            sh("mem-dump")
            modes = list(packages)
            for i in range(args.runs):
                first = i % len(modes)
                for mode in modes[first:] + modes[:first]:
                    run(mode)
                sh("mem-dump")
        finally:
            check_board()
            for ident in sorted((apps() - before) & attempted):
                require("APP command result=0" in sh("aster app uninstall " + ident), ident)
            for path, (size, crc) in uploads.items():
                require("DROP 0" in sh(f"ASTERDROP {path} {size} {crc:08x}"), path)
            require(apps() == before, "unexpected application list")
            sh("mem-dump")

    for mode in packages:
        print(mode, {key: statistics.median(r[key] for r in rows if r["mode"] == mode)
                     for key in ("core_ms", "present_ms", "elapsed_ms", "reported_fps")})


if __name__ == "__main__":
    main()
