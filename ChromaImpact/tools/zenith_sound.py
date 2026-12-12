"""Offline signature SFX for the 300-meter attacks. Python standard library."""
import argparse
import math

from sound import OUT, RATE, Sound, TAU, encode, samples, verify


def room(sound, reflections):
    """Diffuse early reflections. The direct impulse always leads the room."""
    dry = sound.mix.copy()
    for delay, level in reflections:
        offset = samples(delay)
        low = 0.
        for i in range(len(dry)-offset):
            low += .46*(dry[i]-low)
            sound.mix[i+offset] += level*low


def overcharge():
    """Eleven accelerating induction hits converging on an arc discharge."""
    s = Sound(1100, 3691)
    onsets = (0, 176, 330, 466, 585, 688, 778, 854, 917, 968, 1007)
    for j, d in enumerate(onsets):
        s.pitch(d, 43-j*2.1, .65+.018*j, 277+j*25, 89+j*8, 14, grit=.48)
        s.air(d, .21, 17, .84+.037*j, 327+j*96, 4710+j*263, .42)
        s.pitch(d+.43, 9, .24, 961+177*j, 362+j*55, 4.1, grit=.31)

    def flux(t):
        u = min(t/1007, 1.)
        # 118 -> 778 Hz exponential sweep with rising FM index.
        phase = TAU*(118*1.007)*(math.exp(1.886*t/1007)-1)/1.886
        rotor = .71+.29*math.sin(TAU*(4.5*t+.008*t*t)/1000)
        x = math.sin(phase+(.15+u)*math.sin(2*phase))
        x += .46*math.sin(1.497*phase+.45*math.sin(3*phase))
        x += .22*math.sin(2.013*phase)
        return x*rotor*(.08+u*u*.94)*min(1.,max(0.,(1042-t)/76))
    s.layer(0, 42, 2100, .47, flux)
    s.air(310, 653, 34, .68, 1127, 6485, .74)
    for i in range(39):
        d = 337 + s.rng.random()**.61*665
        s.air(d, .19, 3.6, .72, 1570, 8220)
        s.pitch(d, 3, .19, 4440, 718, 1.9, grit=.06)
    s.air(1007, .25, 24, 1.57, 850, 8310)
    for f in (784, 1174.7, 1568):
        s.pitch(1007, 21, .27, f*.9, f, 2, grit=.09)
    return s.pcm(-3.45)


def knockout():
    """One punch: four empty logic ticks, fracture, compression and a long room."""
    s = Sound(950, 3692)
    d = 64
    # The skin of the hit and two rapidly diverging pressure waves.
    s.air(d, .11, 7.1, 2.8, 1150, 9060)
    s.pitch(d, 16, 1.21, 2145, 298, 2.65, grit=.29)
    s.pitch(d+.42, 73, 1.61, 431, 112, 7.2, grit=.54)
    s.pitch(d+4, 109, 1.03, 246, 71, 28, attack=3, grit=.43)
    s.air(d+2, .84, 44, 2.32, 416, 4760, .31)
    s.air(d+6, 6, 115, 2.14, 150, 1950, .34)
    # Splinters get further apart as they fall away. No second downbeat.
    for j in range(34):
        dt = 2.5 + 2.28*j**1.38 + s.rng.uniform(0, 8)
        amp = 1.15*math.exp(-dt/123)
        f = s.rng.uniform(840, 2510)
        s.air(d+dt, .21, 7, amp, 1237, 7460)
        s.pitch(d+dt, 9, .25*amp, f*1.74, f*.56, 2.07, grit=.14)
    s.air(d+38, 25, 205, 1.56, 139, 1840, .41)
    s.pitch(d+16, 133, .22, 227, 71, 48, attack=22, grit=.56)
    room(s, ((21,.12),(48,-.119),(76,.103),(103,.088),(131,-.08),
             (173,.076),(232,-.044),(306,.042),(381,-.029),(458,.019)))
    return s.pcm(-2.2)


