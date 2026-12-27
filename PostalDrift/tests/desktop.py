"""Exercise the shipped package in the native Qt desktop and worker."""
import json
import os
import sys
import tempfile
from pathlib import Path
from time import monotonic

root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'tools'))
os.environ.setdefault('QT_QPA_PLATFORM','offscreen')
from desktop import QApplication,QTimer,make_window,sim,abi
from PySide6.QtCore import Qt
from PySide6.QtTest import QTest

app=QApplication([])
state=tempfile.TemporaryDirectory(dir=root/'build',ignore_cleanup_errors=True)
tour='--tour' in sys.argv
song='--song' in sys.argv
out=root/'build'/('desktop-gallery' if tour else 'desktop-theme' if song else 'desktop-smoke')
out.mkdir(exist_ok=True)
w=make_window(smoke=True,state=state.name,tour=tour)
# Keep both test buses local, without modifying the computer's mixer.
w.music_output.setMuted(True)
w.flush_audio=lambda: w.pcm_queue.clear()
pcm=bytearray()
vocals=bytearray()
positions={}
class AudioTrace:
    def reset(self,source): pass
    def add(self,source,data,**kwargs):
        if source=='effects': pcm.extend(data)
        if source=='music': vocals.extend(data)
    def abort(self): pass
w.record_audio=AudioTrace()
w.show()
w.raise_()
w.activateWindow()
app.setActiveWindow(w)
app.setQuitOnLastWindowClosed(False)
record={'sim':str(sim),'abi':abi,'images':[],'messages':[]}
start=monotonic()
send_bridge=w.send_bridge
def audit(msg):
    if msg.get('type')=='key':
        print('Qt key',msg,w.isActiveWindow(),w.overlay,flush=True)
        record.setdefault('keys',[]).append(msg)
    return send_bridge(msg)
w.send_bridge=audit
original=w.bridge_message
def listen(msg):
    if msg.get('type') in ('log','error','import-failed'):
        record['messages'].append(msg.get('message',str(msg)[:160]))
    original(msg)
w.bridge_message=listen
def finish(code):
    record['elapsed']=round(monotonic()-start,3)
    record['log']=w.logs.toPlainText()[-2000:]
    samples=memoryview(pcm).cast('h')
    record['pcm_frames']=len(samples)//2
    record['peak']=max((abs(s) for s in samples),default=0)
    record['music_ms']=positions
    record['last_position']=w.music.position()
    record['music_frames']=len(vocals)//4
    record['music_peak']=max(map(abs,memoryview(vocals).cast('h')),default=0)
    if song:
        record['theme_length_ms']=w.music.duration()
        if not (209500<=w.music.duration()<=209730 and 49300<positions.get('chorus',0)<55000
                and record['music_peak']>50):code=4
    w.record_audio=None
    if not record['peak'] or record['peak']>=32767 or max(positions.values(), default=0)<500:code=3
    print(json.dumps(record,ensure_ascii=True),flush=True)
    (out/'trace.json').write_text(json.dumps(record,ensure_ascii=False,indent=2),encoding='utf-8')
    w.close()
    app.exit(code)
def shot(name):
    if not w.active or w.screen.image.isNull(): return
    im=w.screen.image
    positions[name]=w.music.position()
    assert im.width()==480 and im.height()==480
    if name=='pause':record['paused']=im.pixelColor(80,160).red()>210
    if name=='running':record['running']=im.pixelColor(265,439).blue()>100
    if name=='exit-film':record['exited']=im.pixelColor(24,215).red()>219
    im.save(str(out/(name+'.png')))
    record['images'].append(name)
def click(x,y):
    for phase in (1,3):w.touch(phase,x,y,0)
def play():
    if not w.active or w.screen.image.isNull(): return
    watch.stop()
    app.setActiveWindow(w)
    print('QT focus',w.isActiveWindow(),w.overlay,flush=True)
    record['id']=w.active['id']
    record['version']=w.active['version']
    assert record['id']=='aster.postaldrift'
    steps=[(500,lambda:shot('title')),(780,lambda:click(237,439)),(1180,lambda:shot('letter')),
           (1400,lambda:click(431,30)),(2100,lambda:shot('line')),
           (3540,lambda:QTest.keyPress(w,Qt.Key.Key_Space)),
           (3950,lambda:QTest.keyRelease(w,Qt.Key.Key_Space)),
           (5720,lambda:shot('first')),
           (6780,lambda:QTest.keyPress(w,Qt.Key.Key_Space)),
           (7760,lambda:shot('corner')),
           (8210,lambda:QTest.keyRelease(w,Qt.Key.Key_Space)),
           (8520,lambda:shot('boost')),
           (10200,lambda:QTest.keyClick(w,Qt.Key.Key_Escape)),
           (10600,lambda:shot('pause')),
           (11400,lambda:finish(0 if len(record['images'])==7 and len(record.get('keys',[]))==6 and record.get('paused') else 1))]
    if tour:
        steps=[(520,lambda:shot('unlocked')),(880,lambda:click(48,437)),
               (1320,lambda:click(82,339)),(1700,lambda:shot('last-route')),
               (1840,lambda:click(363,165)),(2260,lambda:shot('record')),
               (2550,lambda:click(131,371)),(3200,lambda:shot('leader')),
               (4270,lambda:click(255,432)),(4780,lambda:click(254,434)),
               (5500,lambda:shot('running')),(6800,lambda:shot('shadow')),
               (7190,lambda:QTest.keyClick(w,Qt.Key.Key_Escape)),
               (9340,lambda:shot('exit-film')),
               (10380,lambda:finish(0 if len(record['images'])==7 and
                  any('delivered 36' in s for s in record['messages']) and record.get('running') and record.get('exited') else 2))]
    if song:
        def sync_verse():
            w.music.setPosition(49100)
            w.send_bridge(dict(type='audio-feedback',session=w.music_session,event='started',
                               durationMs=w.music.duration(),positionMs=49100))
        steps=[(580,lambda:click(354,368)),(1340,sync_verse),
               (2480,lambda:shot('chorus')),(3160,lambda:click(30,26)),
               (3650,lambda:click(241,434)),(4110,lambda:click(433,27)),
               (5260,lambda:QTest.keyClick(w,Qt.Key.Key_C)),
               (6920,lambda:QTest.keyPress(w,Qt.Key.Key_W)),
               (8710,lambda:shot('seat')),(9090,lambda:QTest.keyRelease(w,Qt.Key.Key_W)),
               (9390,lambda:QTest.keyClick(w,Qt.Key.Key_C)),
               (9870,lambda:shot('follow')),
               (10890,lambda:finish(0 if len(record['images'])==3 and positions.get('follow',0)>56000 else 1))]
    # A single ordered queue avoids early coarse timers interleaving keys
    # with later screenshots, especially when offscreen rendering is busy.
    start_at=monotonic()
    def advance():
        while steps and (monotonic()-start_at)*1000>=steps[0][0]:
            _,fn=steps.pop(0)
            fn()
        if not steps: driver.stop()
    driver.timeout.connect(advance)
    driver.start(10)
driver=QTimer()
driver.setTimerType(Qt.TimerType.PreciseTimer)
watch=QTimer()
watch.timeout.connect(play)
watch.start(120)
QTimer.singleShot(40000,lambda:finish(2))
sys.exit(app.exec())
