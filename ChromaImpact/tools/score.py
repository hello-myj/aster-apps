"""Chroma Impact • six original cues. No samples or SoundFonts required.
Usage: python tools/score.py [--check] [--ffmpeg PATH] [track ...]
"""
from __future__ import annotations

import argparse
import math
import os
import shutil
import subprocess
from pathlib import Path

import numpy as np
from scipy import signal

SR = 32000
PI2 = 2*np.pi
OUT = Path(__file__).resolve().parents[1] / "res" / "audio"
SIM_FFMPEG = OUT.parents[3] / "aster-sim" / ".tools" / "desktop" / "ffmpeg.exe"


def hz(midi):
    return 440*2.**((midi-69)/12)


def timebase(seconds):
    return np.arange(round(seconds*SR), dtype=np.float64)/SR


def filter_(s, freq, mode='low', order=2):
    return signal.sosfilt(signal.butter(order, freq, btype=mode, fs=SR, output='sos'), s, axis=0)


def norm(x):
    return x/max(.000001, np.max(np.abs(x)))


def env(t, attack, decay, sustain, length, release):
    return (np.minimum(1., t/attack)*(sustain+(1-sustain)*np.exp(-t/decay))
            * np.clip(1-np.maximum(0., t-length)/release, 0, 1)**2)


def pulse(p, harmonics, brightness=1.):
    return sum(np.sin(p*(i+1)) * amp*brightness**i for i, amp in enumerate(harmonics) if amp)


def pitched(patch, note, length, velocity, slide=0):
    """Phase-continuous pitch bends and time-dependent partials per voice."""
    f = hz(note)
    release = {'pad': .58, 'glass': .62, 'rhodes': .28, 'solo': .12,
               'slap': .052, 'bass': .045, 'reed': .23, 'pluck': .17}.get(patch, .09)
    t = timebase(length+release)
    cycles = t+slide*.036*(1-np.exp(-t/.036))
    phase = PI2*f*cycles
    if patch=='pad':
        # Slow independent oscillator drift. Odd harmonics keep the centre clear.
        s = 0.
        for i in (-1, 0, 1):
            p = phase*(1+i*.0033) + .19*np.sin(t*4+i*2.1)+i*.3
            s += pulse(p, [1,.36,.31,.09,.09,.04,.02])
        e = env(t, .14, .7, .68, length, release)
        return velocity*.47*np.tanh(.48*s)*e
    if patch=='rhodes':
        tine = (1.1+velocity*6)*np.exp(-t/.097)*np.sin(phase*2.006)
        s = np.sin(phase+tine)+.25*np.sin(phase*1.003+tine*.5)
        s += .11*np.sin(phase*4.01)*np.exp(-t/.07)
        return .63*velocity*s*env(t, .003, .47, .20, length, release)*(.91+.09*np.sin(PI2*t*4.38))
    if patch=='glass':
        s = np.sin(phase+.62*np.exp(-t/.07)*np.sin(phase*3.02))+.17*np.sin(phase*2.002)
        s += .28*np.sin(phase*4.015)*np.exp(-t/.14)
        return velocity*.67*s*env(t, .003, .33, .11, length, release)
    if patch=='pluck':
        s = pulse(phase, [1,.61,.31,.18,.23,.08,.12,.1], np.exp(-t/.22))
        s += .42*np.sin(phase*2.005+.42)
        return velocity*.51*s*env(t, .0026, .114, .07, length, release)
    if patch in ('slap', 'bass'):
        p = phase+PI2*f*.0018*(1-np.exp(-t/.004))
        s = np.sin(p) + .51*np.sin(2*p) + .36*np.sin(3*p) + .2*np.sin(4*p)
        s += np.exp(-t/.049)*pulse(p,[0,0,0,0,.28,.21,.22,.27,.24,.17,.09,.12])
        if patch=='slap':
            s += .65*np.sin(4*p+1.98*np.sin(3*p))*np.exp(-t/.022)
            s = .81*np.tanh(1.14*s)
        else:
            s += .54*pulse(phase*.995,[1,.6,.5,.4,.23,.17,.21,.16,.12,.09,.06])
            s = .98*np.tanh(1.31*s)
        return velocity*s*env(t, .003, .113, .69, length, release)
    if patch=='brass':
        p = phase - .12*np.sin(PI2*4*t)
        s = sum(pulse(p*q, [1,.6,.37,.32,.22,.12,.08,.05]) for q in (.993,1.004))
        return velocity*.64*np.tanh(.7*s)*env(t,.014,.083,.45,length,release)
    # Lead patches. The pitch scoop settles before the vibrato enters.
    p = phase + .21*np.sin(PI2*t*5.3)*np.clip((t-.085)/.16,0,1)
    p -= PI2*f*.00084*(1-np.exp(-t/.015))
    if patch=='reed':
        s = pulse(p,[1,.36,.22,.08,.09,.08,.04])
        s += .33*np.sin(p*.997 + .18*np.sin(3*p))
        return velocity*.62*s*env(t,.026,.28,.69,length,release)
    if patch=='solo':
        s = pulse(p,[1,.57,.36,.14,.06,.16,.1,.06,.08,.05])
        s += .66*pulse(p*1.004,[1,.38,.27,.14,.17,.13,.09])
        s += .48*np.sin(.5*p+.21*np.sin(p))
        return velocity*.95*np.tanh(.84*s)*env(t,.008,.09,.66,length,release)
    raise ValueError(patch)


