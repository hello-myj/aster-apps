"""Extra one-shot layers for Chroma Impact 1.3.2. Stdlib only, no samples."""
import argparse
import math

from sound import OUT, RATE, TAU, Sound, encode, samples, verify


def edge1():
    """A dry ribbon of air reaches a razor-sharp edge at 16 ms."""
    s = Sound(176, 13201)
    s.air(0, 12, 11, .89, 720, 3170, 2.2)
    s.pitch(3, 17, .32, 1430, 389, 23, attack=9, grit=.17)
    s.air(16, .12, 7, 1.97, 1930, 8860)
    s.air(16, .38, 37, 1.75, 1230, 7660, .18)
    s.pitch(16, 15, .53, 3612, 574, 6, grit=.05)
    s.pitch(17, 17, .36, 700, 172, 7, grit=.42)
    for d in (22, 28, 41):
        s.air(d, .23, 4, .67, 650, 6290)
    return s.pcm(-3.37)


def edge2():
    """A wider rising arc with a bell-metal resonance after 32 ms."""
    s = Sound(224, 13202)
    s.pitch(0, 14, .285, 360, 2140, 32, attack=18, grit=.10)
    s.air(0, 25, 15, .96, 740, 2820, 3.57)
    s.air(32, .12, 14, 1.85, 810, 7840)
    s.pitch(32, 19, .51, 899, 215, 5, grit=.32)
    for i, hz in enumerate((1250, 1853, 2676, 3867, 5188)):
        s.pitch(32+i*.43, 52-i*6, .43*.76**i, hz*1.08, hz, 3.7, grit=.024)
        s.pitch(36+i, 36-i*3, .146*.81**i, hz*.958, hz*.985, 8, grit=0)
    s.air(36, 3, 27, .78, 1930, 5790, .2)
    return s.pcm(-3.68)


def pier():
    """A falling high-voltage column. No impact in this file."""
    s = Sound(208, 13203)
    s.air(0, 5, 79, .85, 2460, 8390, .18)
    s.air(6, 140, 13, 1.02, 474, 4930, .39)
    s.pitch(0, 91, .23, 3470, 246, 71, 9, grit=.06)
    s.pitch(3, 74, .16, 2360, 151, 65, 11, grit=.13)
    for i in range(11):
        d = i*15+s.rng.uniform(0,6)
        s.air(d, .18, 3.8, .47, 1055, 8400)
        s.pitch(d, 2.4, .095, 4640, 1311, 2.3, grit=0)
    return s.pcm(-4.4)


def pier_floor():
    """Immediate contact, a short electrical discharge, then a low ground wave."""
    s = Sound(240, 13204)
    s.air(0, .15, 13, 2.1, 1306, 8650)
    s.pitch(0, 19, .72, 2811, 371, 4, grit=.10)
    s.pitch(.23, 43, 1.17, 578, 118, 9.6, grit=.44)
    s.air(1, 3.6, 34, 1.71, 314, 2638, .42)
    for f in (739, 1168, 1510):
        s.pitch(3, 43, .235, f*1.9, f, 14, grit=.17)
    for j in range(9):
        d = 4+1.87*j**1.72
        s.air(d, .14, 3.8, 1.13*.86**j, 1330, 8180)
        s.pitch(d, 4, .33*.83**j, 1377+j*171, 361, 2.55, grit=.13)
    s.pitch(14, 42, .34, 260, 82, 23, grit=.49)
    return s.pcm(-3.3)


def piston():
    """A single close-miked glove smack at zero, without a second downbeat."""
    s = Sound(176, 13205)
    s.air(0, .13, 5.4, 2.34, 1570, 7710)
    s.pitch(0, 15, 1.19, 1352, 252, 3.51, grit=.28)
    s.pitch(.17, 33, 1.37, 488, 132, 5.7, grit=.52)
    s.pitch(1, 25, .69, 702, 271, 6.5, grit=.36)
    s.air(.63, .73, 19, 2.21, 360, 3220, .47)
    s.air(4.7, .19, 8, 1.24, 860, 6280)
    s.air(12, 3, 26, 1.27, 136, 1520, .36)
    return s.pcm(-2.8)


