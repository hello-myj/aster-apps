"""Run the released AST through Aster Desktop and verify its returned PCM.

From ChromaImpact use ../../aster-sim/.venv/Scripts/python.exe -B tests/native-mix.py
The WAV files contain only native type-3 mixer output. Empty ticks are silence.
The BGM uses Qt's separate media player and is muted locally during this test.
"""
import base64
from datetime import datetime, timezone
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import sys
import time
import traceback
import wave

sys.dont_write_bytecode = True
os.environ['QT_QPA_PLATFORM'] = 'offscreen'
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from desktop import QApplication, ImpactWindow, Keys, abi, desktop, sim

BASE = ROOT / 'build/native-mix'
OUT = BASE / datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S.%fZ')
PACKAGE = ROOT / 'dist/riscv/osptek-p4/aster.chromaimpact.ast'
RATE = 48000
SIGNATURES = {
    'ryo': ['charge', 'punch', 'after'],
    'rei': ['vacuum', 'invert'],
    'shion': ['cut_b', 'lock'] + ['cut_a', 'cut_b'] * 3 + ['cut_a', 'slice'],
    'hina': [name for _, name in sorted(
        [(t, 'fall') for t in (62, 84, 106, 128, 174)]
        + [(t, 'thunder') for t in (70, 81, 92, 103, 114, 125, 136, 144, 149, 154, 159, 164)]
        + [(182, 'laser')]
    )],
}


class Trace:
    """Window.read_native calls add() for each PCM chunk, before flush_audio."""

    def __init__(self):
        self.ticks, self.events, self.errors = [], [], []
        self.handles, self.samples = {}, {}
        self.epoch = 0
        self.files = {sha256(p.read_bytes()).digest(): p.stem
                      for p in (ROOT / 'res/audio').glob('*.wav')}

    def reset(self, _source):
        pass

    def add(self, source, data, *, at=None, **_kwargs):
        if source == 'effects':
            tick = self.ticks[-1]
            if tick.get('data') or len(data) != tick['dt'] * 192:
                self.errors.append('Unexpected PCM packet length or duplicate tick')
            tick.update(data=bytes(data), pcmAt=at)

    def audio(self, msg):
        op, h = msg['op'], msg.get('handle')
        if op == 'stop':
            self.epoch += 1
        if op == 'effect-load':
            wav, meta = base64.b64decode(msg['data']), msg['info']
            digest = sha256(wav).digest()
            name = self.files.get(digest, digest.hex())
            self.handles[h] = (name, self.epoch)
            p = meta['offset']
            self.samples[name] = (meta, memoryview(wav)[p:p + meta['bytes']].cast('h'))
        if h is None:
            return
        name, loaded = self.handles.get(h, ('unknown', self.epoch))
        if op in ('effect', 'effect-stop', 'effect-unload'):
            desc = msg.get('desc', {})
            self.events.append(dict(op=op, tick=len(self.ticks), handle=h, name=name,
                                    gain=desc.get('gain', 65536), pitch=desc.get('pitch', 65536),
                                    stopsSinceLoad=self.epoch - loaded))
        if op == 'effect-unload':
            self.handles.pop(h, None)


