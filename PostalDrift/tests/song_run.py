"""Real-time Qt decoder and lyric check, including a full natural playthrough."""
import hashlib
import json
import os
from pathlib import Path
import sys
import tempfile
from time import monotonic
import traceback

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root/'tools'))
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from desktop import QApplication, QTimer, make_window, package
from PySide6.QtCore import Qt
from PySide6.QtTest import QTest

app = QApplication([])
app.setQuitOnLastWindowClosed(False)
state = tempfile.TemporaryDirectory(dir=root/'build', ignore_cleanup_errors=True)
output = root/'build/desktop-playthrough'
output.mkdir(exist_ok=True)
window = make_window(smoke=True, state=state.name)
cache = Path(state.name)/'osptek-p4/audio'
cache.mkdir(parents=True, exist_ok=True)
# Even a similarly named file from another window must remain untouched.
other = cache/'music-111000.mp3'
other.write_bytes(b'other session')
window.awaiting_input = True
window.music_output.setMuted(True)
# Keep this test silent even when the first input releases the game's startup mute.
window.music_output.mutedChanged.connect(lambda muted: None if muted else window.music_output.setMuted(True))
window.flush_audio = lambda: window.pcm_queue.clear()
window.show()
window.activateWindow()

report = {"package": hashlib.sha256(package.read_bytes()).hexdigest(), "positions": {}}
expected = [("begin", 800), ("verse", 17100), ("chorus", 50200), ("solo", 108200),
            ("bridge", 121500), ("reprise", 144900), ("horn", 191300),
            ("last", 200100), ("outro", 206700)]
started = monotonic()
session = None
latest = 0
timer = QTimer()


def close(code):
    timer.stop()
    report["elapsed"] = round(monotonic() - started, 2)
    (output/'result.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    print(report, flush=True)
    window.close()
    app.exit(code)


def capture(key, at):
    assert window.screen.image.save(str(output/(key+'.png')))
    report["positions"][key] = at
    print(key, at, flush=True)


def check():
    global session, latest
    try:
        t = window.music.position()
        if monotonic() - started > 238:
            raise TimeoutError("Playback or automatic track advance stalled")
        if not window.active or window.screen.image.isNull():
            return
        if session is None:
            if t < 1800:
                return
            assert 209500 < window.music.duration() < 209750
            session = window.music_session
            report.update(before=t, duration=window.music.duration())
            QTest.keyClick(window, Qt.Key.Key_Tab)
            assert not window.awaiting_input and window.music.position() < 250
            for phase in (1, 3):
                window.touch(phase, 376, 370, 0)
        elif session == window.music_session:
            assert t >= latest - 80, "unexpected restart"
            latest = max(latest, t)
            if expected and t >= expected[0][1]:
                capture(expected.pop(0)[0], t)
        elif window.music_session and t >= 1100 and window.music.duration() > 0:
            assert not expected and latest > 209000, "theme left early"
            assert 56300 < window.music.duration() < 56700, "expected instrumental 00"
            capture("instrumental", t)
            active = Path(window.music.source().toLocalFile())
            assert active.is_file() and active.stat().st_size > 200000
            assert set(cache.glob('*.mp3')) == {active, other}
            report.update(last=latest, nextDuration=window.music.duration())
            close(0)
    except Exception:
        traceback.print_exc()
        close(1)


timer.timeout.connect(check)
timer.start(42)
code = app.exec()
if not code:
    assert set(cache.glob('*.mp3')) == {other}
    assert other.read_bytes() == b'other session'
    print("Released completed and closing tracks. Unowned files unchanged.", flush=True)
sys.exit(code)
