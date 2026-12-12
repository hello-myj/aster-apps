"""Install Chroma Impact on an identified P4C5. Never flash or erase firmware.

Keep one console connection for file transfer, installation and startup.
A large package can take over a minute to extract to SD. Issue exactly one
install request, even if logs arrive before the command returns.
"""
import argparse
import hashlib
from pathlib import Path
import re
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parents[1] / 'aster-sdk' / 'tools'))
import aster_board
import aster_send
from target_checks import validate_device
from verify_ast import check

APP = 'aster.chromaimpact'
BOARD = 'osptek-p4-st7102'
REMOTE = f'/SD:/{APP}.ast'
PACKAGE = ROOT / 'dist' / 'riscv' / 'osptek-p4' / (APP + '.ast')
CLEAN = re.compile(r'\x1b\[[0-9;]*[A-Za-z]')


class Console:
    def __init__(self, serial, log):
        self.serial = serial
        self.log = log

    def receive(self, seconds, until=None):
        end = time.monotonic() + seconds
        data = bytearray()
        while time.monotonic() < end:
            part = self.serial.read(max(1, min(4096, self.serial.in_waiting)))
            if not part:
                continue
            data.extend(part)
            self.log.write(part)
            self.log.flush()
            if until and until in data:
                break
        text = CLEAN.sub('', data.decode('utf-8', errors='replace').replace('\r', ''))
        if text.strip():
            print(text, flush=True)
        return text

    def command(self, cmd, seconds=12):
        self.serial.write((cmd+'\n').encode())
        self.serial.flush()
        return self.receive(seconds, b'aster:~$')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', required=True)
    parser.add_argument('--replace-running',action='store_true',
                        help='stop Chroma Impact only if it is the sole running app before transfer')
    staging = parser.add_mutually_exclusive_group()
    staging.add_argument('--uploaded', action='store_true',
                        help='skip transfer only after a successful SDK push of the same .ast')
    staging.add_argument('--usb-staged', action='store_true',
                         help='install the verified USB copy from /SD:/aster/install after safe eject')
    parser.add_argument('--check-only', action='store_true', help='only check the local package')
    args = parser.parse_args()
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    target = aster_board.get('riscv')
    manifest = check(PACKAGE, board='riscv')
    remote = (f"/SD:/aster/install/chromaimpact-{manifest['version']}.ast"
              if args.usb_staged else REMOTE)
    if manifest['id'] != APP or BOARD not in manifest['supported_boards'] or not manifest.get('aot_sha256'):
        raise SystemExit('Wrong app, board or missing AOT')
    print('sha256', hashlib.sha256(PACKAGE.read_bytes()).hexdigest(), flush=True)
    if args.check_only:
        return
    folder = ROOT/'build'/'p4'
    folder.mkdir(exist_ok=True, parents=True)
    path = folder/time.strftime('install-%Y%m%d-%H%M%S.log')
    with path.open('xb') as log, aster_send.open_serial(args.port, timeout=.2, write_timeout=10) as link:
        pong = aster_send._probe(link) or ''
        validate_device(pong, target, manifest['requires'])
        if f'board={BOARD}' not in pong.split() or 'serial=shared' not in pong.split():
            raise SystemExit('Expected P4C5 with a shared Aster console')
        print(path, pong, flush=True)
        log.write((pong+'\n').encode())
        log.flush()
        console = Console(link, log)
        if args.replace_running:
            console.receive(.4)
            listing = console.command('aster app list')
            if 'aster:~$' not in listing or 'APP command result=0' not in listing:
                raise SystemExit('Unable to verify the current app state')
            live = [line.split('|')[0].strip() for line in listing.splitlines()
                    if re.search(r'\bstate=[12]\b',line)]
            if live and live != [APP]:
                raise SystemExit('Another app is active; not stopping it.')
            if live:
                reply=console.command('aster app stop')
                if 'APP command result=0' not in reply:
                    raise SystemExit('Stop not acknowledged. Return to launcher before updating.')
                console.receive(2)
                listing=console.command('aster app list')
                if not re.search(r'aster\.chromaimpact\s*\|[^\n]+state=0\b',listing):
                    raise SystemExit('App exit not confirmed')
        if not (args.uploaded or args.usb_staged):
            result = aster_send.send_file(args.port, PACKAGE, REMOTE, target=target, connection=link)
            if result != 'OK':
                raise SystemExit('Transfer failed: '+result)
        console.receive(.6)
        before = console.command('aster app list')
        if 'aster:~$' not in before or re.search(r'\bstate=[12]\b', before):
            raise SystemExit('Console unavailable or an app is active; return to the launcher.')
        print('Installing verified package from SD...', flush=True)
        result = console.command('aster app install '+remote, seconds=240)
        if not re.search(r'(?m)^\s*installed OK\s*$', result):
            raise SystemExit('No installation acknowledgment; consult '+str(path))
        installed = console.command('aster app list')
        if not any(APP+' |' in row and manifest['version'] in row for row in installed.splitlines()):
            raise SystemExit('Installed version not found')
        reply = console.command('aster app start '+APP)
        if 'started '+APP not in reply:
            raise SystemExit('No launch acknowledgment')
        startup = reply + console.receive(6)
        if 'Chroma Impact 480x480' not in startup:
            startup += console.receive(9)
        if 'Chroma Impact 480x480' not in startup:
            raise SystemExit('App did not reach title; consult '+str(path))
        console.command('mem-dump')
        console.receive(14)
        console.command('mem-dump')
        console.receive(17)
        final = console.command('aster app list')
        if not re.search(r'aster\.chromaimpact\s*\|[^\n]+state=1\b', final):
            raise SystemExit('Check final app state in '+str(path))
        print('On-device launch confirmed:', path)


if __name__ == '__main__':
    main()