class ProbeWindow(ImpactWindow):
    def __init__(self, args):
        self.trace = Trace()
        super().__init__(args)
        self.music_output.setMuted(True)
        self.record_audio = self.trace
        self.impact_keys = Keys(self)
        QApplication.instance().installEventFilter(self.impact_keys)

    def native_command(self, command):
        # One T is outstanding at most. Its type-3 packet precedes its ACK.
        if command.startswith('T '):
            self.trace.ticks.append(dict(at=time.monotonic(), dt=int(command[2:])))
        super().native_command(command)

    def audio_message(self, msg):
        self.trace.audio(msg)
        super().audio_message(msg)

    def flush_audio(self):
        # The sink is created as usual for capability/error inspection, but
        # nothing from the test reaches the speakers or the user's recorder.
        self.pcm_queue.clear()

    def error(self, message):
        self.trace.errors.append(str(message))
        super().error(message)

    def sink_status(self):
        device = desktop.QMediaDevices.defaultAudioOutput()
        fmt = desktop.QAudioFormat()
        fmt.setChannelCount(2)
        fmt.setSampleRate(RATE)
        fmt.setSampleFormat(desktop.QAudioFormat.SampleFormat.Int16)
        sink = self.audio_sink
        return dict(device=not device.isNull(), supportsStereoS16=device.isFormatSupported(fmt),
                    hasIO=self.pcm_io is not None, state=sink.state().name if sink else None,
                    error=sink.error().name if sink else None,
                    processedUs=sink.processedUSecs() if sink else None)

    def wait(self, seconds, until=None):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            QApplication.processEvents()
            if self.trace.errors:
                raise RuntimeError(self.trace.errors)
            if until and until():
                return
            time.sleep(.004)
        if until:
            raise TimeoutError('Expected desktop state was not reached')

    def press(self, code):
        for down in (True, False):
            self.impact_keys.send(code, down)

    def tap(self, x, y):
        for action in (1, 3):
            self.touch(action, x, y, 0)

    def cells(self):
        image = self.screen.image
        if image.width() != 480 or image.height() != 480:
            return []
        return [sum(max(image.pixelColor(11 + 58 * i + x, 35).getRgb()[:3]) > 180
                    for x in range(54)) for i in range(3)]

    def capture(self, name, action):
        start, first = time.monotonic(), len(self.trace.ticks)
        before = self.cells()
        action()
        self.wait(.45)
        after = self.cells()
        self.screen.image.save(str(OUT / (name + '.png')))
        # Wait for the recovery and allow for integer rounding of each T.
        self.wait((.95 if name == 'jump' else 4.65) - (time.monotonic() - start))
        last = len(self.trace.ticks) - int(self.pending_tick)
        return dict(name=name, first=first, last=last, start=start, before=before, after=after,
                    wallMs=round(1000 * (time.monotonic() - start)), sink=self.sink_status())


def archive(trace, take):
    name, first, last = take['name'], take['first'], take['last']
    raw = bytearray()
    ticks, offsets = [], {}
    for i in range(first, last):
        tick = trace.ticks[i]
        offsets[i] = len(raw) // 4
        info = dict(wallMs=round((tick['at'] - take['start']) * 1000, 2), dt=tick['dt'],
                    frame=offsets[i], packet='data' in tick)
        if 'data' in tick:
            info['pcmMs'] = round((tick['pcmAt'] - take['start']) * 1000, 2)
        ticks.append(info)
        raw.extend(tick.get('data', bytes(tick['dt'] * 192)))
    with wave.open(str(OUT / (name + '.wav')), 'wb') as wav:
        wav.setparams((2, 2, RATE, 0, 'NONE', 'not compressed'))
        wav.writeframes(raw)
    entries = [dict(e, frame=offsets[e['tick']]) for e in trace.events if first <= e['tick'] < last]
    take.update(ticks=ticks, events=entries, wav=name + '.wav', durationMs=len(raw) // 192,
                packets=sum(t['packet'] for t in ticks), pcmSHA256=sha256(raw).hexdigest())
    samples = memoryview(raw).cast('h')
    take.update(peak=max(map(abs, samples), default=0),
                rms=round(math.sqrt(sum(v * v for v in samples) / max(1, len(samples))), 2))
    return samples