def make_kit(rng):
    t = timebase(1.)
    def noise(lo, hi):
        return norm(filter_(rng.normal(size=len(t)), (lo, hi), 'band'))
    def fall(f0, f1, tau):
        return np.sin(PI2*(f1*t+(f0-f1)*tau*(1.-np.exp(-t/tau))))
    def finish(s, n):
        s = s[:round(n*SR)]
        s *= np.minimum(1., t[:len(s)]/.0006)
        s[-320:] *= np.linspace(1.,0.,320)
        return norm(s)
    kit = {}
    k = (fall(204,52,.028)+.43*fall(348,104,.018))*np.exp(-t/.097)
    k += .67*noise(900,7100)*np.exp(-t/.009)
    kit['kick'] = finish(np.tanh(1.76*k), .41)
    kit['tom'] = finish(fall(201,99,.038)*np.exp(-t/.128)+.5*noise(278,2300)*np.exp(-t/.045), .42)
    snap = .68*fall(296,182,.021)*np.exp(-t/.066) + .36*fall(468,331,.015)*np.exp(-t/.069)
    fizz = noise(1520,9320)*.97+noise(470,2840)*.64
    kit['snare'] = finish(np.tanh(1.55*(snap+fizz*np.exp(-t/.107))), .25)
    clap = sum(np.roll(np.exp(-t/.009), int(dt*SR)) for dt in (0,.009,.017,.026))
    kit['clap'] = finish(noise(850,6900)*(clap+np.exp(-t/.137)*.58), .33)
    rim = .49*fall(1180,948,.004)*np.exp(-t/.021)+.23*fall(640,550,.003)*np.exp(-t/.016)
    kit['rim'] = finish(rim+.67*noise(1410,5710)*np.exp(-t/.025), .129)
    metal = sum(np.sin(t*PI2*f) for f in (4111,5836,6428,7589,8137,10007))*.027
    metal += .66*noise(5210,12840)
    for name, decay, n in (('hat',.031,.11),('open',.102,.34),('ride',.24,.72)):
        kit[name] = finish(metal*np.exp(-t/decay), n)
    kit['crash'] = finish((noise(4200,13020)+.32*noise(780,6640))*np.exp(-t/.354), 1)
    kit['lift'] = finish(noise(980,9700)*t**2, 1)
    return kit


