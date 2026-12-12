"""Original action design for Chroma Impact 1.3.3, strictly non-vocal.

Offline 4x oversampled oscillator, filtered noise, modal resonators and room
synthesis. No other sound files are read during synthesis. --check compares the
actual encoded bytes, not just their file sizes.
"""
import argparse
import io
import math
from pathlib import Path
import wave

import numpy as np
from scipy import signal

ROOT = Path(__file__).resolve().parents[1] / "res" / "audio"
RATE = 22050
OS = 4
FS = RATE * OS
TAU = 2 * math.pi


def db(amplitude):
    return 20*np.log10(max(1.e-9, float(amplitude)))


def rms(values):
    return math.sqrt(float(np.mean(np.square(values))))


def band(x, lo, hi, rate=FS, poles=2):
    return signal.sosfilt(signal.butter(poles, (lo, hi), btype='bandpass', fs=rate, output='sos'), x)


def frames(ms):
    return round(ms*RATE/1000)*OS


class Patch:
    """Time arguments in ms. Local phase starts anew for each event."""

    def __init__(self, length, seed):
        self.x = np.zeros(frames(length))
        self.t = np.arange(len(self.x))*1000/FS
        self.random = np.random.default_rng(133000+seed)

    def segment(self, at, length):
        start = frames(at)
        span = self.x[start:start+frames(length)]
        return span, self.t[:len(span)]

    def noise(self, t, lo, hi):
        a = band(self.random.standard_normal(len(t)), lo, hi)
        return a / max(.0001, rms(a))

    def air(self, at, amp, lo, hi, attack, decay):
        dest, t = self.segment(at, attack + decay*7)
        level = np.minimum(1, t/attack)*np.exp(-np.maximum(0,t-attack)/decay)
        dest += self.noise(t,lo,hi)*level*amp

    def tone(self, at, amp, start, end, sweep, decay, attack=.28, brightness=.0):
        dest, t = self.segment(at, attack + 7*decay)
        phase = .001*TAU*(t*end + (start-end)*sweep*(1-np.exp(-t/sweep)))
        curve = np.minimum(1.,t/attack)*np.exp(-np.maximum(0,t-attack)/decay)
        body = np.sin(phase) + brightness*(np.sin(2*phase+.23)+.57*np.sin(3*phase-.5))
        dest += body*curve*amp

    def ring(self, at, partials, detune=.002):
        # Modal resonance: the two faces of the same metal vibrate at
        # slightly different rates. High partials have shorter lifetimes.
        for f, vol, tail in partials:
            self.tone(at, vol, 1.048*f, f, 3.7, tail, .38)
            self.tone(at+1.4, vol*.39, f*.988, f*(1+detune), 7.2, tail*.71, .77)

    def room(self, at, tail, amount, lo=380, hi=5600):
        # Independent, spectrally damped impulse for every instrument.
        _, t = self.segment(0, tail*7)
        ir = self.noise(t,lo,hi)*np.minimum(1., t/13)*np.exp(-t/tail)
        ir *= amount/np.linalg.norm(ir)
        wet = signal.fftconvolve(self.x, ir)
        n = frames(at)
        self.x[n:] += wet[:len(self.x)-n]

    def finish(self, peak, drive=1., release=20):
        # Work above the final sample rate to avoid folding clip harmonics
        # into the upper mids. Preserve a strong mono attack at 350-5500 Hz.
        x = band(self.x, 67, 9680)
        x += .24*band(x, 336, 5370)
        x = np.tanh(x*drive)
        x = band(x,58,9300)
        x *= np.clip(self.t/.24,0,1) * np.clip((self.t[-1]-self.t)/release,0,1)**1.7
        x = signal.resample_poly(x,1,OS,window=('kaiser',8.))
        x[0] = x[-1] = 0
        ceiling = np.max(np.abs(signal.resample_poly(x,4,1)))
        x *= 10**(peak/20)/ceiling
        return np.rint(x*32767).astype('<i2')