def implosion():
    """An accelerating, continuous inward draw. The shock belongs to gravity."""
    s = Sound(1024, 13206)
    # A pair of air bands closing in on the midrange, with an accelerating
    # rhythmic modulation. An undertone survives on smaller speakers.
    s.air(0, 67, 820, .92, 170, 1198, 2.25)
    s.air(45, 858, 31, 1.36, 1627, 8162, .17)
    for i, value in enumerate(s.mix):
        u = i/samples(992)
        turn = TAU*(2.8*u+3.3*u*u+6.15*u**4)
        phase = TAU*(116*u+29*u*u+66*u**4)
        pulse = .76+.24*math.sin(turn)
        body = (math.sin(phase)+.45*math.sin(phase*2.03)+
                .54*math.sin(phase*3+.65*math.sin(turn)))*(.075+.047*u)
        s.mix[i] = pulse*(body+value)*min(1.,u*21)
    # Flecks accelerate into the centre, rather than clicking at constant rate.
    for i, d in enumerate((16,207,356,474,574,657,729,791,842,884,919,948,969)):
        s.air(d, 36-i*2.2, 7, .82, 240, 1260, 3.91)
        s.pitch(d+8, 12, .165, 210+i*24, 606+i*53, 19, 16, grit=.12)
    for i in range(samples(957),len(s.mix)):
        s.mix[i] *= max(0.,(samples(992)-i)/samples(35))
    return s.pcm(-4.1)


def corkscrew():
    """Lift at 32 ms. A winding rush pivots into a whip at 176 ms."""
    s = Sound(304, 13207)
    s.air(0, 32, 41, 1.42, 227, 1132, 3.53)
    s.pitch(0, 45, .48, 113, 378, 42, 32, grit=.47)
    s.air(32, .42, 23, 1.22, 274, 3122, .24)
    s.air(61, 36, 20, 1.07, 580, 2230, 2.79)
    s.air(101, 26, 22, 1.24, 680, 3880, 1.53)
    s.pitch(75, 43, .247, 303, 1292, 67, 48, grit=.09)
    s.air(142, 27, 35, .91, 1570, 6800, .16)
    s.air(176, .13, 6.5, 2.16, 1217, 8340)
    s.pitch(176, 12, .67, 1780, 277, 4, grit=.29)
    s.air(180, .5, 23, 1.03, 550, 4618, .31)
    return s.pcm(-3.56)


def rubble():
    """Gravel and rough fragments bouncing, without a large bass transient."""
    s = Sound(464, 13208)
    s.air(0, 1.42, 96, .87, 143, 2160, .55)
    for i in range(21):
        d = 4.5*i**1.5 + s.rng.uniform(0,10)
        v = s.rng.uniform(.58, 1.13)*math.exp(-d/289)
        hz = s.rng.uniform(380, 1680)
        s.air(d, .23, s.rng.uniform(2,7), v, 784, 6460)
        s.pitch(d, 6.88, .39*v, hz*1.71, hz, 1.71, grit=.33)
        if i%4==0:
            s.pitch(d+37, 8, .19*v, hz*1.16, hz*.88, 2.41, grit=.29)
            s.air(d+37, .32, 6, .38*v, 420, 4220)
    return s.pcm(-4.46)


def apex():
    """A gathering electrical octave, then a deliberate two-tick breath."""
    s = Sound(368, 13209)
    s.air(0, 79, 144, .52, 510, 1940, 3.08)
    for n in (1,1.493,2.012):
        s.pitch(0, 11, .318/n, 130*n, 1440*n, 226, 306, grit=.115)
    for j, d in enumerate((0,71,134,189,236,275,306)):
        s.air(d, .41, 8, .82+.085*j, 580+j*189, 7650)
        s.pitch(d, 12, .255, 433+j*260, 203+j*117, 5, grit=.25)
    s.air(302, 6, 6, .83, 712, 8224)
    for i in range(samples(325),len(s.mix)):
        s.mix[i] *= max(0.,(samples(336)-i)/samples(11))
    return s.pcm(-4.28)


BANK = (edge1, edge2, pier, pier_floor, piston, implosion, corkscrew, rubble, apex)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true',help='compare without writing')
    args = parser.parse_args()
    total = 0
    for generator in BANK:
        path = OUT / (generator.__name__+'.wav')
        pcm = generator()
        raw = encode(pcm)
        if not args.check:
            OUT.mkdir(parents=True,exist_ok=True)
            path.write_bytes(raw)
        verify(path,raw)
        assert RATE == 22050 and len(raw)<61440
        if generator in (implosion,apex):
            assert not any(pcm[-samples(12):])
        total += len(raw)
    print(f'Total {total:,} bytes')
    assert total <= 145000


if __name__ == '__main__':
    main()
