"""Compose, synthesize, master and verify the Tidal Records soundtrack. No samples."""
from pathlib import Path
import subprocess, os, wave, sys
from zipfile import ZipFile, ZIP_STORED
from functools import lru_cache
import numpy as np
from scipy.signal import butter, sosfilt
ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT/'res'
ff = os.getenv('FFMPEG', str(ROOT.parents[1]/'aster-sim/.tools/desktop/ffmpeg.exe'))
album = '--album' in sys.argv
S = 48000 if album else 32000
# C major / A minor, with ninths voiced above the bass. Each phrase is two bars.
chords = {
    'C':(36,52,55,59,62), 'F':(41,52,57,60,67), 'G':(43,53,57,59,62),
    'A':(33,52,55,60,64), 'D':(38,53,57,60,64), 'E':(40,55,59,62,67),
    'B':(35,50,55,59,62), 'H':(41,53,57,62,65)}
# Name, BPM, changes, motif, answer, lead, groove (0=lilting, 1=skip, 2=brush, 3=air)
songs = [
 ('潮汐唱片社',96,'CFECFDGC','2.357.5.3..2.1..','5.6.3..2.5.3.2..','reed',1),
 ('贝壳里的早安',84,'CFEDCFDG','0..2.35.2..1.0..','4..3.2..1..0..1.','bell',0),
 ('风筝向东',114,'FCGAFEDG','3.4.5..3.2.10..2','345.7..6.5..3.2.','uke',1),
 ('雨滴咖啡馆',76,'DAEGFEDA','..2.1..0.1.2..4.','.5.32..1..0.2...','keys',2),
 ('日落双人舞',104,'CAGFFEDG','5..4.3.25..3.2..','0.2.31..2..1.3.4','reed',1),
 ('鲸的长音',64,'AEFCDFAE','4.....2..0..1...','2...4...5..6.5..','glass',3),
 ('灯塔的第一面',90,'FECADFGC','2..3.57.6..5.3..','4.5.2..3.1..0...','bell',0),
 ('拾音成功',108,'FGCC','2.3.4.5.7.......','5...7...5.......','bell',4),
 ('归航小调',80,'DAFC','0.1.2.3.5..4.3..','2.3.2..1.0......','keys',4)]
pi = np.pi
@lru_cache(None)
def tone(kind,n,ms):
    t = np.arange(int(S * ms / 1000)) / S
    f = 440*2**((n-69)/12)
    p = 2*pi*f*t
    def env(attack, decay):
        return -np.expm1(-t/attack) * np.exp(-t/decay) * np.minimum(1.,(t[-1]-t)/min(ms*.00035,.12))
    if kind in ('bell','glass','keys','uke'):
        a = {'keys':.32,'glass':.09,'bell':.56,'uke':.74}[kind]
        y = np.sin(p + a*np.exp(-t*8)*np.sin(p*2.001))
        y += a*(.45*np.sin(p*2.006)+.26*np.sin(p*3.996))*np.exp(-t*5)
        y += .16*np.sin(p*.997)
        return y * env(.002 if kind!='glass' else .072,{'keys':.48,'glass':1.4,'bell':.35,'uke':.18}[kind])
    if kind == 'reed':
        v = p+.10*np.sin(2*pi*5*t)*np.minimum(1,t*3)
        return (np.sin(v)+.25*np.sin(v*2.002)+.07*np.sin(v*3))*env(.024,.54)
    if kind == 'pad':
        return (.48*np.sin(p*.996)+.48*np.sin(p*1.004)+.15*np.sin(2*p))*env(.18,2.2)
    if kind == 'bass':
        return (np.sin(p)+.28*np.sin(2*p)+.19*np.sin(3*p)*np.exp(-t*12))*env(.009,.31)
    rng = np.random.default_rng(195+n)
    noise = rng.normal(size=len(t))
    if kind=='kick':
        return np.sin(2*pi*(55*t-2.15*np.exp(-t*44)))*env(.001,.084)
    if kind=='rim':
        return (np.sin(p*3.6)+.6*np.sin(p*1.4)+noise*.53)*env(.0006,.022)
    return sosfilt(butter(2,6900,fs=S,btype='highpass',output='sos'),noise)*env(.001,.029)