def horizon():
    """A broad jet of air pushed by two detuned, continuously shifting carriers."""
    s = Sound(800, 3693)
    s.air(0, .2, 17, 1.95, 670, 8080)
    s.pitch(0, 57, .93, 1171, 122, 8, grit=.39)
    s.air(3, 14, 243, 1.05, 136, 3580, .47)
    for i, d in enumerate((0, 128, 236, 353, 444, 539, 630)):
        s.air(d, 31, 65, 1.05, 580+i*97, 6030, .24)
        s.air(d+16, 32, 42, .84, 289, 1480, 3.55)
        s.pitch(d+3, 29, .31, 456+36*i, 139, 18, attack=3.8, grit=.45)

    def jet(t):
        p = TAU*(.167*t + .000035*t*t)+.55*math.sin(TAU*.0084*t)
        a = math.sin(p+1.12*math.sin(3.002*p))
        b = math.sin(1.496*p+.74*math.sin(4.532*p))
        body = a+.69*b+.33*math.sin(2.017*p+.91*math.sin(2.09*p))
        return body*(.68+.17*math.sin(.053*t)+.15*math.sin(.131*t))*min(1.,(798-t)/103)
    s.layer(0, 17, 2200, .33, jet)
    s.pitch(627, 39, .30, 138, 1302, 51, attack=24, grit=.23)
    s.air(678, .13, 44, 1.17, 542, 6548, .20)
    s.pitch(682, 34, .56, 302, 96, 14, grit=.38)
    return s.pcm(-3.45)


def comet():
    """Descending streak, a flash at 72 ms, then an ascending trail of fragments."""
    s = Sound(550, 3694)
    s.pitch(0, 41, .42, 2910, 218, 34, attack=4, grit=.15)
    s.air(0, 48, 21, 1.6, 590, 2690, 2.25)
    s.air(72, .25, 21, 2.01, 980, 7250)
    s.pitch(72, 58, 1.18, 675, 114, 11, grit=.41)
    s.pitch(74, 34, .63, 1322, 281, 12, grit=.38)
    s.air(78, 6, 78, 1.71, 380, 3438, .21)
    for i, f in enumerate((660, 1760, 988, 1480, 2637, 1760, 3520, 2217, 2960, 4435)):
        d = 84 + 23*i
        s.pitch(d, 46, .156*.962**i, f*1.019, f, 9, attack=1.91, grit=.04)
        s.air(d+.2, .17, 7, .66*.88**i, 1680, 7450)
    room(s, ((59,.084),(114,-.06),(175,.047)))
    return s.pcm(-3.15)


def chime():
    """Three ascending pitches, D5 A5 E6, shared with the trial call sign."""
    s = Sound(350, 3695)
    for i, (d,f) in enumerate(((0,587.33),(69,880.),(132,1318.51))):
        s.pitch(d, 39+8*i, .65-.051*i, f*1.032, f, 2.1, attack=1.64, grit=.15)
        s.pitch(d+2.5, 27+3*i, .18, f*2.03, f*2.004, 4, grit=.03)
        s.pitch(d, 65, .135, f/2, f/2, 1, attack=3.4, grit=.11)
        s.air(d, .41, 6, .49, 1420, 7380)
    return s.pcm(-4.8)


EFFECTS = (overcharge, knockout, horizon, comet, chime)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    size = 0
    for render in EFFECTS:
        path = OUT/(render.__name__+'.wav')
        pcm = render()
        raw = encode(pcm)
        if not args.check:
            OUT.mkdir(parents=True, exist_ok=True)
            path.write_bytes(raw)
        verify(path, raw)
        if render is knockout:
            assert not any(pcm[:samples(64)])
        assert RATE == 22050 and len(raw) < 61440
        size += len(raw)
    assert size < 180000
    print(f'Total {size:,} bytes')


if __name__ == '__main__':
    main()
