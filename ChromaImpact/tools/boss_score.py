"""Seven non-vocal arcade scores. Original sequencing, no audio inputs.
Run with --check for read-only validation of existing MP3 files.
"""
import argparse
import os
import shutil
import subprocess
from functools import lru_cache

import numpy as np
from scipy import signal

from score import OUT, SIM_FFMPEG, SR, PI2, env, filter_, hz, make_kit, norm, pitched, timebase

# Each chord gets one bar. Melodies use sixteenth-note lengths, except for
# White Tide in compound metre (four groups of three eighths). A dot rests.
# The closing bar of each form is a pickup into bar 1, not a fade.
CHART = {
    'boss1': (
        112, 'forge', 'blade',
        'Dm Eb Dm A7 Dm Eb Bb A7 Gm Bb Dm C Gm Eb Dm A7',
        [
            'D4:2 . D4:2 . A4:3 . F4:2 E4:2 D4:2',
            'Eb4:5 . Bb3:2 .:2 G4:2 F4 Eb4:3',
            'D4:2 . D4:2 . A4:3 . C5:2 A4:2 F4:2',
            'E4:4 . C#4:3 .:2 A3:2 C#4:2 E4:2',
            'D4:2 . D4:2 . A4:2 . D5:3 C5:2 A4:2',
            'Bb4:4 . G4:2 F4 Eb4:4 .:2 G4:2',
            'F4:2 . F4:2 . D4:3 . Bb3:2 D4:2 F4:2',
            'E4:3 C#4 A3:4 .:4 A4:2 E4:2',
            'G4:6 A4:2 Bb4:3 . D5:3',
            'F5:4 D5:3 C5 Bb4:4 A4:3',
            'A4:6 D5:2 F5:3 . E5:2 D5:2',
            'C5:6 G4:2 E4:3 G4:2 C5:2',
            'G4:2 . G4:2 . D5:3 . Bb4:2 A4:2 G4:2',
            'Eb4:3 Bb3 Eb4:3 G4 Bb4:3 . G4:3',
            'F4:2 . D4:2 . A4:3 . C5:2 A4:2 F4:2',
            'E4:4 . C#4:3 A3:2 .:2 C#4 E4 A4:2',
        ]),
    'boss2': (
        131, 'laser', 'chip',
        'F#m D E C#m F#m D Bm C#7 Bm A D C#7 F#m D E C#m F#m D E C#7',
        [
            'C#5:2 . A4 C#5:2 . E5 F#5:3 . E5:2 C#5:2',
            'D5:2 . F#5:3 .:2 A5:2 G#5 F#5 E5:2 D5:2',
            'B4:2 . G#4 B4:2 . D5 E5:3 . D5:2 B4:2',
            'C#5:4 . G#4:2 B4 C#5:3 . E5:2 C#5:2',
            'C#5:2 . A4 C#5:2 . E5 F#5:3 . A5:2 G#5:2',
            'F#5:4 . A4:2 C#5 D5:3 . E5:2 F#5:2',
            'D5:2 . B4 D5:2 . F#5 A5:2 F#5:2 E5 D5 C#5:2',
            'G#4:3 B4 C#5:4 .:2 E#5:2 G#5:2 E#5:2',
            'B4:6 C#5:2 D5:4 . F#5:3',
            'E5:6 C#5:2 A4:4 . C#5:3',
            'D5:3 E5 F#5:4 . A5:3 G#5:2 F#5:2',
            'G#5:4 E#5:2 C#5:2 B4:2 G#4:2 C#5:3',
        ]),
    'boss3': (
        172, 'rail', 'wire',
        'Fm Db Eb C7 Fm Db Ab C7 Bbm Fm Db Eb Bbm Ab Gdim C7 Fm Db Eb C7 Fm Db Ab C7',
        [
            'F4:3 . C5:2 F5:3 . Eb5:2 C5:2 Ab4:2',
            'Bb4:2 Ab4 F4 Db4:4 .:2 Ab4:3 F4:2',
            'Eb4:3 . Bb4:2 Eb5:3 . Db5:2 Bb4:2 G4:2',
            'C5:6 .:2 G4:2 . E4 G4:2 Bb4:2',
            'F4:3 . C5:2 F5:3 . Ab5:2 G5:2 F5:2',
            'Db5:4 F5:2 Ab5:2 F5:4 . Eb5:3',
            'C5:4 . Bb4:3 Ab4:2 . Eb4 G4:2 Ab4:2',
            'G4:2 E4 C4 G4:3 . C5:4 E5:2 G5:2',
            'F5:6 .:2 Db5:4 C5:2 Bb4:2',
            'Ab4:4 C5:3 . F5:6 .:2',
            'Ab5:4 . F5:3 Db5:3 . F5:4',
            'Eb5:4 G5:2 F5:2 Bb4:6',
            'F5:3 . F5:3 . Bb5:2 Ab5:2 F5:2 Db5:2',
            'Eb5:4 C5:3 . Ab4:4 Bb4:2 C5:2',
            'Db5:4 Bb4:4 G4:4 Bb4:2 Db5:2',
            'C5:3 . E5:3 . G5:3 . C6:2 G5:2',
        ]),
    'boss4': (
        106, 'ice', 'glass',
        'Gm Eb Bb F Gm Eb Cm D7 Eb F Gm Dm Eb Cm Dsus D7',
        [
            'G4:2 D5 Bb4:3 A4:2 G4 F4:3',
            'Eb4:3 . Bb4 G4 Eb4:2 G4 Bb4:3',
            'D5:2 F5 D5:2 Bb4 A4:2 Bb4 D5:3',
            'C5:5 . A4:2 C5 F4:2 A4',
            'G4:2 D5 Bb4:3 D5:2 F5 G5:3',
            'Eb5:3 . D5 Bb4 G4:2 Bb4 Eb5:3',
            'C5:2 G4 Eb4:2 G4 Bb4:2 C5 Eb5:3',
            'D5:3 A4:2 F#4 D4:3 F#4 A4 C5',
            'Bb4:4 . G4 Eb5:4 D5:2',
            'C5:4 . A4 F5:4 Eb5:2',
            'D5:2 G5 Bb5:3 G5:2 F5 D5:3',
            'A4:3 . F4 A4 D5:3 C5:2 A4',
            'G4:2 Eb5 Bb4:3 D5:2 Eb5 G5:3',
            'Eb5:2 D5 C5:3 G4:2 C5 Eb5:3',
            'D5:2 G5 D5:3 A4:2 G4 D4:3',
            'F#4:2 A4 C5:2 D5 A4:3 . F#4 A4',
        ]),
    'boss5': (
        100, 'organ', 'blade',
        'C#m B A G#7 C#m B F#m G#7 A E D#dim G#7 C#m A F#m G#7',
        [
            'C#5:5 B4 G#4:2 .:2 E4:2 G#4:2 C#5:2',
            'D#5:3 F#5 D#5:2 B4:2 F#4:4 .:2 D#4:2',
            'E4:2 A4:2 C#5:4 B4:3 A4 G#4:2 E4:2',
            'D#4:4 . G#4:3 B#4:4 G#4:3',
            'C#5:4 B4 G#4 E4:2 .:2 G#4:2 C#5:2 E5:2',
            'F#5:3 E5 D#5:2 B4:2 D#5:4 . B4:3',
            'A4:4 C#5:2 E5:2 A5:4 G#5:2 F#5:2',
            'G#5:4 D#5:3 B#4 G#4:4 B#4:2 D#5:2',
            'E5:6 C#5:2 A4:4 E4:2 A4:2',
            'G#4:4 . B4:3 E5:4 D#5:2 B4:2',
            'F#4:4 A4:2 C5:2 D#5:4 C5:2 A4:2',
            'G#4:6 B#4:2 D#5:3 . F#5:2 D#5:2',
            'C#5:3 G#4 C#5:2 E5:2 G#5:4 E5:2 C#5:2',
            'E5:4 C#5:3 A4 E4:2 A4:2 C#5:2 E5:2',
            'F#5:3 E5 C#5:2 A4:2 F#4:4 A4:2 C#5:2',
            'D#5:4 B#4:2 G#4:2 D#4:2 G#4 B#4 D#5:2 G#5:2',
        ]),
    'boss6': (
        156, 'prism', 'blade',
        'Em C G D Em C Am B7 C D Em G C Am F#dim B7 Em C G D Em C Am B7',
        [
            'E5:2 . B4 E5:2 F#5:2 G5:3 . B5:2 G5:2',
            'E5:2 . C5 G4:4 .:2 E5:2 D5:2 C5:2',
            'D5:2 . B4 D5:2 E5:2 G5:3 . B5:2 A5:2',
            'F#5:4 E5 D5 A4:2 . D5:3 F#5:2 A5:2',
            'E5:2 . B4 E5:2 F#5:2 G5:3 . B5:2 D6:2',
            'C6:3 B5 G5:2 E5:2 C5:3 . G5:2 E5:2',
            'A5:3 G5 E5:2 C5:2 E5:3 . A5:2 G5:2',
            'F#5:4 D#5:3 B4 A4:2 B4:2 D#5:2 F#5:2',
            'G4:5 C5:3 E5:5 D5:3',
            'A4:5 D5:3 F#5:5 E5:3',
            'B4:5 E5:3 G5:4 B5:2 G5:2',
            'D5:4 B4:3 . G4:3 . B4:2 D5:2',
            'C5:2 . G4 C5:2 D5:2 E5:3 . G5:2 E5:2',
            'A4:2 . E4 A4:2 B4:2 C5:3 . E5:2 C5:2',
            'C5:3 A4 F#4:3 . A4:4 C5:2 F#5:2',
            'B4:3 . D#5:3 . F#5:3 . B5:2 F#5:2',
        ]),
    'district6': (
        119, 'glass', 'reed',
        'Em C G D Em C Am B7 Am D G C Am C D B7',
        [
            'E4:3 . B4:2 E5:2 F#5:2 G5:4 .:2',
            'E5:6 .:2 C5:3 B4 G4:4',
            'D4:3 . B4:2 D5:2 E5:2 G5:4 .:2',
            'F#5:5 . D5:2 A4:5 .:2',
            'E4:3 . B4:2 E5:2 F#5:2 G5:4 B5:2',
            'G5:3 E5 C5:4 .:2 E5:2 G5:2 E5:2',
            'A4:3 . C5:2 E5:2 A5:3 . G5:2 E5:2',
            'F#5:4 D#5:4 B4:3 . D#5:2 F#5:2',
            'E5:5 C5:3 A4:4 .:2 C5:2',
            'D5:5 E5:3 F#5:4 A5:2 F#5:2',
            'G5:4 D5:4 B4:3 . D5:2 G5:2',
            'E5:5 . G5:2 C6:3 B5 G5:4',
            'A5:4 E5:4 C5:3 . B4:2 A4:2',
            'G4:3 . C5:4 E5:4 D5:2 C5:2',
            'A4:3 . D5:4 F#5:3 . A5:2 F#5:2',
            'B4:4 F#5:3 . D#5:4 B4:2 F#4:2',
        ]),
}