def render(i):
    name,bpm,seq,a,b,voice,style = songs[i]
    rng=np.random.default_rng(11+i)
    beat = 60/bpm
    bars=4 if style==4 else 24
    length=round(beat*4*bars*S)
    buf=np.zeros((length+S*6,2))
    def put(when,kind,n,dur,vol,pan=0.):
        start=round(when*beat*S)
        y=tone(kind,n,round(beat*dur*1000))
        buf[start:start+len(y)] += y[:,None]*vol*np.array([1-pan,1+pan])
    scale=[60,62,64,67,69,72,74,76,79,81]
    for bar in range(bars):
        t=4*bar
        chord=chords[seq[bar%len(seq)]]
        bridge=8<=bar<16
        if style in (0,3,4) or bridge:
            for k,n in enumerate(chord[1:]):
                put(t,'pad',n,4.6,.075,(-1)**k*.53)
        pattern=([0,2.5],[0,1.5,2.5,3.5],[.0,1.65,3.2],[0],[0,2])[style]
        for j,off in enumerate(pattern):
            for k,n in enumerate(chord[1:]):
                put(t+off+.026*k,'uke' if style==1 else 'keys',n,1.9,.096 if j==0 else .057,(k-1.5)*.29)
        for j in range(8):
            if (style in (0,3) or bridge) and j not in (0,4):
                put(t+j*.5,'bell' if style==3 else 'uke',chord[1+(j+bar)%4]+12,.84,.071 if bridge else .043,(-1)**j*.44)
        for k,off in enumerate(([0,2,3.5],[0,1.5,2.5,3],[0,2,3.6],[0,2.5],[0])[style]):
            put(t+off,'bass',chord[0]+[0,7,12,7][k],1.95,.29 if k==0 else .2)
        if style<3 and (bar not in (0,8,15,23)):
            put(t,'kick',30,.7,.32)
            put(t+(2.5 if style==1 else 2),'kick',30,.65,.22)
            for k in (1,3): put(t+k,'rim',70+i,.34,.095,.18)
            for k in range(8):
                put(t+.5*k+(.113 if k%2 and style==2 else 0),'hat',k,.35,.038 if k%2 else .021,-.32)
        motif=[a,b,a,b][(bar//2)%4]
        notes=motif[8*(bar%2):8*(bar%2+1)]
        for j,v in enumerate(notes):
            if v=='.':continue
            n=int(v)
            n = (8-n if bridge and bar<12 else n)
            if bar%8 in (6,7) and n>1 and style!=4: n-=2
            delay = (.098 if j%2 and style==2 else 0)
            duration=next((d*.5 for d,x in enumerate(notes[j+1:],1) if x!='.'), (8-j)*.5)
            when=t+j*.5+delay
            put(when,voice if not bridge else 'keys',scale[n],duration+.48,.25+rng.uniform(-.018,.018),.08)
            if (bar>=16 or style==4) and j%2==0:
                put(when+.04,'glass',scale[n]+12,duration+.66,.088,-.27)
        if bar%4==3 and style!=4:
            for k in range(3):
                put(t+2.5+.5*k,'bell',chord[3-k]+12,.81,.07,-.51)
    # Cross-channel early reflections and beat echoes, wrap tails at musical boundaries.
    for dt,gain in ((.031,.101),(.063,.072),(.113,.056),(.75*beat,.124),(1.5*beat,.062)):
        n=int(dt*S)
        buf[n:] += buf[:-n,::-1]*gain
    mix=buf[:length]
    if style!=4:mix[:len(buf)-length]+=buf[length:]
    else:mix[-S:] *= np.linspace(1,0,S)[:,None]
    mix=np.tanh(mix*.81)
    mix*=min(.51/abs(mix).max(),.098/np.sqrt(np.mean(mix**2)))
    if album:
        path=ROOT/'dist'/'OST'/f'{i+1:02d} {name}.flac'
        path.parent.mkdir(parents=True,exist_ok=True)
        master=mix.astype('<f4')
        cmd=[ff,'-loglevel','error','-y','-f','f32le','-ar',str(S),'-ac','2','-i','-',
             '-metadata','title='+name,'-metadata','artist=Tidal Records','-metadata','album=潮汐唱片社',
             '-metadata',f'track={i+1}/9','-c:a','flac','-sample_fmt','s32','-bits_per_raw_sample','24',str(path)]
        subprocess.run(cmd,input=master.tobytes(),check=True)
        raw=subprocess.check_output([ff,'-loglevel','error','-i',str(path),'-f','f32le','-'])
        error=np.max(abs(np.frombuffer(raw,'<f4').reshape(-1,2)-master))
        assert error<2**-22
        print(path.name,round(length/S,2),'seconds, round-trip error',error,flush=True)
        return
    path=OUT/f'{i}.mp3'
    subprocess.run([ff,'-loglevel','error','-y','-f','s16le','-ar',str(S),'-ac','2','-i','-',
                    '-metadata','title='+name,'-metadata','artist=Tidal Records','-c:a','libmp3lame','-b:a','128k',str(path)],
                   input=(mix*32767).astype('<i2').tobytes(),check=True)
    raw=subprocess.check_output([ff,'-loglevel','error','-i',str(path),'-f','f32le','-'])
    x=np.frombuffer(raw,'<f4')
    assert .2<abs(x).max()<.65 and abs(len(x)-2*length)<S
    print(i,name,round(length/S,2),round(20*np.log10(abs(x).max()),2),'dBFS',flush=True)
def effects():
    for i,d in enumerate((.52,.61,.34,1.02)):
        t=np.arange(round(22050*d))/22050
        p=2*pi*t*523.251
        if i==0: y=(np.sin(p)+.33*np.sin(2.01*p)*np.exp(-t*13)+.14*np.sin(p*4.01))*np.exp(-t*8)
        if i==1: y=(np.sin(p+.4*np.sin(p*3.01)*np.exp(-t*10))+.2*np.sin(p*2.003))*np.exp(-t*6)
        if i==2: y=(np.sin(2*pi*(340*t-2.7*np.exp(-t*26)))+.18*np.sin(p*2))*np.exp(-t*13)
        if i==3:
            y=0
            for j,n in enumerate((0,4,7,12,16)):
                u=np.maximum(t-j*.073,0)
                y=y+np.sin(2*pi*523.251*2**(n/12)*u)*np.exp(-u*5)*np.minimum(1,u*400)
        y*=np.minimum(1,t*630)*np.minimum(1,(d-t)*24)
        with wave.open(str(OUT/f'fx{i}.wav'),'wb') as w:
            w.setparams((1,2,22050,0,'NONE','not compressed'))
            w.writeframes((y/abs(y).max()*9900).astype('<i2').tobytes())
if __name__=='__main__':
    if not album:effects()
    for i in range(len(songs)):render(i)
    if album:
        with ZipFile(ROOT/'dist/TidalRecords-OST.zip','w',ZIP_STORED) as archive:
            for i,(name,*_) in enumerate(songs):
                path=ROOT/'dist'/'OST'/f'{i+1:02d} {name}.flac'
                archive.write(path,path.name)
            for stem in ('cover','album'):
                archive.write(ROOT/'art'/f'{stem}.png',f'{stem}.png')
