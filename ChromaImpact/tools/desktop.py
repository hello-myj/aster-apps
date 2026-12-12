"""Launch the ABI 4.7 Aster Desktop and forward game keys to its WASM worker."""
from pathlib import Path
import os
import sys
import json

project = Path(__file__).resolve().parents[1]
workspace = project.parents[1]
roots = [workspace/'aster-sim-4e3835f', workspace/'aster-sim']
if os.environ.get('ASTER_SIM_ROOT'):
    roots.insert(0, Path(os.environ['ASTER_SIM_ROOT']))
for sim in roots:
    schema = sim/'src/sdk-compat.json'
    if schema.exists():
        abi = json.loads(schema.read_text(encoding='utf-8'))['abi']
        if tuple(map(int, abi.split('.')[:2])) >= (4, 7):
            break
else:
    raise SystemExit('Set ASTER_SIM_ROOT to Aster Desktop ABI 4.7 or newer.')
sys.path.insert(0, str(sim/'desktop'))
os.environ.setdefault('ASTER_DESKTOP_RGB565','1')
import main as desktop
from PySide6.QtCore import QObject, QEvent, Qt, QTimer
from PySide6.QtWidgets import QApplication

class Keys(QObject):
    # The desktop supports mouse and multi-touch natively. Its active
    # application bridge also accepts the SDK's standard key events.
    codes = {Qt.Key.Key_A:30,Qt.Key.Key_D:32,Qt.Key.Key_Left:105,Qt.Key.Key_Right:106,
             Qt.Key.Key_J:36, Qt.Key.Key_K:37,Qt.Key.Key_L:38,Qt.Key.Key_I:23,
             Qt.Key.Key_U:22,Qt.Key.Key_W:17,Qt.Key.Key_Up:103,Qt.Key.Key_Space:57,
             Qt.Key.Key_Escape:1,Qt.Key.Key_Return:28,Qt.Key.Key_Enter:28}
    def __init__(self, window):
        super().__init__(window)
        self.window=window
        self.down=set()
    def send(self, code, held):
        self.window.send_bridge(dict(type='key',code=code,pressed=held))
    def eventFilter(self, obj, ev):
        win=self.window
        typ=ev.type()
        if typ==QEvent.Type.ApplicationDeactivate or not win.active or win.overlay:
            if win.active:
                for code in self.down:
                    self.send(code,False)
            self.down.clear()
            return False
        if typ not in (QEvent.Type.KeyPress,QEvent.Type.KeyRelease) or not win.isActiveWindow():
            return False
        if win.active.get('id')!='aster.chromaimpact' or ev.modifiers() & (Qt.ControlModifier|Qt.AltModifier):
            return False
        code=self.codes.get(ev.key())
        if code is None:
            return False
        if not ev.isAutoRepeat():
            held=typ==QEvent.Type.KeyPress
            if held: self.down.add(code)
            else: self.down.discard(code)
            self.send(code,held)
        return True

class ImpactWindow(desktop.Window):
    def audio_message(self, message):
        super().audio_message(message)
        # Lower this title's music channel only. The native effects mixer
        # and the user's selected device volume remain independent.
        if (self.active and self.active.get('id')=='aster.chromaimpact' and
                message.get('op') in ('start','volume')):
            self.music_output.setVolume(.50*message.get('volume',70)/100)

    def bridge_message(self, message):
        super().bridge_message(message)
        if message['type']=='ready' and self.active:
            v=self.active['version']
            self.setWindowTitle(f'極彩夜行 · 重击 {v}    |    Aster Desktop · ABI {abi}')
            if getattr(self,'rivals_preview',False) and self.active['id']=='aster.chromaimpact':
                self.setWindowTitle(self.windowTitle()+'    |    招募对决 · 独立试玩')
                self.rivals_preview=False
                def open_crew():
                    if self.active and self.active['id']=='aster.chromaimpact' and not self.overlay:
                        for action in (1,3):
                            self.touch(action,65,265,0)
                QTimer.singleShot(550,open_crew)
            self.log('A / D 移动，J 攻击，K 闪避，空格跳跃，U 专属技，L 爆彩，I 极')
            print('Ready',self.active['id'],v,abi,flush=True)
        if message['type'] in ('error','import-failed') or message.get('error'):
            print('Desktop error:',message.get('error') or message.get('message'),flush=True)
    def error(self, message):
        print('Simulator:',message,flush=True)
        super().error(message)

def make_window(smoke=False,rivals=False):
    state=project/'build'/('desktop-qa' if smoke else 'desktop-player-140')
    if rivals:
        import subprocess
        state=project/'build'/'desktop-rivals-141'
        subprocess.run(['node','tests/recruit.cjs','--preview'],cwd=project,check=True)
    package=project/'dist/riscv/osptek-p4/aster.chromaimpact.ast'
    args=desktop.parse_args(['--profile','osptek-p4','--state',str(state),'--app',str(package)]
                            +(['--smoke'] if smoke else []))
    win=ImpactWindow(args)
    win.rivals_preview=rivals
    win.impact_keys=Keys(win)
    QApplication.instance().installEventFilter(win.impact_keys)
    return win

if __name__=='__main__':
    app=QApplication(sys.argv)
    app.setApplicationName('Aster Desktop')
    window=make_window(rivals='--rivals' in sys.argv)
    window.show()
    sys.exit(app.exec())