def midi(key):
    n = int(key[-1])*12 + 12 + {'C':0,'D':2,'E':4,'F':5,'G':7,'A':9,'B':11}[key[0]]
    return n + key.count('#') - key.count('b')


def phrase(text):
    start = 0
    for token in text.split():
        key, _, units = token.partition(':')
        length = int(units or 1)
        if key != '.':
            yield start, length, midi(key)
        start += length
    assert start <= 16, text


def chord(key):
    for quality, intervals in [('dim',(0,3,6,9)),('sus',(0,5,7,12)),
                               ('7',(0,4,7,10)),('m',(0,3,7,14)),('',(0,4,7,14))]:
        if key.endswith(quality):
            root = midi(key.removesuffix(quality)+'2')
            break
    if root > 40:
        root -= 12
    voicing = sorted(n+root+12+(12 if n+root<38 else 0) for n in intervals)
    return root, voicing

@lru_cache(maxsize=300)
def instrument(kind, note, ms):
    """One-shot mono voices, cached across all tracks. Velocities live in the score."""
    length, f = ms/1000, hz(note)
    if kind in ('pluck','glass','reed','pad','brass','rhodes','slap'):
        return pitched(kind,note,length,1.)
    tail = .45 if kind in ('organ','ice','bell') else .088
    t = timebase(length+tail)
    ph = PI2*f*t
    p = ph + .137*np.sin(t*34)*np.minimum(1.,t*6)
    p -= PI2*f*.0009*(1-np.exp(-t/.017))

    def envelope(x, a=.003, decay=.105, sustain=.68):
        return x*env(t,a,decay,sustain,length,tail)

    def edge(x, drive):
        return filter_(np.tanh(drive*x), min(f*9+1300,6700))

    def saw(q, harmonics):
        return sum(np.sin(q*k)/k for k in range(1,min(harmonics+1,int(11000/f)+1)))

    if kind=='forge':
        # Ring-modulated metal on top of a bent saw stack. Double stop at the fifth.
        s = saw(p,9) + .68*saw(.993*p,7) + .46*saw(p*1.498,6)
        s += 1.24*np.exp(-t/.057)*np.sin(p*3.13)*np.sin(p*6.47)
        s += .31*np.sin(p*4.008+.42*np.sin(p*.50))
        return envelope(edge(s,1.37), .002,.096,.55)
    if kind=='blade':
        s = (saw(p,13)+.7*saw(p*1.007,11)+.63*saw(p*.996,12))
        s += .73*np.sin(.5*p)
        return envelope(edge(s,.87), .006,.12,.65)
    if kind=='laser':
        s = np.sin(p+.74*np.sin(p*2+.14)*np.exp(-t/.078))
        s += .69*saw(p*1.004,8)+.52*saw(.995*p,9)
        s += .29*saw(p*.498,11)
        return envelope(edge(s,1.03), .002,.12,.41)
    if kind=='chip':
        s = np.sin(p) + .32*np.sin(3*p) + .15*np.sin(5*p) + .24*np.sin(p*2.005)
        return envelope(edge(s,1.04), .003,.08,.35)
    if kind=='rail':
        # A moving filter envelope made from a dark and a bright oscillator bus.
        s = saw(p,12)+.78*saw(p*.993,11)+.43*saw(2.006*p,6)
        q = edge(s+.55*np.sin(p*.50),1.22)
        return envelope(.78*q+.51*filter_(q,1180)*np.exp(-t/.090),.003,.125,.62)
    if kind=='wire':
        return envelope(np.sin(p+.73*np.sin(p*1.994)*np.exp(-t/.031))+
                        .17*np.sin(p*2.008),.006,.165,.31)
    if kind=='ice':
        s = np.sin(p+.64*np.sin(p*2.01)*np.exp(-t/.065))
        s += .42*np.sin(p*1.004+.45)+.33*np.sin(2*p)+.19*np.sin(3.008*p)
        return envelope(.72*s,.014,.32,.48)
    if kind=='organ':
        # Lower principal and two overtones evoke the tower's hard surfaces.
        s = np.sin(p)+.50*np.sin(.5*p)+.48*np.sin(2*p)+.35*np.sin(3*p)+.17*np.sin(4.002*p)
        return envelope(np.tanh(.8*s),.018,.13,.9)
    if kind=='prism':
        q = edge(saw(p,9)+.63*saw(.994*p,11)+.37*saw(p*.5,8),1.32)
        return envelope(q+.19*np.sin(p*2.005+.27),.004,.128,.73)
    if kind=='bell':
        s = np.sin(p)+.51*np.sin(p*2.018)+.24*np.sin(p*3.074)+.13*np.sin(p*4.168)
        return envelope(s*.58,.006,.255,.12)
    if kind=='strings':
        x = sum(saw(p*(1+j*.0037)+j*.24,7) for j in (-2,-1,0,1,2))
        return envelope(filter_(x/5,2300),.079,.32,.65)
    if kind in ('sub','reedbass','engine','metal'):
        v = ph + PI2*f*.0012*(1-np.exp(-t/.008))
        # The sub fundamental gets a separate channel. Upper partials and a
        # slower-moving metallic layer carry the line on a small loudspeaker.
        low = np.sin(v)+.38*np.sin(2*v)
        if kind=='sub':
            s = .8*low + .33*np.sin(3*v)+.2*np.sin(4*v)
        elif kind=='metal':
            mod = np.sin(2*v+.69*np.sin(PI2*t*3.8))
            s = .82*low + .81*np.sin(3*v+(1.15+2.5*np.exp(-t/.10))*mod)+.27*saw(v*2,9)
        elif kind=='reedbass':
            s = low + .55*saw(v,14) + .41*np.sin(2*v+np.sin(3*v))*np.exp(-t/.18)
        else:
            s = low + .57*saw(.992*v,16)+.49*saw(1.01*v,16)
            s += np.sin(4*v)*(.34+.24*np.sin(PI2*t*6.4))
        q = np.tanh(s*1.28)
        bright = filter_(q,2900)
        dark = filter_(q,410)
        return envelope(.32*low+.76*(dark+(bright-dark)*(.34+.66*np.exp(-t/.12))),.002,.17,.78)
    raise ValueError(kind)