# Bass root (MIDI) and a compact keyboard voicing, including upper extensions.
CHORD = {
    'E6': (40,[56,59,61,66]), 'Bd': (39,[54,59,63,66]),
    'Cm#': (37,[52,56,59,63]), 'Bm': (35,[50,54,57,62]),
    'A': (33,[52,56,59,61]), 'Gm#': (32,[51,54,59,63]),
    'Fm#': (30,[52,56,57,61]), 'B': (35,[51,57,61,68]),
    'F#': (30,[52,56,58,61]), 'E': (40,[54,56,59,63]),
    'Dm': (38,[53,57,60,64]), 'G13': (31,[53,57,59,64]),
    'C': (36,[52,55,59,62]), 'A7': (33,[49,55,58,64]),
    'Em': (40,[52,55,59,62]), 'F': (29,[52,55,57,60]),
    'Bdim': (35,[50,53,57,62]), 'Bb': (34,[50,53,57,60]),
    'Gm': (31,[50,53,57,58]), 'Am': (33,[52,55,59,60]),
    'B7': (35,[51,57,60,66]), 'E5': (28,[52,59,64,71]),
    'Ab': (32,[51,55,60,63]), 'Eb': (39,[51,55,58,62]),
    'D7': (38,[54,57,60,63]),
}

# Lead phrases are written in sixteenths: onset, gate, MIDI note.
WALK = [
    [(0,3,71),(3,1,73),(6,4,76),(11,2,73),(14,2,71)],
    [(0,5,66),(7,1,68),(8,3,71),(12,2,68),(15,1,66)],
    [(0,3,64),(4,2,68),(7,4,71),(12,2,73)],
    [(0,4,69),(5,2,66),(8,3,62),(14,2,64)],
    [(0,4,69),(6,2,71),(8,4,73),(13,2,76)],
    [(0,4,75),(5,2,73),(8,4,71),(14,2,68)],
    [(1,2,66),(4,3,69),(8,2,71),(11,3,73)],
    [(0,6,68),(8,2,66),(11,1,63),(14,2,66)],
]
DEN = [
    [(2,3,69),(7,1,72),(8,5,76),(14,2,72)],
    [(0,3,71),(5,2,69),(8,5,67)],
    [(1,5,64),(8,2,67),(10,2,69),(13,3,71)],
    [(0,5,70),(6,2,69),(11,2,64),(14,1,61)],
    [(0,4,65),(6,2,69),(8,3,72),(12,2,76)],
    [(1,2,77),(4,5,76),(10,2,71),(14,2,69)],
    [(0,2,67),(3,1,69),(4,5,71),(12,3,64)],
    [(1,3,67),(6,1,65),(8,5,64)],
]
SURGE = [
    [(0,2,74),(3,1,74),(4,3,77),(8,2,81),(11,2,77),(14,2,76)],
    [(0,5,74),(7,1,72),(8,3,74),(12,2,77),(15,1,76)],
    [(0,2,72),(3,1,72),(4,3,77),(8,3,81),(12,2,84),(14,2,81)],
    [(0,5,79),(6,2,76),(10,3,72),(14,2,76)],
    [(0,2,74),(3,1,74),(4,3,77),(8,2,81),(11,2,84),(14,2,81)],
    [(0,4,82),(6,2,81),(8,3,77),(12,3,74)],
    [(0,2,77),(3,1,76),(4,3,72),(8,3,69),(12,2,72),(14,2,76)],
    [(0,6,79),(8,2,76),(11,2,72),(14,2,69)],
]
NEMESIS = [
    [(0,3,64),(5,1,64),(6,3,71),(10,2,76),(13,2,74)],
    [(0,2,72),(3,1,71),(4,4,65),(10,2,69),(13,2,65)],
    [(0,3,64),(5,1,64),(6,3,67),(10,2,72),(13,2,74)],
    [(0,5,75),(7,1,71),(8,2,66),(12,1,63),(14,2,66)],
    [(0,3,64),(5,1,64),(6,3,71),(10,2,76),(13,2,79)],
    [(0,2,77),(3,1,76),(4,4,72),(10,2,69),(13,2,65)],
    [(0,3,67),(5,1,67),(6,3,72),(10,2,76),(13,2,79)],
    [(0,5,78),(6,2,75),(10,2,71),(13,2,66)],
]
BRIDGES = {
    'walk': [[(0,6,68),(8,5,71)],[(1,5,70),(8,3,68),(12,3,66)],
             [(0,7,64),(10,4,68)],[(0,4,66),(6,2,68),(10,2,71),(14,2,75)]],
    'den': [[(0,5,72),(8,4,69),(12,2,67)],[(0,6,65),(8,5,62)],
            [(2,2,64),(6,2,67),(8,6,71)],[(1,5,69),(8,2,67),(11,2,64),(14,2,61)]],
    'surge': [[(0,7,70),(8,5,74)],[(0,6,77),(9,4,74)],
              [(0,6,69),(8,6,72)],[(0,3,73),(4,2,76),(7,2,79),(10,2,76),(13,2,73)]],
    'nemesis': [[(0,7,72),(8,6,76)],[(0,5,71),(6,2,67),(10,4,64)],
                [(0,8,67),(10,4,72)],[(0,4,71),(6,2,75),(8,3,78),(12,2,83)]],
    'sunrise': [[(0,3,71),(3,1,73),(6,6,76),(12,3,73)],
                [(0,4,71),(5,2,66),(8,3,68),(12,2,71)],
                [(0,3,73),(4,3,71),(8,5,68)],[(0,10,64)]],
    'arrival': [[(1,1,67),(4,3,74),(10,3,81)],[(0,5,80),(8,2,75),(11,3,72)],
                [(0,1,67),(3,4,74),(9,2,70),(12,2,67)],[(0,6,66),(8,3,63)]],
}
SCORES = {
    'walk': (110, 'E6 Bd Cm# Bm A Gm# Fm# B Cm# F# A B A Gm# Fm# B', WALK),
    'den': (84, 'Dm G13 C A7 Dm G13 Em A7 F Bdim Em A7', DEN),
    'surge': (136, 'Dm Bb F C Dm Bb F C Gm Bb Dm A7 Dm Bb F C Dm Bb F A7', SURGE),
    'nemesis': (154,'E5 F C B7 Em F C B7 Am Em C B7 E5 F C B7 Em F C B7', NEMESIS),
    'sunrise': (76, 'A B Cm# E', None),
    'arrival': (95, 'Gm Ab Eb D7', None),
}

