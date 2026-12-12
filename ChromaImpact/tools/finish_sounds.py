"""The four non-Ryo 300-meter finish sounds. No runtime DSP or sample input."""
import argparse
import math

from sound import OUT, RATE, TAU, Sound, encode, samples, verify


def cut(s, start, end):
    """Mute a dramatic pause, fading *into* silence to leave the attack intact."""
    fade, left, right = samples(8), samples(start), samples(end)
    for i in range(fade):
        s.mix[left-fade+i] *= 1 - (i+1)/fade
    s.mix[left:right] = [0.]*(right-left)


def gravity():
    """Rei: three magnetic bands collapse to A4. The shock reverses the sweep."""
    s = Sound(704, 8611)

    def attract(t):
        r = t / 448
        # Integral of a quadratic glide f -> 440. The phases converge while
        # the tremolo accelerates; all three converge to the same final phase.
        def band(f):
            p = TAU*.448*(440*(r-1) + (f-440)*(r-1)**3/3)
            return math.sin(p+.48*math.sin(2*p))
        rotor = .69+.31*math.cos(TAU*(2*r+6*r*r))
        return rotor*(band(109)+.64*band(876)+.45*band(1704))*(.39+.61*r)
    s.layer(0, 11, 1200, .46, attract)
    s.air(0, 21, 128, .84, 1300, 7900, .13)
    s.air(17, 410, 18, 1.14, 178, 1680, 2.75)
    # Tiny implosions close in on the centre.
    for i, d in enumerate((2, 143, 241, 316, 368, 407, 432)):
        s.pitch(d, 19, .33, 151+i*14, 440, 13, 3.1, grit=.39)
        s.air(d, 9, 9, .67, 470, 5050, .34)
    cut(s, 448, 496)
    s.air(496, .15, 28, 2.03, 885, 8960, .44)
    s.pitch(496, 42, 1.15, 755, 95, 12, grit=.48)
    s.air(500, 4, 50, 1.24, 249, 2870, .32)
    for i, f in enumerate((221, 659, 1320)):
        s.pitch(498+i*4, 49, .32-.045*i, 440, f, 27, 1.45, grit=.16)
    s.pitch(506, 36, .26, 440, 3111, 37, 4, grit=.07)
    return s.pcm(-3.0)


def typhoon():
    """Saku: accelerating wind revolutions, downstroke, then a grounded heel."""
    s = Sound(784, 8612)
    s.pitch(0, 31, .64, 337, 119, 10, grit=.44)
    s.air(0, 76, 319, .8, 151, 1526, 2.25)
    for j, d in enumerate((0, 134, 245, 334, 399)):
        s.air(d, 27-2*j, 28, 1.18, 477, 2240, 3.24)
        s.air(d+19, 7, 37, .92, 1700, 7520, .12)
        s.pitch(d+5, 26, .254, 110+j*65, 532+j*169, 27, 14, grit=.32)
        s.pitch(d+24, 15, .34, 437+j*28, 144+j*21, 7, grit=.36)
    # The heel falls in a single uninterrupted gesture.
    s.air(426, 76, 17, 1.29, 785, 6780, .21)
    s.pitch(436, 71, .46, 1930, 126, 43, 14, grit=.18)
    cut(s, 557, 576)
    s.pitch(576, 54, 1.51, 489, 91, 8.5, grit=.53)
    s.pitch(580, 33, .61, 1130, 196, 4.35, grit=.32)
    s.air(576, .25, 13, 1.88, 691, 7370)
    s.air(576, 3.5, 55, 2.07, 194, 1980, .45)
    for j in range(18):
        d = 579 + j**1.34*3.4 + s.rng.uniform(0, 6)
        s.air(d, .36, 6, .93*.91**j, 913, 5831)
        s.pitch(d, 7, .22*.91**j, 906+j*38, 370, 2)
    return s.pcm(-2.65)


def sheathe():
    """Shion: the last clock tick, dead air, a dry latch, then the image tears."""
    s = Sound(592, 8613)
    s.air(0, .15, 6, .99, 1640, 7280)
    s.pitch(0, 11, .40, 1740, 712, 3.4, grit=.36)
    s.pitch(1, 21, .11, 2420, 2145, 28, grit=.06)
    s.air(28, 56, 4, .59, 950, 8350, .15)
    cut(s, 96, 272)
    # Two hard contacts heard as one compact scabbard snap.
    for d, f, amp in ((272, 953, .81), (283, 1624, .48)):
        s.pitch(d, 9, amp, 1.34*f, f, 1.48, grit=.28)
        s.air(d, .13, 6, amp*1.97, 850, 8640)
    s.pitch(272, 20, .61, 530, 211, 4.3, grit=.38)
    cut(s, 332, 352)
    s.air(352, .11, 9, 2.13, 1760, 9040)
    s.pitch(352, 21, .84, 3704, 316, 8.8, grit=.10)
    s.air(356, 7, 34, 1.43, 543, 6760, .34)
    s.pitch(354, 45, .61, 397, 117, 11, grit=.4)
    for j, f in enumerate((988, 1481, 2014, 3121, 4171)):
        s.pitch(353+j*.81, 74-j*8, .35*.79**j, f*.97, f, 5, grit=.025)
        s.pitch(362+j, 42-j*4, .11*.79**j, f*1.017, f*1.008, 11, grit=0)
    return s.pcm(-2.87)


def orbital():
    """Hina: three locator beeps, six ion trails, a single terminal column."""
    s = Sound(864, 8614)
    for j, f in enumerate((1174.7, 1174.7, 1760)):
        d = 64*j
        s.pitch(d, 14+j*3, .507, f*1.03, f, 1.9, 1.35, grit=.12)
        s.pitch(d+1, 14, .193, f/2, f/2, 1, grit=.17)
        s.air(d, .2, 5, .35, 2002, 7239)
    for j, f in enumerate((3059, 2500, 3640, 2725, 3310, 2150)):
        d = 192 + j*64
        s.pitch(d, 27, .49, f, 347-j*21, 10+j, attack=1.74, grit=.095)
        s.air(d, 2, 18, .59, 1315, 7150, .32)
        s.pitch(d+22, 12, .42, 487, 215, 4.3, grit=.4)
        s.air(d+22, .33, 9, .9, 726, 6209)
    s.pitch(531, 36, .28, 330, 2400, 37, 30, grit=.14)
    s.air(519, 48, 22, .81, 880, 5113, 1.32)
    cut(s, 610, 624)
    s.pitch(624, 51, 1.10, 1693, 119, 8, grit=.39)
    s.air(624, .27, 25, 1.90, 492, 8375, .47)
    s.air(625, 8, 74, 1.34, 177, 2011, .31)
    for j, f in enumerate((587, 880, 1320, 1760)):
        s.pitch(626+j*3, 57-j*6, .31-.043*j, f*1.15, f, 7.3, 1.2, grit=.10)
    return s.pcm(-3.28)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    size = 0
    for render in (gravity, typhoon, sheathe, orbital):
        path = OUT/(render.__name__+'.wav')
        pcm = render()
        raw = encode(pcm)
        if not args.check:
            OUT.mkdir(parents=True, exist_ok=True)
            path.write_bytes(raw)
        verify(path, raw)
        if render is sheathe:
            assert not any(pcm[samples(100):samples(272)])
        assert RATE == 22050 and len(raw) <= 61440
        size += len(raw)
    assert size <= 132000
    print(f'Total {size:,} bytes')


if __name__ == '__main__':
    main()