def kit(rng):
    drums = make_kit(rng)
    t = timebase(.95)
    def noise(low, high):
        return norm(filter_(rng.normal(size=len(t)),(low,high),'band'))
    def bend(f, start, dt):
        return np.sin(PI2*(f*t+(start-f)*dt*(1-np.exp(-t/dt))))
    def stamp(k, s, ms):
        n = int(ms*.001*SR)
        wave = s[:n]*np.clip(t[:n]/.00065,0,1)
        wave[-260:] *= np.linspace(1.,0.,260)
        drums[k] = norm(wave)

    thud = bend(50,245,.019)+.36*bend(100,490,.019)
    body = np.tanh(2.05*thud*np.exp(-t/.119)+.6*noise(990,6900)*np.exp(-t/.014))
    stamp('floor',body,374)
    stamp('brake',(.47*bend(166,291,.008)+noise(260,4130))*np.exp(-t/.072)
          +noise(1640,12400)*np.exp(-t/.14),274)
    crash = sum(np.sin(PI2*t*f) for f in (361,830,963,1502,2098,3019))*.13
    stamp('clank',crash*np.exp(-t/.116)+noise(460,9540)*np.exp(-t/.025),390)
    stamp('bell',(.72*bend(1000,1042,.005)+.54*bend(570,622,.008))*
          np.exp(-t/.051)+noise(2350,8910)*np.exp(-t/.019),162)
    stamp('drain',noise(730,7420)*(1-t)**2,900)
    stamp('thunder',np.tanh((bend(94,168,.051)+.38*bend(156,291,.013)+
          noise(180,1860))*np.exp(-t/.17)*1.7),515)
    stamp('ocean',noise(193,3430)*(t**1.34)*(.74+.26*np.sin(PI2*t*3)),940)
    stamp('steel',np.tanh((bend(228,554,.006)+.42*bend(1007,1801,.033)
          +1.7*noise(1000,7760))*np.exp(-t/.067)*1.76),220)
    stamp('splash',noise(1390,9970)*np.exp(-t/.136)+.43*bend(302,442,.021)*
          np.exp(-t/.045),328)
    return drums