def blade(second):
    # Edge contact <1 ms, a fast bright streak, then polished ringing
    # steel. The return stroke bends upwards and resonates a fourth higher.
    s = Patch(316 if second else 320, 2 if second else 1)
    s.air(0,.69,2100,10100,.16,8)
    s.air(1,.35,1080,6800,.48,36)
    s.air(7,.29,3920,9140,5,28)
    s.tone(.13,.28,698,247,4,13,brightness=.32)
    dest,t = s.segment(0,177)
    freq = (462+2710*(1-np.exp(-t/51))) if second else (4400*np.exp(-t/31)+496)
    p = np.cumsum(freq)*(TAU/FS)
    dest += (.43*np.sin(p+.25*np.sin(1.93*p))+.14*np.sin(1.09*p))*np.exp(-t/31)*np.minimum(1., t/1.2)
    # A filtered ribbon follows the edge. Its crest moves along the
    # stroke; it should read as slicing through air, not two pans clanging.
    for j in range(5):
        i = j if second else 4-j
        f = 384*1.66**i
        s.air(2+j*14,.247,f,1.95*f,12,19)
    if second:
        modes = [(1412,.49,116),(2178,.34,72),(3590,.276,85),(5117,.17,47),(7332,.126,25)]
    else:
        modes = [(1054,.49,120),(1613,.35,82),(2788,.31,66),(4315,.20,42),(6691,.13,37)]
    s.ring(6,[(f,v*.73,ms*1.17) for f,v,ms in modes],.0054 if second else -.004)
    s.tone(25,.133,3170 if second else 2454,3048 if second else 2326,31,94,attack=8)
    s.air(16,.21,580,4660,6,42)
    s.room(13,48,.145,1450,7600)
    return s.finish(-2.28,1.62,30)


def cut_a():
    return blade(False)


def cut_b():
    return blade(True)


def slice():
    # A long diagonal tear. The lower, delayed fracture is pitched away
    # from the preceding metal tails so the final cut has its own colour.
    s = Patch(736,3)
    s.air(0,.97,903,9350,.14,14)
    s.tone(.14,.92,3810,317,7.9,32,brightness=.12)
    s.tone(.3,.93,508,102,12,71,brightness=.52)
    s.air(4,.32,460,2600,6,77)
    s.ring(5,[(821,.32,160),(1242,.29,173),(2308,.36,146),(3904,.23,88),(5911,.16,63)])
    s.tone(.3,.55,4731,411,36,43,brightness=.13)
    s.air(3,.294,2780,7860,16,56)
    s.air(11,.37,1960,8900,7,31)
    for j in range(19):
        d = 23+6*j**1.35+s.random.uniform(0,13)
        f = s.random.uniform(1450,5780)
        s.tone(d,.29*.94**j,f*1.017,f*.92,8,20,attack=.4)
        s.air(d,.23*.93**j,1040,9180,.17,4.1)
    s.room(24,111,.208,534,7260)
    return s.finish(-2.13,1.45,58)


def charge():
    # Ryo plants his foot on loose stone and pulls his sleeve taut. The
    # pressure swells beneath the cloth, leaving a pocket for the release.
    s = Patch(1136,4)
    t = s.t
    load = np.interp(t,[0,58,138,253,469,602,785,887,987,1039],
                     [0,.27,.08,.22,.40,.32,.67,.83,1.,0.])
    rumble = .239*s.noise(t,69,214) + .119*s.noise(t,173,507)
    tremor = np.interp(t,np.linspace(0,1136,47),s.random.uniform(.48,1.21,47))
    s.x += load*tremor*rumble
    s.air(0,.213,112,667,9,35)
    s.air(11,.076,605,3274,27,28)
    # Two close fabric pulls, rippled by individual folds.
    for start,span,amp in ((111,226,.106),(648,307,.149)):
        cloth,u = s.segment(start,span)
        friction = .65 + .35*np.tanh(s.noise(u,28,94))
        texture = s.noise(u,265,1548) + .26*s.noise(u,1782,5180)
        cloth += amp*friction*texture*np.interp(u/span,[0,.19,.72,1.],[0,1.,.23,0])
    # Uneven grain sizes and soft rebounds avoid a metronomic charge pulse.
    for j in range(56):
        d = s.random.uniform(35,1002)
        f = s.random.uniform(296,1340)
        level = s.random.uniform(.063,.226)*(.46+.54*d/1002)
        s.air(d,level,f,f*2.66,.35,s.random.uniform(3,12))
        s.air(d+1.1,level*.38,2112,5280,.22,3.5)
        if j%3==1:
            s.air(d+s.random.uniform(12,65),level*.4,f*.72,f*1.6,.52,4.74)
    s.air(791,.143,139,894,147,71)
    s.air(904,.126,530,3150,35,47)
    s.x *= np.clip((1039-t)/69,0,1)
    return s.finish(-4.16,1.47)


