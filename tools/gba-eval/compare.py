"""Check every GBAE run in a device log against a native reference log."""
import argparse
from pathlib import Path
import re


def rows(log):
    # App log calls may be adjacent to one another or to ESP-IDF log prefixes.
    for line in log.splitlines():
        for text in line.split("GBAE ")[1:]:
            text = re.split(r"[EWIDV] \(\d+\) ", text, maxsplit=1)[0]
            yield text, dict(re.findall(r"(\w+)=(\w+)", text))


def require(ok, message):
    if not ok:
        raise ValueError(message)


def compare(ref, device):
    native = list(rows(ref))
    require(native and native[-1][0].startswith("ref PASS"), "reference failed or missing")
    expected = {(r["light"], r["test"]): r["hash"] for _, r in native if "test" in r}
    begin, measured, runs, reducing = {}, {}, 0, False
    for text, r in rows(device):
        if text.startswith("synthetic "):
            require(not begin, "missing end of previous run")
            require(not reducing or r["light"] == "1", "missing reduced profile")
            begin, measured, reducing = r, {}, False
        elif text.startswith("reduce "):
            require(begin and begin["light"] == "0" and not measured, "unexpected reduction")
            begin, reducing = {}, True
        elif text.startswith("test="):
            require(begin, "missing workload header")
            require(r["test"] not in measured, "duplicate test line")
            measured[r["test"]] = r
        elif text.startswith("end "):
            require(begin and r["status"] == "PASS", f"incomplete or failed run {r}")
            check_run(begin, measured, r, expected)
            runs += 1
            begin = {}
    require(runs and not begin and not reducing, "missing or incomplete run")


def check_run(begin, measured, end, expected):
    light = begin["light"]
    steps, copies, n = {"0": (131072, 16, 31), "1": (32768, 4, 9)}[light]
    require(end["light"] == light and int(end["rounds"]) == n, "profile mismatch")
    require(int(end["cb_max_ms"]) < 500, "callback too slow")
    require([int(begin[k]) for k in ("steps", "copies", "bytes", "warm", "rounds")]
            == [steps, copies, 76800, 1, n], "workload mismatch")
    tests = ("cpu", "copy", "pixel", "tiled", "mix")
    require(set(measured) == set(tests), "wrong test set")
    for name in tests:
        r = measured[name]
        require(r["hash"] == expected[light, name], f"{name} hash mismatch")
        require(int(r["n"]) == n, f"{name} count mismatch")
        total, lo, med, hi = (int(r[k]) for k in ("total_ms", "min_ms", "p50_ms", "max_ms"))
        require(lo <= med <= hi and lo * n <= total <= hi * n, f"{name} invalid timing")
        if not total:
            print(f"{name:5s} below timer resolution")
            continue
        extra = ""
        if name == "cpu":
            extra = f"  {steps*n/total/1000:.3f} M dispatches/s"
        if name == "copy":
            extra = f"  {copies*76800*n/total/1000:.2f} MB/s  {total/n/copies:.3f} ms/copy"
        print(f"{name:5s} {total/n:7.3f} ms/sample  min/median/max {lo}/{med}/{hi} ms{extra}")
    print(f'PASS light={light} rounds={n} wall_ms={end["wall_ms"]} cb_max_ms={end["cb_max_ms"]}')


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ref", type=Path)
    parser.add_argument("device", type=Path)
    args = parser.parse_args()
    try:
        compare(args.ref.read_text(encoding="utf-8", errors="replace"),
                args.device.read_text(encoding="utf-8", errors="replace"))
    except (KeyError, ValueError, OSError) as e:
        parser.error(f"invalid GBAE log: {e}")