# Independent sixteenth grids for each rhythm section. Position 0 is beat one.
# The second half of each two-bar phrase has its own answer.
GROOVES = {
    'boss1': ((0,3,6,10),(0,6,9,11,14),(8,),(3,7,11,15)),
    'boss2': ((0,4,8,12),(0,4,8,12,15),(4,12),(2,6,10,14)),
    'boss3': ((0,7,10),(0,3,7,10,14),(4,12),(2,5,8,10,15)),
    'boss4': ((0,5,6,10),(0,4,6,8,11),(3,9),(2,5,8,11)),
    'boss5': ((0,6,10),(0,3,6,10,13),(4,12),(2,7,10,15)),
    'boss6': ((0,3,6,8,11,14),(0,3,6,8,10,13,15),(4,12),(2,6,10,14)),
    'district6': ((0,6,10),(0,6,8,11),(4,12),(2,6,10,14)),
}
# Each bass line specifies position, length, semitones over the chord root.
BASS = {
    'boss1': ('metal',[(0,2,0),(3,2,0),(6,2,12),(9,2,0),(12,3,7),(15,1,0)]),
    'boss2': ('reedbass',[(0,1,0),(2,2,0),(5,1,12),(6,2,0),(9,1,0),(10,2,12),(13,1,7),(14,2,0)]),
    'boss3': ('engine',[(0,5,0),(6,1,12),(7,3,0),(10,2,7),(13,2,0),(15,1,12)]),
    'boss4': ('sub',[(0,3,0),(4,1,7),(5,1,12),(6,3,0),(10,1,12),(11,1,7)]),
    'boss5': ('metal',[(0,3,0),(4,2,12),(6,3,0),(10,3,7),(14,2,0)]),
    'boss6': ('engine',[(0,1,0),(2,1,0),(3,2,12),(6,1,0),(8,2,0),(11,2,7),(14,2,0)]),
    'district6': ('reedbass',[(0,5,0),(6,1,12),(8,3,0),(11,2,7),(14,2,12)]),
}


