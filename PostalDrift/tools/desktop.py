"""Launch the game inside aster-sim, keeping the user's virtual SD separate from QA."""
from pathlib import Path
import json
import showcase
import shutil
import os
import re
import sys

project = Path(__file__).resolve().parents[1]
package = project / 'dist/riscv/osptek-p4/aster.postaldrift.ast'
workspace = project.parents[1]
sim = Path(os.environ.get('ASTER_SIM_ROOT') or workspace/'aster-sim').resolve()
schema = sim/'src/sdk-compat.json'
abi = json.loads(schema.read_bytes()).get('abi') if schema.is_file() else None
if abi != '5.0.0':
    raise SystemExit('Set ASTER_SIM_ROOT to the Aster simulator source for ABI 5.0.0.')
sys.path.insert(0, str(sim/'desktop'))
os.environ.setdefault('ASTER_DESKTOP_RGB565', '1')
import main as desktop
from PySide6.QtCore import QObject, QEvent, Qt, QTimer
from PySide6.QtWidgets import QApplication

APP = 'aster.postaldrift'


class Keys(QObject):
    # Mouse, tablet and touchscreen already go through Desktop. Forward only
    # the app keys while the simulator is active and its OS overlay is closed.
    codes = {Qt.Key.Key_A:30, Qt.Key.Key_D:32, Qt.Key.Key_W:17, Qt.Key.Key_S:31,
             Qt.Key.Key_Left:105, Qt.Key.Key_Right:106, Qt.Key.Key_Down:108,
             Qt.Key.Key_Up:103, Qt.Key.Key_J:36, Qt.Key.Key_K:37, Qt.Key.Key_R:19,
             Qt.Key.Key_Space:57, Qt.Key.Key_Shift:42, Qt.Key.Key_Escape:1,
             Qt.Key.Key_Return:28, Qt.Key.Key_Enter:28, Qt.Key.Key_Tab:15,
             Qt.Key.Key_C:46,Qt.Key.Key_Backspace:14, Qt.Key.Key_P:25, Qt.Key.Key_L:38}

    def __init__(self, window):
        super().__init__(window)
        self.window = window
        self.down = set()

    def send(self, code, held):
        self.window.send_bridge(dict(type='key', code=code, pressed=held))

    def eventFilter(self, obj, ev):
        win = self.window
        typ = ev.type()
        if not win.active or win.active.get('id') != APP:
            self.down.clear()
            return False
        if win.awaiting_input and typ in (QEvent.Type.KeyPress, QEvent.Type.TouchBegin,
                                           QEvent.Type.MouseButtonPress):
            win.awaiting_input = False
            win.music.setPosition(0)
            # Synchronize the lyrics after the silent launch preview.
            if win.music.duration()>0:
                win.send_bridge(dict(type='audio-feedback',session=win.music_session,
                                     event='started',positionMs=0,durationMs=win.music.duration()))
            win.music_output.setMuted(False)
        if typ == QEvent.Type.ApplicationDeactivate or win.overlay:
            if typ == QEvent.Type.ApplicationDeactivate:
                self.send(119, True)
                self.send(119, False)
            down, self.down = self.down, set()
            for code in down:
                self.send(code, False)
            return False
        # The simulator owns Escape as a global Home shortcut. Accept this
        # override only while our game has focus; its Home button still works.
        if typ == QEvent.Type.ShortcutOverride and win.isActiveWindow() and ev.key() == Qt.Key.Key_Escape:
            ev.accept()
            return True
        if typ not in (QEvent.Type.KeyPress, QEvent.Type.KeyRelease) or not win.isActiveWindow():
            return False
        code = self.codes.get(ev.key())
        if code is None or (typ == QEvent.Type.KeyPress and ev.modifiers() & (Qt.ControlModifier | Qt.AltModifier)):
            return False
        if not ev.isAutoRepeat():
            held = typ == QEvent.Type.KeyPress
            if held:
                self.down.add(code)
            elif code in self.down:
                self.down.remove(code)
            else:
                return False
            self.send(code, held)
        return True