def punch():
    # One inseparable event. A tiny dry leather pop starts the sound,
    # the resonant chest of the strike peaks inside the first 12 ms.
    s = Patch(992,5)
    s.air(0,1.02,800,9250,.09,4.9)
    s.air(.35,.63,379,3520,.18,13)
    s.air(2.4,.51,1710,6910,.28,12)
    s.tone(.05,1.36,1685,342,2.34,19,brightness=.33)
    s.tone(.15,1.26,652,166,4.9,45,brightness=.73)
    s.tone(1.8,1.46,275,96,18,89,attack=2.8,brightness=.62)
    s.tone(4,.51,148,64,32,156,attack=8.4,brightness=.36)
    s.air(6,.31,235,1220,2.7,53)
    s.air(12,.23,103,414,4,145)
    s.air(7.5,.86,1190,7290,.2,4.93)
    s.air(16.4,.54,975,6110,.12,6.08)
    s.tone(10,.71,793,314,4.83,16,brightness=.27)
    s.tone(8,.49,619,323,14.8,29,attack=4.32,brightness=.46)
    s.air(10,.261,648,4610,4.27,28)
    # Diffuse reflections of the first pressure front. No second hit.
    s.air(26,.077,163,2790,24,129)
    for j in range(27):
        d = 17+j**1.52*3.21+s.random.uniform(.1,8.5)
        f = s.random.uniform(362,2085)
        s.tone(d,.28*.937**j,1.68*f,.74*f,1.81,6.97,brightness=.26)
        s.air(d,.21*.939**j,953,5834,.17,5.6)
    s.room(27,133,.114,172,1740)
    return s.finish(-1.81,1.61,83)


def thunder():
    # A white-blue electric arc, tearing downward through three harmonics.
    # Most energy occurs before 70 ms so repeated pillars stay distinct.
    s = Patch(352,6)
    s.tone(.15,1.02,3210,791,9.7,24,brightness=.14)
    s.air(0,.93,840,8710,.11,8)
    s.air(1,.39,408,2650,.66,23)
    s.tone(.23,.96,546,105,7.6,34,brightness=.54)
    s.air(7,.27,151,1470,3,54)
    dest,t = s.segment(1.3,122)
    phase = np.cumsum(142+1001*np.exp(-t/14.2))*TAU/FS
    arc = np.sin(phase+2.47*np.sin(2.02*phase))
    dest += .87*arc*np.exp(-t/48)*(.67+.33*np.cos(TAU*t/16))
    s.air(16,.46,1800,7250,.31,9)
    s.air(32,.36,2770,8550,.17,6)
    s.air(48,.25,2433,7850,.13,4)
    s.tone(17,.45,2294,503,5.74,13,brightness=.16)
    s.tone(8,.41,2366,1149,31.7,27,attack=4.7,brightness=.25)
    s.tone(18,.28,1876,421,19.7,23,attack=5.9,brightness=.24)
    for j,d in enumerate((3,9,19,33,48,63,83,106)):
        s.air(d,.56*.80**j,1680,9340,.14,3.8)
        s.tone(d,.38*.83**j,2440+127*j,823-36*j,1.75,4.71)
    s.room(19,57,.15,446,4860)
    return s.finish(-2.39,1.48,48)