class Session:
    def __init__(self, name):
        self.name = name
        self.bpm, self.voice, self.reply, chart, self.notes = CHART[name]
        self.chart = chart.split()
        self.steps = 12 if name=='boss4' else 16
        self.unit = 240/(self.bpm*self.steps)
        self.size = round(len(self.chart)*240*SR/self.bpm)
        self.rng = np.random.default_rng(774+list(CHART).index(name))
        self.drums = kit(self.rng)
        self.buses = {key:np.zeros(self.size) for key in ('bass','lead','harmony','beats','air')}
        self.duck = np.zeros(self.size)
        self.attack = 0

    def add(self, bus, position, data, gain):
        # Exact start times and circular overlap preserve tails through the loop.
        offset = round((self.attack+position)*self.unit*SR)%self.size
        n = min(self.size-offset,len(data))
        self.buses[bus][offset:offset+n] += data[:n]*gain
        if n<len(data):
            self.buses[bus][:len(data)-n] += data[n:]*gain

    def note(self, at, length, pitch, patch, gain, bus='harmony'):
        data = instrument(patch,pitch,round(length*self.unit*1000))
        self.add(bus,at,data,gain)

    def hit(self, at, name, gain):
        self.add('air' if name in ('drain','lift','ocean','crash') else 'beats',
                 at,self.drums[name],gain)
        if name in ('kick','floor'):
            offset = round((self.attack+at)*self.unit*SR)
            n = min(self.size-offset,round(.36*SR))
            tail = np.exp(-np.arange(n)/(SR*.10))
            self.duck[offset:offset+n] = np.maximum(self.duck[offset:offset+n],tail)

    def rhythm(self, i, bridge, peak):
        kicks1,kicks2,back,syncopate = GROOVES[self.name]
        beat = self.steps//4
        if self.name in ('boss1','boss5','boss6'):
            kick = 'floor'
        else:
            kick = 'kick'
        if bridge:
            for p in (0,beat*2.5):
                self.hit(p,kick,.79)
            self.hit(2*beat,'snare',.61)
            self.hit(beat,'ride',.21)
            self.hit(beat*3,'ride',.23)
        else:
            for k in (kicks1 if i%2==0 else kicks2):
                self.hit(k,kick,(.91 if k%beat==0 else .68))
            snare = {'boss1':'steel','boss2':'clap','boss3':'brake',
                     'boss4':'splash','boss5':'thunder',
                     'boss6':'snare','district6':'rim'}[self.name]
            for p in back:
                self.hit(p,snare,.78 if self.name!='district6' else .54)
                if self.name=='boss5':
                    self.hit(p+.047,'steel',.42)
                if self.name=='boss2':
                    self.hit(p+.04,'snare',.48)
                if self.name not in ('boss1','boss4','boss5'):
                    self.hit(p+.074,'clap',.31)
            for j in range(self.steps):
                if j in syncopate:
                    self.hit(j,'open' if self.name in ('boss2','district6') else 'hat',.217)
                elif j%2==0 or self.name in ('boss3','boss6','boss4'):
                    self.hit(j,'hat',self.rng.uniform(.069,.14))
            if peak and i%2:
                self.hit(self.steps-2.5,'snare',.31)
        if i%8==0 or i==len(self.chart)-4:
            self.hit(0,'crash',.28)
        if i%4==3:
            for j in range(beat):
                self.hit(self.steps-beat+j,'tom' if j%2 else 'snare',(.20+j*.09))
        if i%8==7 or i==len(self.chart)-1:
            self.hit(self.steps-.86/self.unit,'ocean' if self.name=='boss4' else 'lift',.34)
        if self.name=='boss1':
            for pos in ((3,6,14) if not i%2 else (6,11)):
                self.hit(pos,'clank',.32)
            self.hit(8,'thunder',.47)
        elif self.name=='boss2':
            self.hit(3 if i%2 else 13,'rim',.19)
        elif self.name=='boss3':
            for p in (0,3,8,11):
                self.hit(p,'rim',.32)
            self.hit(6,'bell',.18)
            self.hit(7,'brake',.21)
            self.hit(14,'ride',.24)
        elif self.name=='boss4':
            self.hit(0,'thunder',.59)
            for p in (2,8):
                self.hit(p,'tom',.35)
            if not i%4:
                self.hit(0,'drain',.36)
        elif self.name=='boss5':
            for p in (0,6,10):
                self.hit(p,'thunder',.4)
            if not i%2:
                self.hit(12,'clank',.35)
        elif self.name=='boss6':
            for p in (0,3,6):
                self.hit(p,'tom',.26)
            if i%4==3:
                for j in range(6):
                    self.hit(13+j*.5,'hat',.205)
        elif i%2:
            self.hit(10,'rim',.21)

    def foundation(self,i,bridge,peak):
        key = self.chart[i]
        root, voicing = chord(key)
        name = self.name
        patch, line = BASS[name]
        beat = self.steps//4
        if bridge:
            line = [(0,beat*1.7,0),(beat*2,beat*.5,7),(beat*2.5,beat*1.45,0)]
        for p,d,k in line:
            if key.endswith('dim') and k==7:
                k = 6
            if i%2 and p==self.steps-2:
                k = 12 if k==0 else 0
            self.note(p,d*.91,root+k,patch,.43 if k else .53,'bass')
        for j,n in enumerate(voicing):
            if name in ('boss4','boss5','district6') or bridge or peak:
                self.note(.053*j,self.steps*.93,n,'strings' if name!='district6' else 'pad',
                          .145 if bridge or name=='boss4' else .096)
            if name in ('boss1','boss5'):
                for p in ((0,6,10) if name=='boss1' else (0,6,14)):
                    self.note(p,.88 if name=='boss1' else 1.7,n,'brass',.165)
            if name=='boss2':
                for p in (2,6,10,14):
                    self.note(p,1.36,n,'brass',.144)
            if name=='boss6' and not bridge:
                for p in (0,3,6,11):
                    self.note(p,1.6,n,'brass',.115)
            if name=='district6':
                for p in (0,7,12):
                    self.note(p+.044*j,3.7,n,'rhodes',.127)
        if name=='boss5':
            self.note(0,10,root+24,'bell',.24)
            if i%4==0:
                self.note(.035,12,root+36,'bell',.15)
        if name=='boss3' and not i%4:
            for p,interval in ((.1,31),(2,24)):
                self.note(p,1.83,root+interval,'wire',.23)
        # Reflections, travelling rails, frosted arpeggios, synth sequencers.
        arp = {
            'boss1':(2,'pluck',(0,2,0,1,2,0,1,3)),
            'boss2':(1,'chip',(0,1,2,3,1,2,3,0)),
            'boss3':(2,'wire',(0,2,3,2,3,1,0,2)),
            'boss4':(1,'glass',(0,2,1,3,1,2,3,2,0,1,2,1)),
            'boss5':(2,'pluck',(0,1,2,3,3,2,1,0)),
            'boss6':(1,'pluck',(0,1,3,2,0,2,1,3)),
            'district6':(2,'ice',(3,2,1,0,1,2,0,2)),
        }
        stride, patch, sequence = arp[name]
        if peak and name in ('boss3','district6'):
            stride = 1
        for j in range(self.steps//stride):
            n = voicing[sequence[j%len(sequence)]]+12
            if name=='boss4' and j%3==0:
                n += 12
            if name=='boss1' and i<4:
                continue
            amp = .123 if name in ('boss4','district6') else .077
            self.note(j*stride,1.08*stride,n,patch,amp*(.72 if j%2 else 1.))

    def motif(self,i,bridge,peak):
        row = self.notes[i%len(self.notes)]
        voice = self.reply if bridge else self.voice
        for pos,units,note in phrase(row):
            level = .31 if voice in ('organ','forge','prism','laser') else .337
            if units==1:
                level *= .75
            self.note(pos,units*.874,note,voice,level,'lead')
            if self.name=='boss2' and not bridge and pos%4==0:
                self.note(pos,.85*units,note-12,'brass',.154,'lead')
            if peak and units>=2:
                self.note(pos+.018,units*.79,note-12,self.reply,.168,'lead')
            if self.name=='boss1' and pos in (0,3,6):
                self.note(pos,.8,note-12,'metal',.23,'lead')
            if self.name=='boss4' and i>=8:
                self.note(pos+.018,.75*units,note-12,'reed',.133,'lead')
            if self.name=='boss5' and units>=2:
                self.note(pos+.05,.83*units,note-12,'organ',.17,'lead')
            if self.name=='boss6' and i>=16:
                # The corridor hook comes back in its original, thin glass voice.
                self.note(pos+.02,.82*units,note,'glass',.124,'lead')

    def mixdown(self):
        lead, bed, bass, drums, air = [self.buses[k] for k in ('lead','harmony','bass','beats','air')]
        t = timebase(.96)
        ir = filter_(self.rng.normal(size=len(t)),(370,5910),'band')
        ir *= np.exp(-t/(.27 if self.name in ('boss4','boss5','district6') else .133))
        ir[:611] = 0
        ir /= np.linalg.norm(ir)
        room = signal.fftconvolve(.19*lead+.122*bed+.067*drums,ir)
        room[:len(room)-self.size] += room[self.size:]
        delay = filter_(lead, (320,4210),'band')
        tap = round((3 if self.steps==16 else 2)*self.unit*SR)
        echo = .173*np.roll(delay,tap)+.067*np.roll(delay,2*tap)
        musical = (filter_(bass,3140)*(1-.57*self.duck)
                   + filter_(bed,148,'high')*(1-.38*self.duck)+lead*(1-.13*self.duck))
        mix = musical+drums+air+echo+room[:self.size]
        # Filter across the join. Mono master with a separate band for attack
        # definition on a speaker whose bass rolls off before the fundamental.
        wrapped = np.concatenate((mix[-SR:],mix))
        filtered = filter_(filter_(wrapped,45,'high'),12400)
        filtered += (.28 if self.name!='boss5' else .13)*filter_(wrapped,(326,3860),'band')
        mix = filtered[SR:]
        rms = np.sqrt(np.mean(mix**2))
        gain = .34 if self.name!='district6' else .301
        mix = np.tanh(mix*gain/rms)*.682
        # The short zero guards also tame codec pre-echo at a restarted stream.
        mix[:64] = mix[-64:] = 0
        mix[64:224] *= np.linspace(0.,1.,160)
        mix[-384:-64] *= np.linspace(1.,0.,320)
        return mix.astype('<f4')

    def render(self):
        for i in range(len(self.chart)):
            self.attack = i*self.steps
            bridge = 8<=i<(10 if len(self.chart)==16 else 12)
            peak = i>=len(self.chart)-8
            self.rhythm(i,bridge,peak)
            self.foundation(i,bridge,peak)
            self.motif(i,bridge,peak)
        return self.mixdown()


def encode(ffmpeg, name):
    mix = Session(name).render()
    subprocess.run([ffmpeg,'-hide_banner','-loglevel','error','-y','-f','f32le','-ar',str(SR),
                    '-ac','1','-i','pipe:0','-c:a','libmp3lame','-b:a','64k','-ar',str(SR),
                    '-ac','1','-compression_level','1','-id3v2_version','0',str(OUT/(name+'.mp3'))],
                   input=mix.tobytes(), check=True)


def db(x):
    return 20*np.log10(max(x,1.e-10))


def level(data):
    return db(np.sqrt(np.mean(data**2)))


def check(ffmpeg,name):
    path = OUT/(name+'.mp3')
    raw = path.read_bytes()
    # MPEG-1 Layer III, 64 kb/s, 32 kHz, single channel. Frame size = 288 B.
    assert len(raw)%288==0
    for p in range(0,len(raw),288):
        assert raw[p:p+2]==b'\xff\xfb' and raw[p+2]>>2==22 and raw[p+3]>>6==3, (name,p)
    b = subprocess.check_output([ffmpeg,'-loglevel','error','-i',str(path),'-f','f32le','pipe:1'])
    y = np.frombuffer(b,'<f4')
    expected = round(len(CHART[name][3].split())*240*SR/CHART[name][0])
    assert abs(len(y)-expected)<1152 and 30 <= len(y)/SR <= 55
    # Fourfold interpolation for intersample peaks. Apply a deliberately
    # conservative small-driver band-pass for an audibility proxy.
    tp = db(np.max(np.abs(signal.resample_poly(y,4,1))))
    rms = level(y)
    band = level(filter_(y,(230,7000),'band',4))
    edge = db(abs(y[-1]-y[0]))
    assert tp<-.55 and -19<rms<-10 and band>rms-8 and edge<-32, (name,tp,rms,band,edge)
    print(f"{name:10} {len(y)/SR:5.2f}s  {len(raw):7} B  true pk {tp:5.1f}  "
          f"RMS {rms:5.1f}  230Hz-7kHz {band:5.1f}  join {edge:5.1f} dB",flush=True)
    return len(raw)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ffmpeg',default=os.environ.get('FFMPEG') or shutil.which('ffmpeg') or str(SIM_FFMPEG))
    parser.add_argument('--check',action='store_true')
    parser.add_argument('tracks',nargs='*',metavar='TRACK')
    opt = parser.parse_args()
    tracks = opt.tracks or list(CHART)
    if not set(tracks)<=set(CHART):
        parser.error('Allowed tracks: '+', '.join(CHART))
    if not opt.check:
        OUT.mkdir(parents=True,exist_ok=True)
        for name in tracks:
            print('Rendering',name,flush=True)
            encode(opt.ffmpeg,name)
    size = sum(check(opt.ffmpeg,name) for name in tracks)
    print(f"Total {size:,} bytes")
    assert size <= 2_500_000


if __name__=='__main__':
    main()
