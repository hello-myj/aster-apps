"""Reduce the P4C5 console capture to publishable application metrics."""
import argparse
import hashlib
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
PKG = ROOT/'dist'/'riscv'/'osptek-p4'/'aster.chromaimpact.ast'
WINDOW = re.compile(
    r'impact mode=(?P<mode>\d+) zone=(?P<district>\d+) wave=(?P<wave>\d+) '
    r'ms=(?P<elapsed_ms>\d+) frames=(?P<presents>\d+) fail=(?P<failed>\d+) '
    r'fps10=(?P<fps10>\d+) draw10=(?P<draw10>\d+) present10=(?P<present10>\d+) '
    r'hit=(?P<hits>\d+) audio=(?P<effects_ok>\d+)/(?P<effects_failed>\d+)'
)


def parse(raw):
    lines = re.sub(r'\x1b\[[0-9;]*[A-Za-z]', '', raw.replace('\r', ''))
    windows = []
    for match in WINDOW.finditer(lines):
        w = {k: int(v) for k, v in match.groupdict().items()}
        w['fps'] = w.pop('fps10') / 10
        w['draw_ms'] = w.pop('draw10') / 10
        w['present_ms'] = w.pop('present10') / 10
        poses = re.match(r'\s*stride poses=(\d+)',lines[match.end():])
        if poses:
            w['running_draws_so_far']=int(poses[1])
        windows.append(w)
    metrics = {}
    for mode, name in [(0, 'manual'), (1, 'crowd'), (2, 'boss')]:
        sample = [w for w in windows if w['mode'] == mode]
        if not sample:
            continue
        frames = sum(w['presents'] for w in sample)
        elapsed = sum(w['elapsed_ms'] for w in sample)
        metrics[name] = dict(frames=frames, elapsed_ms=elapsed,
                             fps=round(1000*frames/elapsed, 2),
                             failed=sum(w['failed'] for w in sample))
    memory = re.search(r'APP PSRAM: mode=(\S+) initial=(\d+) available=(\d+) max_pages=(\d+) host_heap=(\d+)', lines)
    free = re.findall(r'Current Free Memory\s+(\d+)\s+(\d+)', lines)
    states = re.findall(r'aster\.chromaimpact\s*\|[^\n]*?state=(\d+)\s*\|\s*([0-9.]+)', lines)
    abi = re.search(r'PONG [^\n]*?abi=(\d+\.\d+)[^\n]*?board=([\w-]+)', lines)
    return {
        'app': 'aster.chromaimpact',
        'board': abi[2] if abi else None,
        'firmware_abi': abi[1] if abi else None,
        'installed': 'installed OK' in lines,
        'version': states[-1][1] if states else None,
        'last_state': int(states[-1][0]) if states else None,
        'aot_ready': bool(re.search(r'AOT ready: [^\n]*aster\.chromaimpact/[^\n]*app\.aot', lines)),
        'title_ready': 'Chroma Impact 480x480' in lines,
        'native_mp3': 'MP3 native output' in lines,
        'stride_banks_loaded': lines.count('stride bank ready'),
        'stride_fallback': 'stride data unavailable' in lines,
        'runtime_memory': (dict(mode=memory[1], initial=int(memory[2]), available=int(memory[3]),
                                max_pages=int(memory[4]), host_heap=int(memory[5])) if memory else None),
        'free_bytes': [dict(internal=int(a), psram=int(b)) for a, b in free],
        'measurements': metrics, 'windows': windows,
    }


def main():
    p = argparse.ArgumentParser()
    p.add_argument('log', type=Path)
    p.add_argument('--out', type=Path)
    args = p.parse_args()
    report = parse(args.log.read_text(encoding='utf-8', errors='replace'))
    report['local_package_sha256'] = hashlib.sha256(PKG.read_bytes()).hexdigest()
    report['local_package_bytes'] = PKG.stat().st_size
    data = json.dumps(report, ensure_ascii=False, indent=2)
    print(data)
    if args.out:
        args.out.write_text(data+'\n', encoding='utf-8')
    if not (report['board'] == 'osptek-p4-st7102' and report['aot_ready'] and report['installed']
            and report['title_ready'] and report['last_state'] == 1):
        raise SystemExit('Incomplete on-device startup evidence, inspect the console capture.')


if __name__ == '__main__':
    main()
