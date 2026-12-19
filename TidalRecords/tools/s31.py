"""FAKE POD NANO PRO. Install the verified USB-staged game and check its launch."""
import argparse
import json
from pathlib import Path
import re
import sys
import time
import hashlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parents[1] / 'aster-sdk/tools'))
import aster_board
import aster_send
from verify_ast import check
from target_checks import validate_device

APP = 'aster.tidalrecords'
PACKAGE = ROOT / 'dist/riscv' / (APP + '.ast')
BOARD = 'fakepod-s31'


def receive(link, duration, prompt=False):
    deadline = time.monotonic() + duration
    data = bytearray()
    while time.monotonic() < deadline:
        chunk = link.read(max(1, min(4096, link.in_waiting)))
        if chunk:
            data.extend(chunk)
            if prompt and b'aster:~$' in data:
                break
    text = re.sub(r'\x1b\[[0-9;]*[A-Za-z]', '', data.decode('utf8', errors='replace').replace('\r',''))
    if text.strip():
        print(text, flush=True)
    return text


def command(link, cmd, seconds=12):
    link.write((cmd+'\n').encode())
    link.flush()
    return receive(link, seconds, True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', required=True)
    args = parser.parse_args()
    target = aster_board.get('riscv')
    manifest = check(PACKAGE, board='riscv')
    if manifest['id'] != APP or BOARD not in manifest['supported_boards'] or not manifest.get('aot_sha256'):
        raise SystemExit('Expected Tidal Records for S31 with AOT')
    stage = json.loads((ROOT / 'build/device/s31-usb-copy.json').read_text(encoding='utf-8-sig'))
    name = 's31-tidalrecords-' + manifest['version'] + '.ast'
    digest = hashlib.sha256(PACKAGE.read_bytes()).hexdigest().upper()
    if not stage['Verified'] or Path(stage['Target']).name != name or stage['SHA256'] != digest:
        raise SystemExit('USB staging record does not match this package')
    print('sha256', digest)
    with aster_send.open_serial(args.port, timeout=.2, write_timeout=10) as link:
        pong = aster_send._probe(link) or ''
        print(pong)
        if not {'board='+BOARD,'sd=1','serial=shared'} <= set(pong.split()):
            raise SystemExit('Expected FAKE POD S31 with SD mounted')
        validate_device(pong, target, manifest['requires'])
        receive(link, .4)
        listing = command(link, 'aster app list')
        if 'APP command result=0' not in listing or re.search(r'\bstate=[12]\b', listing):
            raise SystemExit('Not at launcher')
        if APP+' |' not in listing:
            print('Installing verified package on FAKE POD S31')
            reply = command(link, 'aster app install /SD:/aster/install/'+name, 240)
            if 'installed OK' not in reply:
                raise SystemExit('Installation not acknowledged')
        result = command(link, 'aster app list')
        if not any(APP+' |' in row and manifest['version'] in row for row in result.splitlines()):
            raise SystemExit('Installed version not confirmed')
        reply = command(link, 'aster app start '+APP)
        if 'started '+APP not in reply:
            raise SystemExit('Start not acknowledged')
        receive(link, 8)
        final = command(link, 'aster app list')
        if not re.search(r'aster\.tidalrecords\s*\|[^\n]+state=1\b', final):
            raise SystemExit('App did not stay running')
        print('S31 running', APP, manifest['version'])


if __name__ == '__main__':
    main()
