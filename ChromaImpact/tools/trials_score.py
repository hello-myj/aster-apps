"""Compose and render Dead Channel, the 1.3 trials score. No input samples."""
import argparse
import os
import shutil
import subprocess

import numpy as np
from scipy import signal

from boss_score import Session, chord, db, kit, level, phrase
from score import OUT, PI2, SIM_FFMPEG, SR, filter_, norm, timebase

BPM = 160
BOARD = ("Dm Dm Bb A7  Dm Bb Gm A7  Dm Bb Gm A7  "
         "Bb C Dm A7  Dm Bb Gm A7  F C Gm A7  Dm Bb Gm A7").split()
FILE = OUT / 'trials.mp3'
# Four-bar guitar-like call, then a higher answering register. The opening
# D-A-E is a compressed statement of the 300-meter unlock signature.
RIFF = [
    'D4:2 . A4 E5:2 F5 D5 . A4 D5:2 F5 E5 D5 A4',
    'Bb4:3 F4 Bb4 D5 F5:2 . D5:2 Bb4 A4 F4 D4:2',
    'G4:2 . D5 A5:2 Bb5 G5 . D5 G5:2 F5 D5 Bb4 G4',
    'A4:2 E5:2 G5:2 E5 C#5 . A4 C#5 E5 G5:2 E5 C#5',
    'D4:2 . A4 E5:2 F5 D5 . A4 D5:2 F5 G5 A5:2',
    'Bb5:3 A5 F5 D5 F5:2 Bb5 A5 F5 D5 Bb4 D5 F5:2',
    'G4:2 . D5 A5:2 Bb5 G5 . D5 G5:2 Bb5 A5 G5 D5',
    'A5:2 G5:2 E5 C#5 A4:2 . C#5 E5 G5 A5:2 E5 C#5',
]
BRIDGE = [
    'D5:6 . F5 A5:3 . Bb5:4',
    'G5:4 E5:2 D5:2 C5:6 G4:2',
    'A4:6 D5:2 F5:3 E5 D5 A4 F4:2',
    'E4:3 A4 C#5:4 E5:2 G5:2 A5 Bb5 A5 E5',
]
LIFT = [
    'F4:2 . C5 F5:2 G5 A5 . F5 A5 G5 F5 C5 A4 C5',
    'G4:2 . C5 E5:2 G5 C6 . G5 A5 G5 E5 D5 C5 G4',
    'G4 Bb4 D5 F5 G5:2 Bb5 A5 G5 F5 D5 Bb4 G4 A4 Bb4 D5',
    'A4 C#5 E5 G5 A5:2 C#6 A5 G5 E5 C#5 A4 C#5 E5 G5 A5',
]