def fall():
    # Whistling descent only. Schedule eight ticks ahead of contact.
    s = Patch(160,7)
    t = s.t
    u = np.minimum(1,t/128)
    p = np.cumsum(332 + 2518*(1-u)**1.7) * TAU/FS
    tone = np.sin(p+.17*np.sin(2*p))+.33*np.sin(1.493*p)
    s.x += np.minimum(1.,t/13)*(.135+.19*u)*tone
    s.air(0,.195,2790,9300,11,48)
    s.air(11,.24,510,4600,96,12)
    s.x *= np.clip((142-t)/32,0,1)
    return s.finish(-4.1,1.21)


def laser():
    # The main column stays connected to the ground after its first snap.
    s = Patch(704,8)
    s.air(0,.77,910,9700,.16,16)
    s.tone(0,1.02,1933,202,8,42,brightness=.4)
    s.tone(2,1.08,456,92,13,70,brightness=.47)
    s.air(6,.37,230,5120,3,88)
    t = s.t
    power = (.60+.40*np.cos(t*.052)**2)*np.clip((683-t)/255,0.,1.)
    p = TAU*.001*(211*t - .052*t*t)+.71*np.sin(.041*t)
    s.x += power*(.26*np.sin(2*p+1.81*np.sin(4.13*p))+.17*np.sin(3.48*p)+
                  .16*s.noise(t,1240,6640)+.19*s.noise(t,163,1440))
    for j in range(9):
        d = j*43+14
        s.air(d,.27*.953**j,1570,7900,.4,8)
    s.room(16,88,.16)
    return s.finish(-2.16,1.34,48)


def vacuum():
    # Start with a broad gust. Reverse the pressure tails of scattered
    # particles into a single closing front, without any pitched components.
    s = Patch(1312,9)
    t = s.t
    weight = np.interp(t,[0,86,193,337,503,781,965,1132,1187],
                       [0,.51,.31,.18,.32,.42,.64,1.,0.])
    gust = np.interp(t,np.linspace(0,1312,23),s.random.uniform(.66,1.14,23))
    body = .203*s.noise(t,98,738)+.121*s.noise(t,337,1622)
    veil = .106*s.noise(t,1325,6080)*np.clip((1260-t)/975,.13,1.)
    s.x += weight*gust*(body+veil)
    s.air(0,.127,598,4622,69,118)
    # Long, overlapping, reverse-washed dust clouds. Faster rustles gather
    # inside each envelope, without the regular beat of a rotor.
    for start,end,amp in ((165,541,.073),(307,838,.09),(468,1111,.143),(704,1187,.164)):
        dust,u = s.segment(start,end-start)
        tail = end-start-u
        volume = np.exp(-tail/((end-start)*.30))*np.clip(tail/51,0,1)*np.clip(u/36,0,1)
        fine = s.noise(u,631,2988)+.48*s.noise(u,2260,6560)
        dust += amp*fine*volume
        for _ in range(15):
            tip = start+(end-start-40)*s.random.random()**.48
            span = s.random.uniform(17,56)
            s.air(tip-span,amp*s.random.uniform(.17,.42),934,6423,span,4.1)
    s.x *= np.clip((1184-t)/47,0,1)
    return s.finish(-4.03,1.51)


def invert():
    # The field collapses to a single point and splits out to both extremes.
    s = Patch(704,10)
    s.air(0,.92,1110,8100,.23,16)
    s.tone(0,1.09,597,91,9,74,brightness=.64)
    s.air(1,.46,130,2380,1.13,101)
    for i,f in enumerate((146.8,293.6,587.3,880,1478,2349)):
        s.tone(i*.39,.35-.028*i,440,f,59+i*4,139-i*11,
               attack=2.5,brightness=.17)
    t = s.t
    q = np.cumsum(1425*np.exp(-t/89)+91)*TAU/FS
    s.x += .28*np.sin(q+1.17*np.sin(3*q))*np.exp(-t/103)
    s.room(25,91,.29,173,5350)
    return s.finish(-2.18,1.61,79)