def verify(trace, take, samples):
    """Spot-check real mixed samples against active voices, including stolen slots.

    Probe one frame every 47 frames. The reference only checks these points,
    never supplies audio to the WAV or to the playback path.
    """
    name = take['name']
    expected = [54] * 3 if name == 'jump' else [0] * 3
    assert take['before'] == [54] * 3 and take['after'] == expected, 'unexpected energy change'
    events = take['events']
    plays = [e for e in events if e['op'] == 'effect']
    assert take['peak'] > 100 and take['packets'] > 1, 'silent native mixer'
    if name == 'jump':
        rush = next((e for e in plays if e['name'] == 'rush'), None)
        assert rush, 'missing regular jump effect'
        take['cachedAcrossBgmChange'] = rush['stopsSinceLoad'] > 0
    else:
        assert take['durationMs'] >= 4000, 'capture too short'
        assert [e['name'][2:] for e in plays if e['name'].startswith('z_')] == SIGNATURES[name]
        assert len({e['name'] for e in plays if e['name'].startswith('effort_' + name + '_')}) >= 2
    active, points, cursor = {}, [], 0
    for frame in range(0, len(samples) // 2, 47):
        while cursor < len(events) and events[cursor]['frame'] <= frame:
            e = events[cursor]
            cursor += 1
            if e['op'] == 'effect':
                e['audiblePoints'] = 0
                active[e['handle']] = e
            else:
                active.pop(e['handle'], None)
        total = 0
        for e in active.values():
            meta, src = trace.samples[e['name']]
            assert meta['channels'] == 1
            phase = (frame - e['frame']) * meta['rate'] * e['pitch'] // RATE
            i, frac = divmod(phase, 65536)
            if i < len(src):
                # at() uses an unsigned 64-bit phase, so interpolation drops
                # the fractional bits. The gain and volume divisions are signed.
                value = src[i] + (src[min(i+1, len(src)-1)] - src[i]) * frac // 65536
                value = int(value * e['gain'] / 65536)
                total += value
                if abs(value) > 32:
                    e['audiblePoints'] += 1
        points.append((total, samples[2*frame], samples[2*frame+1]))
    # Infer the native gain from unclipped samples. Never set the system volume.
    clean = [(x, y) for x, y, _ in points if 100 <= abs(x) < 32000]
    assert len(clean) > 20, 'too few audible reference samples'
    gain = round(100 * sum(x*y for x, y in clean) / sum(x*x for x, _ in clean))
    def match(x, left, right):
        sample = max(-32768, min(32767, int(x * gain / 100)))
        return left == right == sample
    matched = sum(match(*p) for p in points)
    take.update(inferredGain=gain, matched=matched, checked=len(points))
    assert 0 < gain <= 100 and matched == len(points), f'mixer matched {matched}/{len(points)} frames'
    assert all(e.get('audiblePoints', 0) > 0 for e in plays), 'a play was evicted before sounding'


def main():
    OUT.mkdir(parents=True)
    args = desktop.parse_args(['--profile', 'osptek-p4', '--state', str(BASE / 'state'),
                               '--app', str(PACKAGE), '--smoke'])
    app = QApplication([])
    app.setQuitOnLastWindowClosed(False)
    window = ProbeWindow(args)
    takes, failures = [], []
    report = dict(runtime=str(sim), abi=abi, packageSHA256=sha256(PACKAGE.read_bytes()).hexdigest(),
                  output=str(OUT), sink=window.sink_status(), takes=takes, failures=failures)
    try:
        window.show()
        window.wait(45, lambda: window.active and not window.screen.image.isNull())
        report['version'] = window.active['version']
        window.wait(.65)
        for i, name in ((1, 'ryo'), (0, 'rei'), (3, 'shion'), (4, 'hina')):
            window.tap(64, 265)
            window.wait(.55)
            window.tap(48 + i * 96, 164)
            window.wait(.45)
            window.tap(72, 431)
            window.wait(6, lambda: window.cells() == [54] * 3)
            window.wait(1.0)
            if name == 'ryo':
                takes.append(window.capture('jump', lambda: window.press(57)))
            action = (lambda: window.press(23)) if i == 3 else (lambda: window.tap(234, 83))
            takes.append(window.capture(name, action))
            print('Captured', name, takes[-1]['wallMs'], 'ms', flush=True)
            if name != 'hina':
                window.press(1)
                window.wait(.45)
                window.tap(239, 418)
                window.wait(.7)
    except Exception:
        failures.append(traceback.format_exc())
    finally:
        report['log'] = window.logs.toPlainText()[-2200:]
        window.record_audio = None
        window.close()
    for take in takes:
        try:
            samples = archive(window.trace, take)
            verify(window.trace, take, samples)
        except Exception:
            failures.append(take['name'] + ': ' + traceback.format_exc())
        print(take['name'], {k: take.get(k) for k in ('durationMs','packets','peak','rms','matched','checked')})
    data = json.dumps(report, ensure_ascii=False, indent=2)
    for folder in (OUT, BASE):
        (folder / 'report.json').write_text(data, encoding='utf-8')
    print('Output', OUT, 'sink', report['sink'], flush=True)
    if failures:
        raise SystemExit('\n'.join(failures))


if __name__ == '__main__':
    main()
