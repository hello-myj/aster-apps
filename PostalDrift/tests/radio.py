"""Walk the 25 playable MP3 streams through aster-sim, without using the player's SD."""
from hashlib import sha256
import os
from pathlib import Path
import sys
import tempfile
from time import monotonic

root = Path(__file__).resolve().parents[1]
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
sys.path.insert(0, str(root/'tools'))
from desktop import QApplication, make_window
from PySide6.QtTest import QTest


def digest(name):
    return sha256(name.read_bytes()).hexdigest()


def wait_until(check):
    deadline = monotonic() + 7
    while not check():
        if monotonic() >= deadline:
            raise TimeoutError("The desktop did not reach the expected music state")
        QTest.qWait(25)


def tap(x, y):
    for action in (1, 3):
        window.touch(action, x, y, 0)


app = QApplication([])
with tempfile.TemporaryDirectory(dir=root/'build', ignore_cleanup_errors=True) as state:
    cache = Path(state)/'osptek-p4/audio'
    cache.mkdir(parents=True, exist_ok=True)
    other = cache/'music-1234.mp3'
    other.write_bytes(b'unrelated')
    window = make_window(smoke=True, state=state)
    window.music_output.setMuted(True)
    window.flush_audio = lambda: window.pcm_queue.clear()
    window.show()
    try:
        wait_until(lambda: window.active and not window.screen.image.isNull() and window.music.position() > 250)
        tap(356, 375)
        QTest.qWait(330)
        old = None
        for track in [24, *range(25)]:
            if old is not None:
                tap(392, 400)
            wait_until(lambda: window.music_session and window.music_session != old
                       and window.music.duration() > 30000 and window.music.position() > 145)
            old = window.music_session
            current = Path(window.music.source().toLocalFile())
            assert digest(current) == digest(root/'res/snd'/f'{track:02d}.mp3')
            assert set(cache.glob('*.mp3')) == {other, current}
            print(track, window.music.duration(), flush=True)
    finally:
        window.close()
    assert set(cache.glob('*.mp3')) == {other} and other.read_bytes() == b'unrelated'
    print('Passed all tracks, return to theme, disk usage and close')