def whirl():
    # Rolling air masses and a rising cable whistle. Catch and lift rather
    # than the final downward motion, which has its own dedicated impact.
    s = Patch(960,11)
    t = s.t
    phase = TAU*(.0029*t+.00000158*t*t)
    beat = .12+.88*(.5+.5*np.cos(phase))**2
    s.x += (.122*s.noise(t,132,1100)+.18*beat*s.noise(t,518,4340))*np.clip(t/23,0,1)
    for j,d in enumerate((0,212,403,575,719,838)):
        s.air(d,.256,194,1740,31,37)
        s.air(d+28,.23,1700,8870,17,23)
        s.tone(d,.238,180+j*39,875+j*128,64,37,attack=35,brightness=.19)
        s.tone(d+38,.284,501,142,17,23,attack=3.8,brightness=.32)
    s.tone(326,.61,397,149,9,33,brightness=.47)
    s.air(326,.33,743,6610,.3,19)
    return s.finish(-3.65,1.34,110)


def heel():
    # A dense sole impact followed by a short ceramic fracture and gravel.
    s = Patch(672,12)
    s.air(.1,.89,1354,7930,.19,10)
    s.tone(.1,1.02,931,195,4.28,29,brightness=.62)
    s.tone(.6,1.28,410,79,14.2,76,brightness=.54)
    s.air(.4,.57,390,3060,.45,53)
    s.air(2,.44,118,732,11,116)
    s.ring(11,[(687,.41,74),(972,.23,86),(1973,.21,48)])
    s.air(37,.39,410,7170,.33,21)
    for i in range(26):
        d = 8+3.27*i**1.49+s.random.uniform(0.,8.)
        freq = s.random.uniform(570,2950)
        s.air(d,.35*.931**i,810,7180,.30,7.2)
        s.tone(d,.35*.929**i,1.24*freq,.71*freq,2.6,8.29,brightness=.17)
    s.room(33,127,.205,169,3110)
    return s.finish(-2.1,1.61,48)


def after():
    # Common optional debris bed: no leading hit and no repeated bass note.
    s = Patch(544,13)
    s.air(0,.107,212,2130,16,97)
    for j in range(31):
        d = 3.81+j**1.43*3.46+s.random.uniform(0,13)
        f = s.random.uniform(385,1780)
        s.air(d,.22*.953**j,930,5670,.30,6)
        s.tone(d,.317*.95**j,1.71*f,.78*f,2,7.6,brightness=.26)
        if j%3==1:
            s.air(d+30,.075*.943**j,510,3850,.5,7)
    return s.finish(-4.25,1.5,46)


def lock():
    # A close, dry contact: the guard seats at t=0, then three tiny metallic
    # rebounds. No room return to fill the pause before the first fracture.
    s = Patch(144,14)
    s.air(0,.69,1580,9180,.11,3.7)
    s.tone(0,.77,1346,362,1.42,11,.13,brightness=.41)
    s.tone(.19,.53,487,228,2.7,17,.34,brightness=.38)
    s.ring(.37,[(1183,.47,15),(2351,.36,12),(3701,.25,11),(5290,.16,8)])
    for d, hz, level in ((9,2479,.43),(24,1594,.29),(46,3023,.145)):
        s.air(d,.73*level,1020,8110,.12,3.68)
        s.tone(d,level,hz*1.14,hz,1.18,9.3,.18,brightness=.09)
        s.tone(d+.48,.45*level,hz*2.08,hz*2.034,2.4,13,.31)
    s.tone(25,.092,2180,2139,3.7,24,1.3)
    return s.finish(-2.57,1.53,28)


CUES = (cut_a,cut_b,slice,charge,punch,thunder,fall,laser,vacuum,invert,whirl,heel,after,lock)

