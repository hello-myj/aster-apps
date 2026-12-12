"""Load the actual AST through the PySide6 window, native core and app worker."""
from pathlib import Path
import os, sys, json
root = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'tools'))
os.environ.setdefault('QT_QPA_PLATFORM','offscreen')
from desktop import QApplication, QTimer, make_window, sim, abi
app=QApplication([])
window=make_window(smoke=True)
window.show()
app.setQuitOnLastWindowClosed(False)
out=root/'build'/'desktop-smoke'
out.mkdir(exist_ok=True,parents=True)
result={'runtime':str(sim),'abi':abi,'screens':[]}
def finish(code):
    result['log']=window.logs.toPlainText()[-1600:]
    print(json.dumps(result,ensure_ascii=True),flush=True)
    (out/'native.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
    window.close()
    app.exit(code)
def shot(name):
    if not window.active or window.screen.image.isNull():return
    image=window.screen.image
    assert image.width()==480 and image.height()==480
    image.save(str(out/(name+'.png')))
    result['screens'].append(name)
def tap(x,y):
    for event in (1,3):window.touch(event,x,y,0)
def send(code):
    for held in (True,False):window.impact_keys.send(code,held)
def play():
    if not window.active or window.screen.image.isNull():return
    watch.stop()
    result['version']=window.active['version']
    steps=[(450,lambda:shot('title')),(600,lambda:tap(58,263)),(1100,lambda:tap(146,179)),
           (1700,lambda:shot('crew')),(1750,lambda:tap(70,427)),(2850,lambda:shot('ready')),
           (3100,lambda:tap(234,82)),(3910,lambda:shot('charge')),(5350,lambda:shot('strike')),
           (6990,lambda:shot('spent')),(7380,lambda:send(1)),(8170,lambda:shot('pause')),
           (8350,lambda:finish(0 if window.active and len(result['screens'])==7 else 1))]
    for when,callback in steps:QTimer.singleShot(when,callback)
watch=QTimer()
watch.timeout.connect(play)
watch.start(100)
QTimer.singleShot(36000,lambda:finish(2))
sys.exit(app.exec())