class MailWindow(desktop.Window):
    def __init__(self, *args, **kwargs):
        # The native player materializes an MP3 on each start, including
        # repeats. Track only the sources created by this window for this app.
        self.playback_files = set()
        super().__init__(*args, **kwargs)

    def release_tracks(self, keep=None):
        for file in self.playback_files.copy():
            if file == keep:
                continue
            try:
                file.unlink(missing_ok=True)
            except OSError:
                # Windows may release the decoder's handle asynchronously.
                # Retry with the next stream change or when closing.
                continue
            self.playback_files.discard(file)

    def stop_audio(self, *, release_effects=False):
        super().stop_audio(release_effects=release_effects)
        self.release_tracks()

    def closeEvent(self, event):
        super().closeEvent(event)
        self.release_tracks()

    def audio_message(self, msg):
        super().audio_message(msg)
        if not (self.active and self.active.get('id') == APP):
            return
        if msg.get('op') == 'start':
            file = Path(self.music.source().toLocalFile())
            if (re.fullmatch(r'music-\d+\.mp3', file.name)
                    and file.parent.resolve() == (self.state() / 'audio').resolve()):
                self.playback_files.add(file)
                self.release_tracks(keep=file)
        if msg.get('op') in ('start', 'volume'):
            self.music_output.setVolume(.56 * msg.get('volume', 70) / 100)

    def bridge_message(self, msg):
        super().bridge_message(msg)
        if msg['type'] == 'ready' and self.active and self.active.get('id') == APP:
            v = self.active['version']
            self.setWindowTitle(f'弯道邮差  {v}    |    Aster Desktop · ABI {abi}')
            self.log('W 油门，A / D 转向，空格漂移，K 车技，S 刹车，C 切视角，Enter 确认，Esc 暂停')
            if self.is_tour:
                self.setWindowTitle(self.windowTitle() + '    |    全邮路 · 独立存档')
                self.log('独立通关档。可从邮局的邮路查看每关的录像，或到车库选择任意车手。')
            print('Ready', APP, v, abi, flush=True)
        if msg['type'] in ('error','import-failed') or msg.get('error'):
            print('Desktop error:', msg.get('error') or msg.get('message'), flush=True)

    def error(self, message):
        print('Simulator:', message, flush=True)
        super().error(message)


def seed_progress(old_state, new_state):
    folders = [Path(s)/'osptek-p4'/APP/'data' for s in (old_state,new_state)]
    old, live = folders
    if not old.is_dir() or any(live.glob('station-*.sav')):
        return
    for name in ('station-a.sav','station-b.sav'):
        src=old/name
        if src.is_file() and 0 < src.stat().st_size <= 4096:
            live.mkdir(parents=True,exist_ok=True)
            with (live/name).open('xb') as target, src.open('rb') as source:
                shutil.copyfileobj(source,target)


def make_window(smoke=False, state=None, tour=False):
    # 1.0 can stay open while testing 1.1. Only copy validatable save slots
    # into the new isolated state once. Old recordings belong to shorter roads.
    player = not (state or smoke or tour)
    state = state or project/'build'/('desktop-qa' if smoke else 'desktop-tour-11' if tour else 'desktop-player-11')
    if player:
        seed_progress(project/'build'/'desktop-player', state)
    if tour:
        showcase.install(Path(state)/'osptek-p4'/APP/'data')
    args = desktop.parse_args(['--profile', 'osptek-p4', '--state', str(state), '--app', str(package)]
                              + (['--smoke'] if smoke else []))
    win = MailWindow(args)
    win.is_tour = tour
    win.awaiting_input = False
    win.mail_keys = Keys(win)
    QApplication.instance().installEventFilter(win.mail_keys)
    return win


if __name__ == '__main__':
    app = QApplication(sys.argv)
    app.setApplicationName('Aster Desktop')
    window = make_window(tour='--tour' in sys.argv)
    if '--quiet-start' in sys.argv:
        # Launching from a task should not start the soundtrack in an empty
        # room. Release only our own music mute on the first interaction.
        window.awaiting_input = True
        window.music_output.setMuted(True)
    if app.primaryScreen().availableGeometry().height() >= 1160:
        window.zoom.setCurrentIndex(1)
    window.show()
    sys.exit(app.exec())
