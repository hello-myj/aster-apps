"""Cut existing non-verbal performances. Does not use TTS or voice cloning.
Input MP3s are credited in res/efforts.txt. The source files are not required
to build from the prepared WAVs. Use --fetch to restore the source cache.
"""
from pathlib import Path
import hashlib, json, argparse, os, subprocess, wave
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
DEST=ROOT/'res'/'audio'
CACHE=ROOT/'build'/'efforts'
FF=os.getenv('FFMPEG',str(ROOT.parents[1]/'aster-sim/.tools/desktop/ffmpeg.exe') if os.name=='nt' else 'ffmpeg')
RATE=22050
# In and out points on the supplied recordings. Stretch only the effort,
# leaving each consonant and exhale attached to the actor who performed it.
CLIPS = {
    'ryo_hold':(731509,29.504,30.015,1,1),
    'ryo_release':(731509,29.996,30.47,1,1),
    'rei_hold':(213295,1.94,2.33,1,1),
    'rei_release':(213295,6.915,7.515,1,1),
    'saku_hold':(718967,1.746,2.113,1.04,.93),
    'saku_release':(695378,0,.399,1.03,.95),
    'shion_hold':(218908,4.17,4.46,1,.88),
    'shion_release':(218908,3.15,3.50,1,.94),
    'hina_hold':(368842,1.612,2.09,1,.91),
    'hina_release':(368842,2.091,2.48,1,.96),
}
def build(name,clip):
    number,start,end,speed,tempo=clip
    source=CACHE/(str(number)+'.mp3')
    meta=next(m for m in sources if m['source'].endswith(str(number)+'/'))
    if not source.is_file() and args.fetch:
        CACHE.mkdir(parents=True,exist_ok=True)
        raw=subprocess.check_output(['curl.exe' if os.name=='nt' else 'curl','-fsSL','--max-time','90',meta['download']])
        if hashlib.sha256(raw).hexdigest()!=meta['sha256']:raise ValueError('source mismatch')
        source.write_bytes(raw)
    if hashlib.sha256(source.read_bytes()).hexdigest()!=meta['sha256']:raise ValueError('source mismatch')
    filters=(f'atrim=start={start}:end={end},asetpts=PTS-STARTPTS,aresample={RATE},'
             f'asetrate={int(RATE*speed)},aresample={RATE},atempo={tempo},'
             'highpass=f=104,lowpass=f=8300')
    buf=subprocess.check_output([FF,'-v','error','-i',str(source),'-af',filters,'-ac','1','-ar',str(RATE),'-f','f32le','pipe:1'])
    a=np.frombuffer(buf,'<f4').copy()
    a-=a.mean()
    sig=np.flatnonzero(abs(a)>abs(a).max()*.026)
    a=a[max(0,sig[0]-135):min(len(a),sig[-1]+150)]
    a[:110]*=np.linspace(0,1,110)
    fade=min(len(a)//6,1100)
    a[-fade:]*=np.linspace(1,0,fade)
    a*=min(.82/max(abs(a)),.206/np.sqrt(np.mean(a*a)))
    path=DEST/('effort_'+name+'.wav')
    pcm=(a*32767).round().astype('<i2').tobytes()
    if not args.check:
        with wave.open(str(path),'wb') as f:
            f.setparams((1,2,RATE,0,'NONE',''))
            f.writeframes(pcm)
    with wave.open(str(path),'rb') as f:
        assert f.getparams()[:3]==(1,2,RATE) and f.readframes(f.getnframes())==pcm
    assert path.stat().st_size<=61440
    print(name,round(len(a)/RATE,3),'s',round(20*np.log10(max(abs(a))),1),'dBFS')
    return a

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true')
    parser.add_argument('--fetch',action='store_true')
    args=parser.parse_args()
    sources=json.loads((ROOT/'docs/effort-sources.json').read_text(encoding='utf-8'))
    pieces=[]
    for name,clip in CLIPS.items():
        pieces += [build(name,clip),np.zeros(int(RATE*(.21 if name.endswith('_hold') else .48)))]
    if not args.check:
        with wave.open(str(ROOT/'dist/Efforts.wav'),'wb') as f:
            f.setparams((1,2,RATE,0,'NONE',''))
            f.writeframes((np.concatenate(pieces)*32767).round().astype('<i2').tobytes())
