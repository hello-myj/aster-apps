"""Render four signature techniques from oscillators and filtered noise."""
import argparse
import math

from sound import OUT, RATE, Sound, TAU, encode, verify


def sunbeam():
    """Ryo: a sustained FM beam under eight bursts, the last one overloaded."""
    s = Sound(880, 5341)
    s.air(0, .55, 55, 1.6, 470, 7840, .32)
    s.pitch(0, 52, .72, 2300, 139, 14, grit=.28)

    def core(t):
        # The modulator and the envelope follow the same pulse train. Keep
        # energy at 340-1700 Hz even when the fundamental is inaudible.
        p = TAU * .001 * (171*t + 12*(1-math.exp(-t/22)))
        pulse = (.5 + .5*math.cos(TAU*t/104))**2
        carrier = math.sin(2*p + (1.1+1.5*pulse)*math.sin(3*p))
        crackle = math.sin(5.01*p + .67*math.sin(7*p))
        tail = min(1., max(0., (850-t)/115))
        return tail*(.46+.54*pulse)*(.62*carrier+.20*crackle+.38*math.sin(p))

    s.layer(0, 3, 2050, .58, core)
    for j in range(8):
        d = 104*j
        s.pitch(d, 28, .40, 1540+39*j, 323, 14, attack=1.25, grit=.21)
        s.air(d, 3, 29, .74, 1230, 7740, .37)
    s.pitch(728, 38, .63, 330, 87, 10, grit=.48)
    s.air(728, .63, 38, 1.21, 328, 4860, .39)
    return s.pcm(-3.8)


def cyclone():
    """Saku: five passing pressure fronts, with a low kick on the landing."""
    s = Sound(760, 5342)
    s.air(0, 1.1, 21, 1.10, 1300, 6390, .48)
    s.air(0, 27, 362, .56, 160, 974, .75)
    for j, d in enumerate((0, 134, 278, 424, 577)):
        f = (965, 1450, 1110, 1690, 919)[j]
        s.air(d, 13, 18, 1.40, 390, 1650, 3.85)
        s.air(d+10, 8, 33, 1.03, 1100, 7900, .11)
        s.air(d+17, 19, 36, 1.38, 360, 2100, .21)
        s.pitch(d+2, 26, .28, f, 178, 24, attack=11, grit=.17)
        s.pitch(d+19, 17, .24, 251, 126, 16, grit=.36)
    s.pitch(600, 35, .59, 402, 97, 12, grit=.4)
    s.air(606, 2, 37, .87, 160, 2380, .27)
    return s.pcm(-3.6)


def mooncut():
    """Shion: a dry sliver of steel with a glassy, lightly beating tail."""
    s = Sound(350, 5343)
    s.air(0, .19, 8, 1.42, 1100, 8510)
    s.pitch(0, 21, .64, 824, 166, 5, grit=.36)
    s.pitch(.45, 14, .49, 3250, 552, 10, grit=.06)
    s.air(2, 5, 32, 1.18, 984, 6970, .23)
    for i, (hz, gain) in enumerate(((741,.34), (1109,.22), (1495,.19),
                                     (2205,.14), (2979,.1), (4543,.08))):
        s.pitch(.2+i*.7, 84-i*8, gain, hz*.92, hz, 5, attack=.53, grit=.035)
        s.pitch(8+i, 47-i*4, .32*gain, hz*1.02, hz*1.009, 16, grit=0)
    for j, hz in enumerate((3319, 2488, 1976, 2217)):
        s.pitch(46+j*32, 18, .083, hz*1.07, hz, 6, grit=.026)
    return s.pcm(-4.1)


def starlight():
    """Hina: six bright rising launches orbiting a descending centre tone."""
    s = Sound(600, 5344)
    s.pitch(0, 37, .72, 735, 143, 9, grit=.34)
    s.air(0, .50, 14, 1.09, 645, 7866)
    s.air(5, 36, 152, .54, 870, 2900, 1.74)
    for j, f in enumerate((659, 988, 830, 1245, 1319, 1661)):
        d = j*68
        s.air(d, .32, 11, .97, 1510, 7710, .41)
        s.pitch(d, 24, .43, 2678-j*81, 433-j*29, 9, grit=.095)
        s.pitch(d+4, 44, .26, .59*f, f, 8, attack=3, grit=.093)
        s.pitch(d+16, 27, .096, f*2.03, f*2, 7, attack=2, grit=0)
    s.pitch(356, 44, .37, 435, 161, 17, grit=.26)
    s.air(365, 7, 59, .66, 419, 5950, .24)
    return s.pcm(-3.7)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='check without rewriting')
    args = parser.parse_args()
    total = 0
    for generate in (sunbeam, cyclone, mooncut, starlight):
        path = OUT / (generate.__name__ + '.wav')
        pcm = generate()
        raw = encode(pcm)
        if not args.check:
            OUT.mkdir(parents=True, exist_ok=True)
            path.write_bytes(raw)
        verify(path, raw)
        assert RATE == 22050 and len(raw) < 61440
        total += len(raw)
    print(f'Total {total:,} bytes')
    assert total < 132000


if __name__ == '__main__':
    main()