class Studio:
    def __init__(self, name):
        self.name = name
        self.bpm, chart, self.melody = SCORES[name]
        self.chart = chart.split()
        self.sixteenth = 15/self.bpm
        self.n = round(len(self.chart)*16*self.sixteenth*SR)
        self.insert = self.melody is None
        self.fast = name in ('surge','nemesis')
        self.rng = np.random.default_rng(360+list(SCORES).index(name))
        self.drums = make_kit(self.rng)
        self.bus = {k:np.zeros((self.n,2)) for k in ('lead','bed','bass','drum')}
        self.duck = np.zeros(self.n)
        self.swing = .19 if name=='den' else .065 if name=='walk' else 0

    def at(self, bar, pos):
        return round((16*bar+pos+self.swing*(pos%2))*self.sixteenth*SR)

    def mix(self, bus, signal_, offset, pan=0):
        # Tail crossing the bar line is folded into the next pass for loops.
        stereo = signal_[:,None]*np.sqrt([1-pan,1+pan])
        n = min(len(signal_), self.n-offset)
        if n>0:
            self.bus[bus][offset:offset+n] += stereo[:n]
        if n<len(signal_) and not self.insert:
            self.bus[bus][:len(signal_)-n] += stereo[n:]

    def note(self, bar, pos, gate, voice, midi, vol, pan=0, bus='bed', bend=0):
        wave = pitched(voice,midi,gate*self.sixteenth,vol,bend)
        self.mix(bus,wave,self.at(bar,pos),pan)

    def drum(self, bar, pos, kind, vol, pan=0):
        start = self.at(bar,pos)
        if kind=='kick':
            decay = np.exp(-timebase(.34)/.093)
            n = min(len(decay),self.n-start)
            self.duck[start:start+n] = np.maximum(decay[:n], self.duck[start:start+n])
        self.mix('drum',self.drums[kind]*vol,start,pan)

    def rhythm(self, i, bridge, last):
        drum = lambda *a: self.drum(i,*a)
        if self.insert:
            if i==0:
                drum(0, 'crash', .105)
            if self.name=='arrival':
                for p in (0,3,11):
                    drum(p,'tom',.29 if i<3 else .13, -.26 if p else .16)
                if i<3:
                    drum(7,'rim',.115,.29)
            elif i in (1,2):
                drum(0,'kick',.36)
                drum(8,'clap',.18,-.13)
                for p in range(2,16,4):
                    drum(p,'open',.064,.48)
            return
        if i in (0,12) and self.name!='den':
            drum(0,'crash',.22 if self.fast else .137,.25)
        if bridge and i in (8,9) and self.fast:
            drum(0,'kick',.79)
            drum(6,'kick',.54)
            drum(8,'snare',.67)
            drum(12,'ride',.139,.3)
            return
        kicks = {
            'den': [(0,7,10),(0,6,11,14)],
            'walk': [(0,6,8,14),(0,3,7,10,14)],
            'surge':[(0,4,8,12),(0,4,7,8,12,14)],
            'nemesis':[(0,3,6,8,11,14),(0,3,6,10,11,14,15)]
        }[self.name][i%2]
        for p in kicks:
            drum(p,'kick',(.85 if self.fast else .61)*(.72 if p%2 else 1.))
        for p in (4,12):
            if self.name=='den':
                drum(p,'rim',.339,-.17)
                drum(p,'clap',.109,.20)
            else:
                drum(p,'snare',.65 if self.fast else .48)
                drum(p+.06,'clap',.38 if self.fast else .27,-.19)
        for p in range(16):
            if p%2 and (not self.fast or self.name=='surge' and i%2==0):
                continue
            velocity = (.25 if p%4==2 else .15 if p%2==0 else .087)
            if not self.fast:
                velocity *= .62
            cymbal = 'open' if p%4==2 and (self.name=='surge' or p==14) else 'hat'
            drum(p,cymbal,velocity*self.rng.uniform(.85,1.1),.38 if p%4 else -.37)
        if i%4==3 or last:
            if self.fast or self.name=='walk':
                for p,k in [(11,'snare'),(13,'tom'),(14,'snare'),(15,'snare')]:
                    drum(p,k,.34 if self.fast else .21, (p-13)*.16)
                if self.fast:
                    drum(10,'lift',.26,.2)
            else:
                drum(15,'rim',.17,.28)
        elif i%2:
            drum(9,'snare' if self.fast else 'rim',.14,-.28)

    def low_end(self, i, chord, bridge, last):
        root = chord[0]
        dest = CHORD[self.chart[(i+1)%len(self.chart)]][0]
        if self.name in ('den','walk') and root<32:
            root += 12
        stabs = {
            'walk':[(0,3,0),(3,1,12),(6,1,7),(7,1,12),(8,2,0),(11,1,7),(14,1,12)],
            'den': [(0,4,0),(6,1.3,7),(8,3.5,12),(13,1.2,7)],
            'surge':[(0,1.65,0),(2,1.7,0),(4,1.6,12),(6,1.7,0),(8,1.6,0),(10,1.7,7),(12,1.65,0),(14,1.6,12)],
            'nemesis':[(0,2.5,0),(3,2,0),(6,1.8,12),(8,2,0),(11,1.8,0),(14,1.8,7)]
        }
        pattern = stabs.get(self.name, [(0,12,0)])
        if bridge and i<10:
            pattern = [(0,5,0),(6,1.75,7),(8,5,12),(14,1.5,7)]
        if self.name=='den' and i%2:
            pattern = [(0,4,0),(5,1,12),(7,1,7),(9,3,0),(13,1,7)]
        for p, duration, k in pattern:
            if self.chart[i]=='Bdim' and k==7:
                k = 6
            level = .39 if self.fast else .34 if not self.insert else .22
            self.note(i,p,duration,'bass' if self.fast else 'slap',root+k,
                      level*(.83 if k==12 else 1.),bus='bass',bend=.056 if k==12 else .014)
        if not self.fast and not self.insert and i%2:
            self.note(i,15,.82,'slap',dest-1,.26,bus='bass')

    def harmony(self, i, chord, bridge, last):
        _, notes = chord
        name = self.name
        for j,note in enumerate(notes):
            pan = (-.50,.32,-.23,.49)[j]
            if not self.fast or bridge or i>=12:
                self.note(i,0,13.3,'pad',note,.184 if self.insert else .115,pan)
            if self.insert:
                self.note(i,.36*j,10,'rhodes',note,.224,pan)
                if i<3:
                    self.note(i,8+j*1.55,2,'glass',notes[j]+12,.085,-pan)
            elif not self.fast:
                stabs = ((0,4),(6,1.8),(11,2.7)) if name=='walk' else ((0,6),(7,2.5),(12,2.8))
                for pos,length in stabs:
                    self.note(i,pos+j*.042,length,'rhodes',note,.174 if not pos else .137,pan)
                if name=='walk' and j>0:
                    for p in (3,10,14):
                        self.note(i,p+.032*j,.55,'pluck',note+12,.095,-.5+j*.09)
            else:
                if not bridge:
                    for p in ((2,6,10,14) if name=='surge' else (0,3,6,11)):
                        self.note(i,p,1.48,'brass',note,.16 if j<3 else .112,pan)
        if self.fast:
            seq = (0,2,1,3,0,3,2,1) if name=='surge' else (0,1,2,0,3,2,1,0)
            stride = 1 if i>=12 else 2
            for p in range(0,16,stride):
                j = seq[(p//stride)%8]
                self.note(i,p,.81*stride,'pluck',notes[j]+12,
                          (.11 if bridge else .076)*(.8 if p%2 else 1),.58 if j%2 else -.63)
        elif name=='den' and i%4 in (2,3):
            for j,p in enumerate((2,7,10,14)):
                self.note(i,p,1.05,'pluck',notes[j],.095,.54)

    def melody_line(self, i, bridge, last):
        if self.insert:
            phrase = BRIDGES[self.name][i]
        elif bridge:
            phrase = BRIDGES[self.name][i-8]
        else:
            phrase = self.melody[i%8 if i<8 else (i-12)%8]
        if self.name=='walk' and i>=12:
            phrase = WALK[i-8]
        if last and self.name=='surge':
            phrase = [(0,4,76),(5,2,73),(8,2,69),(11,2,73),(14,2,76)]
        for j,(p,gate,note) in enumerate(phrase):
            if self.insert:
                voice = 'glass' if self.name=='arrival' else 'reed'
                level = .247 if voice=='glass' else .31
            elif bridge:
                voice = 'glass' if self.fast else 'reed'
                level = .31 if self.fast else .217
            else:
                voice = {'walk':'reed','den':'rhodes','surge':'solo','nemesis':'brass'}[self.name]
                level = .33 if voice=='brass' else .249 if self.fast else .265
            self.note(i,p,gate*.94,voice,note,level*(1 if j%2==0 else .91),-.06,
                      'lead',-.068 if gate>=3 else .012)
            if self.name=='nemesis' and (i>=12 or (p==0 and not bridge)):
                self.note(i,p,.76*gate,'solo',note-12,.19,.22,'lead')
            if self.name=='surge' and i>=12 and (gate>=3 or j==0):
                self.note(i,p,.88*gate,'brass',note-12,.165,.24,'lead')
            if self.name=='walk' and i>=12 and gate>=3:
                self.note(i,p,.86*gate,'glass',note+12,.072,.21,'lead')
            if self.name=='den' and i>=4 and not bridge:
                self.note(i,p+.08,.83*gate,'glass',note,.097,.33,'lead')

    def master(self):
        lead, bed, bass, drums = [self.bus[key] for key in ('lead','bed','bass','drum')]
        # Diffuse early reflections with independent high-frequency damping.
        room = np.zeros_like(lead)
        t = timebase(.83)
        for j in range(2):
            ir = filter_(self.rng.normal(size=len(t)), (390,5260), 'band')*np.exp(-t/.192)
            ir[:int(.019*SR)] = 0
            ir /= np.linalg.norm(ir)
            send = .13*bed[:,j]+.21*lead[:,j]+.061*drums[:,j]
            wet = signal.fftconvolve(send, ir)
            room[:,j] += wet[:self.n]
            if not self.insert:
                room[:len(wet)-self.n,j] += wet[self.n:]
        # Two cross-panned taps in tempo, high-passed to stay out of the bass.
        echo = filter_(lead,(480,4760),'band')
        for side,beats in enumerate((3,6)):
            n = self.at(0,beats)
            delayed = np.roll(echo[:,1-side],n)
            if self.insert:
                delayed[:n] = 0
            room[:,side] += delayed*(.21 if not side else .13)
        duck = self.duck[:,None]
        mix = (filter_(bass,3700)*(1-.47*duck) + filter_(bed,137,'high')*(1-.21*duck)
               + lead + room + drums)
        mix = filter_(filter_(mix,43,'high'),12900)
        amplitude = (.144 if self.fast else .112 if not self.insert else .105)
        mix = np.tanh(mix*amplitude/np.sqrt(np.mean(mix**2))*1.43)*.735
        mix[:80] *= np.linspace(0.,1.,80)[:,None]
        n = int(SR*(1.05 if self.insert else .026))
        mix[-n:] *= np.linspace(1.,0.,n)[:,None]**1.4
        return mix.astype('<f4')

    def render(self):
        for i,sym in enumerate(self.chart):
            chord = CHORD[sym]
            bridge = 8<=i<12
            last = i==len(self.chart)-1
            self.rhythm(i,bridge,last)
            self.low_end(i,chord,bridge,last)
            self.harmony(i,chord,bridge,last)
            self.melody_line(i,bridge,last)
        return self.master()


def encode(ffmpeg, path, mix):
    run = [ffmpeg,'-hide_banner','-loglevel','error','-y','-f','f32le','-ar',str(SR),
           '-ac','2','-i','pipe:0','-c:a','libmp3lame','-b:a','80k','-ar',str(SR),
           '-ac','2','-compression_level','1','-id3v2_version','0',str(path)]
    subprocess.run(run, input=mix.tobytes(), check=True)


def check(ffmpeg, name):
    path = OUT / (name+'.mp3')
    expected = round(len(SCORES[name][1].split())*240/SCORES[name][0]*SR)
    raw = path.read_bytes()
    # First MPEG1 Layer III frame. 80 kb/s, 32 kHz, two channels.
    assert raw[:2]==b'\xff\xfb' and raw[2]>>2==26 and raw[3]>>6!=3, (name,raw[:4])
    pcm = subprocess.check_output([ffmpeg,'-hide_banner','-loglevel','error','-i',str(path),
                                   '-f','f32le','pipe:1'])
    data = np.frombuffer(pcm,'<f4').reshape(-1,2)
    peak, rms = np.max(np.abs(data)), np.sqrt(np.mean(data**2))
    corr = np.corrcoef(data.T)[0,1]
    assert abs(len(data)-expected)<1200 and .055<rms<.25 and .28<peak<.96
    assert .25<corr<.9999
    print(f"{name:10} {len(data)/SR:5.2f} s  {len(raw):7} B  "
          f"peak {20*math.log10(peak):5.1f} dBFS  RMS {20*math.log10(rms):5.1f}  stereo r {corr:.3f}",
          flush=True)
    return len(raw)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ffmpeg',default=os.environ.get('FFMPEG') or shutil.which('ffmpeg') or str(SIM_FFMPEG))
    parser.add_argument('--check',action='store_true')
    parser.add_argument('tracks',nargs='*',metavar='TRACK')
    opt = parser.parse_args()
    tracks = opt.tracks or list(SCORES)
    if not set(tracks)<=set(SCORES):
        parser.error('Allowed tracks: '+', '.join(SCORES))
    if not opt.check:
        OUT.mkdir(parents=True, exist_ok=True)
        for name in tracks:
            print('Rendering',name,flush=True)
            encode(opt.ffmpeg,OUT/(name+'.mp3'),Studio(name).render())
    size = sum(check(opt.ffmpeg, name) for name in tracks)
    print(f"Total {size:,} bytes")
    assert size<=1_650_000


if __name__=='__main__':
    main()
