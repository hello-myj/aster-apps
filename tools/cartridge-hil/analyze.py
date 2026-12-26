# SPDX-License-Identifier: GPL-3.0-or-later
"""Validate one offline P4 NES HIL run. Never print input lines or paths."""
import argparse
import json
from pathlib import Path
import re
import struct

from build import SOAK_FRAMES, SOAK_INTERVAL, SOAK_POINTS


def riscv32(data):
    # WAMR v6 target-info section, EM_RISCV and target architecture.
    return (len(data) > 64 and data[:4] == b'\0aot' and
            struct.unpack_from('<III', data, 4) == (6, 0, 48) and
            struct.unpack_from('<H', data, 22)[0] == 243 and data[48:56] == b'riscv32\0')


def analyze(text, strict=False, aot=None):
    text = re.sub(r'\x1b\[[0-9;]*[A-Za-z]', '', text)
    errors = []

    def check(ok, reason):
        if not ok and reason not in errors:
            errors.append(reason)

    def one(pattern):
        rows = list(re.finditer(pattern, text, re.M))
        check(len(rows) <= 1, 'duplicate_record')
        return rows[0] if rows else None

    def numbers(row):
        if not row:
            return {}
        fields = re.findall(r'\b(\w+)=(-?\d{1,18})(?=\s|$)', row[0])
        values = {k: int(v) for k, v in fields}
        check(len(fields) == len(values), 'duplicate_field')
        return values

    check(not re.search(r'(?i)Guru Meditation|panic|abort\(\)|assert failed|rebooting|'
                        r'ESP-ROM:|rst:0x|brownout|watchdog got triggered|stack canary|'
                        r'wasm exception|hil nes error|nes audio (stopped|unavailable)|'
                        r'APP command result=-?[1-9]|stack overflow|backtrace:', text),
          'runtime_fault')
    code = one(r'AOT code: PSRAM .*')
    ready = one(r'runtime: \w+ ready: .*')
    start = one(r'hil nes start .*')
    done = one(r'hil nes done .*')
    finish = one(r'APP lab\.p4\.nes finished, .*')
    if not all((code, ready, start, done, finish)):
        return {'ok': False, 'errors': errors + ['incomplete_run']}
    check(code.start() < ready.start() < start.start() < done.start() < finish.start(), 'run_order')
    check(numbers(code).get('bytes', 0) > 0 and re.fullmatch(
        r'runtime: AOT ready: /SD/aster/apps/lab\.p4\.nes/\.v[01]/app\.aot', ready[0].strip()), 'aot')
    arch = riscv32(aot) if aot is not None else None
    check(arch is not False and not re.search(r'\btarget=(?!riscv)[a-zA-Z]', text), 'aot_arch')
    check(numbers(finish).get('result') == 0, 'exit')
    mode = re.search(r'\bmode=(timing|quiet|verify|soak)\b', start[0])
    mode = mode[1] if mode else None
    target = numbers(start).get('target', 0)
    check(mode and 0 < target <= 0x7fffffff and (mode != 'verify' or target <= 600), 'target')
    check(numbers(start).get('pcm') == 1, 'pcm_disabled')
    points = sorted({n for n in (120, 301, 512, 600, target) if n <= min(target, 600)})
    interval = 60
    if mode == 'soak':
        check(target == SOAK_FRAMES, 'target')
        points, interval = SOAK_POINTS, SOAK_INTERVAL
    printed = []
    for row in re.finditer(r'hil nes check .*', text):
        printed.append(numbers(row).get('frames'))
        match = re.search(r'\bhash=([0-9a-f]{8}) expected=\1 rc=0\s*$', row[0])
        check(start.start() < row.start() < done.start() and match, 'hash')
    check(printed == ([] if mode in ('quiet', 'soak') else points), 'checkpoints')
    reports = re.finditer(r'hil nes (sample|done) .*', text)
    for index, row in enumerate(reports, 1):
        stats = numbers(row)
        n = stats.get('frames', 0)
        expected = target if mode == 'quiet' else min(interval * index, target)
        check(start.start() < row.start() <= done.start() and n == expected
              and (row[1] == 'done') == (n == target), 'sample_order')
        check(stats.get('presents') == n, 'presents')
        count = 1 if mode == 'quiet' else n if mode == 'verify' else sum(p <= n for p in points)
        check(stats.get('checks') == count and stats.get('rc') == 0, 'checks')
    final = numbers(done)
    wall = final.get('wall_ms', 0)
    check(final.get('frames') == target, 'frames')
    check(wall > 0 and all(0 <= final.get(k, -1) <= wall for k in ('core_ms', 'present_ms')), 'timing')

    # PERF includes loader callbacks. Only the guest counts gameplay submissions.
    perf = numbers(one(r'PERF frames=.*'))
    heap = numbers(one(r'PERF heap .*'))
    pcm = numbers(one(r'PERF pcm .*'))
    check(not perf or (perf.get('rc') == 0 and perf.get('frames', 0) >= target
                       and perf.get('submits', 0) >= target), 'profile')
    memory = None
    if heap.get('sampled') == 1 and all(k in heap for k in ('ext_before', 'ext_low', 'ext_after')):
        check(0 <= heap['ext_low'] <= heap['ext_before'] and heap['ext_after'] >= 0, 'psram')
        memory = {'sampled_delta': heap['ext_before'] - heap['ext_low'],
                  'free_after': heap['ext_after'], 'delta_after': heap['ext_before'] - heap['ext_after']}
    check(not strict or (perf and memory and 'queued_at_close' in pcm and 'error' in pcm),
          'incomplete_profile')
    if pcm:
        check(pcm.get('accepted') == target * 400, 'pcm_samples')
        check(pcm.get('underruns') == 0, 'pcm_underruns')
        check(pcm.get('error', 0) == 0, 'pcm_error')
        used, queued = pcm.get('consumed', -1), pcm.get('queued_at_close')
        check(0 <= used <= target * 400 and (queued is None or used + queued == target * 400), 'pcm_queue')
        if mode == 'soak':
            check(used == target * 400 and queued == 0, 'pcm_drain')
    return {'ok': not errors, 'errors': errors, 'mode': mode, 'target': target,
            'aot_code_bytes': numbers(code).get('bytes'), 'riscv32': arch,
            **{k: final.get(k) for k in ('frames', 'presents', 'checks', 'wall_ms', 'core_ms', 'present_ms')},
            'wall_fps': round(final['frames'] * 1000 / wall, 3) if wall > 0 and 'frames' in final else None,
            'psram_bytes': memory, 'pcm': {k: pcm.get(k) for k in
                ('accepted', 'consumed', 'queued_at_close', 'underruns', 'error')} if pcm else None}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('--strict', action='store_true', help='require full firmware PERF measurements')
    parser.add_argument('--aot', type=Path, help='check the corresponding local app.aot target header')
    args = parser.parse_args()
    try:
        report = analyze(args.log.read_text('utf-8-sig', errors='replace'), args.strict,
                         args.aot.read_bytes() if args.aot else None)
    except OSError:
        report = {'ok': False, 'errors': ['unreadable_input']}
    print(json.dumps(report, separators=(',', ':')))
    raise SystemExit(0 if report['ok'] else 1)