# These are isolated listening references for timing, NOT playback data.
# tuple: cue, 16-ms step, Q16 gain, Q16 playback rate. No music or dialogue.
REFERENCE = {
    'rei': [('vacuum',48,44800,57344), ('invert',144,61200,65536)],
    'ryo': [('charge',57,36500,65536), ('punch',132,63600,65536), ('after',149,28400,65536)],
    'saku': [('whirl',39,49800,62400), ('whirl',93,51100,70200),
             ('heel',151,60600,65536), ('after',163,32600,64100)],
    'shion': [('cut_b',62,42500,65536), ('lock',110,54800,65536)]
             + [('cut_a' if j%2==0 else 'cut_b',tick,42500,pitch)
                for j,(tick,pitch) in enumerate(zip((124,132,140,147,153,159,165),
                                                    (65536,62300,68600,64700,62000,64100,68000)))]
             + [('slice',174,58600,65536)],
    'hina': [('fall',k,26200,65536) for k in (62,84,106,128,174)]
            + [('thunder',k,45000,(60300,67900,62700,65536)[j%4])
               for j,k in enumerate((70,81,92,103,114,125,136,144,149,154,159,164))]
            + [('laser',182,57400,65536)],
}


def reference_mix(events, clips):
    # Sum even overlapping tails to check headroom. On the device an
    # interrupted or reused voice can have a shorter tail.
    start = min(e[1] for e in events)
    y = np.zeros(RATE*4)
    last = 0
    for name,tick,volume,pitch in events:
        x = clips[name].astype(np.float64)/32768
        values = np.interp(np.arange(0,len(x),pitch/65536),np.arange(len(x)),x)
        first = round((tick-start)*.016*RATE)
        last = max(last,first+len(values))
        y[first:first+len(values)] += volume*values/65536
    return y[:last]


def encode(pcm):
    out = io.BytesIO()
    with wave.open(out, 'wb') as f:
        f.setparams((1,2,RATE,0,'NONE',''))
        f.writeframes(pcm.tobytes())
    return out.getvalue()


def inspect(name, raw):
    with wave.open(io.BytesIO(raw),'rb') as wav:
        assert wav.getparams()[:3] == (1,2,RATE) and wav.getcomptype() == 'NONE'
        y = np.frombuffer(wav.readframes(wav.getnframes()),'<i2').astype(np.float64)/32768.
    assert y[0]==y[-1]==0 and len(raw)<61400
    peak = db(np.max(np.abs(signal.resample_poly(y,4,1))))
    driver = band(y,230,7000,RATE,4)
    level = db(rms(driver))
    early = db(rms(driver[:round(.048*RATE)]))
    start = int(np.argmax(np.abs(y)>.10))*1000/RATE
    print(f'{name:12} {len(raw):5} B {1000*len(y)/RATE:4.0f} ms  '
          f'peak {peak:5.1f} dBTP  RMS {db(rms(y)):5.1f}  speaker {level:5.1f}  '
          f'first48 {early:5.1f}  onset {start:4.1f} ms')
    assert -6<peak<-1.4 and -25<level<-8.5
    if name not in ('charge','whirl','fall','vacuum','after'):
        assert start<16 and early>-15.8


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true',help='Verify the bank without writing files.')
    args=parser.parse_args()
    if not args.check:
        ROOT.mkdir(parents=True,exist_ok=True)
    size=0
    clips={}
    for synth in CUES:
        name=synth.__name__
        path=ROOT/('z_'+name+'.wav')
        clips[name]=synth()
        raw=encode(clips[name])
        if args.check:
            if path.read_bytes()!=raw:
                raise ValueError('Rebuild '+str(path))
        elif not path.exists() or path.read_bytes()!=raw:
            path.write_bytes(raw)
        inspect(name,raw)
        size+=len(raw)
    print(f'Total {size:,} bytes')
    assert size <= 400000
    for hero, events in REFERENCE.items():
        mix=reference_mix(events,clips)
        tp=db(np.max(np.abs(signal.resample_poly(mix,4,1))))
        level=db(rms(band(mix,230,7000,RATE,4)))
        assert tp < -1.
        print(f'{hero:8} {len(events):2} cues  peak {tp:5.2f} dBTP  speaker {level:5.2f} dBFS')


if __name__=='__main__':
    main()