class Trial(Session):
    """Share the arcade oscillators and mono mix, but score each part here."""
    def __init__(self):
        self.name = 'trials'
        self.bpm = BPM
        self.chart = BOARD
        self.steps = 16
        self.unit = 15/self.bpm
        self.size = round(len(BOARD)*240*SR/self.bpm)
        self.rng = np.random.default_rng(63014)
        self.drums = kit(self.rng)
        self.buses = {bus:np.zeros(self.size) for bus in ('bass','lead','harmony','beats','air')}
        self.duck = np.zeros(self.size)
        self.attack = 0

    def radio(self):
        # A dial passes through two carriers and locks to the low D. The
        # downbeat is clear as soon as the tuned, off-air signal opens.
        t = timebase(3.1)
        static = filter_(self.rng.normal(size=len(t)), (580,7540), 'band')
        whistle = np.sin(PI2*(161*t+217*(1.-np.exp(-t/.137))))
        noise = .066*static+.047*whistle*(.45+.55*np.sin(PI2*t*5.8))
        self.add('air',0,noise*np.minimum(1.,t*13)*np.exp(-t/1.06),1.)
        for p,f in ((.18,812.),(.36,580.),(.895,1432.)):
            x = timebase(.065)
            click = np.sin(PI2*x*f)*np.sin(PI2*x/.13)**4
            self.add('air',p/self.unit,click,.045)
        for a,k in ((4,74),(7,81),(10,88)):
            self.note(a,.96,k,'glass',.235,'lead')
        self.hit(12,'drain',.17)

    def rhythm(self,i,bridge,peak):
        if not i:
            self.radio()
            return
        if i in (4,12,16,20,24):
            self.hit(0,'crash',.26)
        if bridge:
            for k in (0,6,11):
                self.hit(k,'floor',.77)
            self.hit(8,'snare',.76)
            self.hit(8.08,'clap',.31)
            for k in (2,7,10,14):
                self.hit(k,'ride',.11)
        else:
            pattern = ((0,3,6,8,12,14),(0,4,7,10,12,15),
                       (0,4,6,8,11,14),(0,3,6,9,10,13))
            for k in pattern[i%4]:
                if i==27 and k>=10:
                    continue
                self.hit(k,'kick' if k%4 else 'floor',.73 if k%4 else .90)
            if i!=1:
                for k in (4,12):
                    if i==27 and k==12:
                        continue
                    self.hit(k,'brake',.68)
                    self.hit(k+.057,'snare',.39)
            for k in range(16):
                if (k%2 and i<4) or (i==27 and k>=10):
                    continue
                part = 'open' if k%4==2 and (peak or i%2) else 'hat'
                self.hit(k,part,self.rng.uniform(.085,.115)*(.90 if k%2 else 1.65))
            if i>=4 and i%2:
                self.hit(9,'rim',.24)
                self.hit(11,'rim',.16)
        if i%4==3 and i!=27:
            for j in range(6):
                self.hit(13+j*.5,'hat' if j%2 else 'snare',.09+j*.052)
            self.hit(6,'lift',.175)
        if i==27:
            self.hit(8,'steel',.56)
            self.hit(9,'drain',.34)

    def foundation(self,i,bridge,peak):
        if not i:
            return
        root, notes = chord(BOARD[i])
        # A 3+3+2 subdivision in the bass, punctured by two octave responses.
        if bridge:
            line = ((0,6,0),(7,1,12),(8,4,0),(13,2,7))
        elif i%2 or peak:
            line = ((0,2,0),(3,2,0),(6,1,12),(7,1,7),(8,2,0),(11,2,0),(14,1,7),(15,1,12))
        else:
            line = ((0,2,0),(3,2,0),(6,2,12),(8,2,0),(11,2,7),(14,2,12))
        for p,gate,shift in line:
            if i==27 and p>8:
                break
            self.note(p,.88*gate,root+shift,'metal' if i in (3,11,19,23,27) else 'engine',
                      .50 if not shift else .403,'bass')
        if i<2:
            return
        for j,n in enumerate(notes):
            if bridge or i in (2,3,20,21,22,23):
                self.note(.07*j,13.4,n,'strings',.127)
            if not bridge:
                for p in ((0,3,6,11) if peak else (2,10)):
                    if i<4 or (i==27 and p>8):
                        continue
                    self.note(p,1.15,n,'brass',.116)
        seq = (0,2,1,3,0,1,3,2)
        stride = 1 if i>=16 else 2
        for k in range(0,16,stride):
            if i==27 and k>8:
                break
            self.note(k,.91*stride,notes[seq[(k//stride)%8]]+12,'pluck',
                      .097 if k%2==0 else .063)

    def motif(self,i,bridge,peak):
        if i<4:
            if i in (1,2):
                self.note(11,1,74,'wire',.19,'lead')
                self.note(14,1,81,'wire',.21,'lead')
            if i==3:
                for k,n in enumerate((69,73,76,79,81,79,76,73)):
                    self.note(8+k,.73,n,'chip',.155+.018*k,'lead')
            return
        if bridge:
            line = BRIDGE[i-12]
        elif 20<=i<24:
            line = LIFT[i-20]
        else:
            line = RIFF[(i-4)%8]
        voice = 'ice' if bridge else 'laser' if i<16 else 'prism'
        for k,gate,n in phrase(line):
            if i==27 and k>8:
                break
            self.note(k,.82*gate,n,voice,.324 if gate>1 else .256,'lead')
            if i>=16 and gate>1:
                self.note(k+.05,gate*.76,n-12,'forge',.128,'lead')
            if peak and k%2==0:
                self.note(k+.025,.69,n,'chip',.093,'lead')
        if i==27:
            self.note(8,1,69,'laser',.24,'lead')

    def render(self):
        for i in range(len(BOARD)):
            self.attack = 16*i
            args = (i,12<=i<16,i>=20)
            self.rhythm(*args)
            self.foundation(*args)
            self.motif(*args)
        return self.mixdown()


def encode(ffmpeg):
    audio = Trial().render()
    subprocess.run([ffmpeg,'-hide_banner','-loglevel','error','-y','-f','f32le',
                    '-ar',str(SR),'-ac','1','-i','pipe:0','-c:a','libmp3lame',
                    '-b:a','64k','-ar',str(SR),'-ac','1','-compression_level','1',
                    '-id3v2_version','0',str(FILE)],input=audio.tobytes(),check=True)


def verify(ffmpeg):
    raw = FILE.read_bytes()
    assert len(raw)%288==0
    for p in range(0,len(raw),288):
        assert raw[p:p+2]==b'\xff\xfb' and raw[p+2]>>2==22 and raw[p+3]>>6==3
    data = subprocess.check_output([ffmpeg,'-loglevel','error','-i',str(FILE),'-f','f32le','pipe:1'])
    y = np.frombuffer(data,'<f4')
    assert len(y)==round(SR*len(BOARD)*240/BPM) and 35<=len(y)/SR<=50
    peak = db(np.max(np.abs(signal.resample_poly(y,4,1))))
    rms = level(y)
    band = level(filter_(y,(230,7000),'band',4))
    join = db(abs(y[-1]-y[0]))
    print(f'{FILE.name} {len(y)/SR:.2f}s {len(raw):,} B  true peak {peak:.1f} dBTP, '
          f'RMS {rms:.1f} dBFS, small speaker {band:.1f} dBFS, join {join:.1f} dBFS')
    assert peak < -1.5 and -19<rms<-11 and band>rms-8 and join < -32


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true')
    parser.add_argument('--ffmpeg',default=os.environ.get('FFMPEG') or shutil.which('ffmpeg') or str(SIM_FFMPEG))
    args = parser.parse_args()
    if not args.check:
        OUT.mkdir(parents=True,exist_ok=True)
        encode(args.ffmpeg)
    verify(args.ffmpeg)


if __name__=='__main__':
    main()
