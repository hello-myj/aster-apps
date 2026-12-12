"""Extra combat, world and story effects. Run with --check for a read-only check."""
import argparse

from sound import Sound, OUT, encode, verify


def jab():
    # A dry, short contact with a tight high-mid snap before the body.
    s = Sound(128, 9001)
    s.air(0, .1, 4.1, 2.1, 1170, 8100)
    s.pitch(.3, 13, .67, 1550, 318, 5)
    s.pitch(1, 19, .93, 455, 171, 8, grit=.44)
    s.air(3, .6, 14, 1.65, 290, 3120, .5)
    s.air(9, .3, 5, 1.05, 2130, 7950)
    s.air(16, 4, 21, .84, 620, 1980, .6)
    return s.pcm(-3.45)


def boot():
    # A broader leather crack with a midrange knock and a low follow-through.
    s = Sound(226, 9002)
    s.air(0, .4, 11, 1.65, 960, 7750, .60)
    s.pitch(.5, 21, .92, 1390, 226, 4.5, grit=.29)
    s.pitch(3, 39, .93, 367, 105, 13, grit=.41)
    s.air(4, 6, 40, 1.4, 340, 2400, .23)
    s.air(13, .15, 9, 1.15, 2530, 8550)
    s.pitch(18, 24, .40, 822, 184, 6)
    s.air(28, 1, 17, .52, 1000, 4200)
    return s.pcm(-2.95)


def slam():
    # Two impacts, with a descending scatter of loose grit.
    s = Sound(435, 9003)
    s.air(0, .24, 20, 2.05, 780, 8100, .44)
    s.pitch(0, 52, 1.13, 525, 86, 11, grit=.5)
    s.pitch(.1, 36, .48, 1420, 176, 6)
    s.air(5, 7, 65, 2.4, 165, 1960, .38)
    s.air(57, .23, 16, .91, 650, 4890, .42)
    s.pitch(56, 67, .7, 293, 91, 16, grit=.44)
    for i in range(22):
        d = 26 + 8*i + s.rng.uniform(0, 13)
        f = s.rng.uniform(340, 1620)
        s.pitch(d, 5.7, .19*.93**i, f*1.65, f, 1.9)
        s.air(d, .36, 7, .62*.93**i, 1310, 6680)
    s.air(84, 22, 58, 1.25, 162, 840, .52)
    return s.pcm(-2.45)


def slip():
    s = Sound(244, 9004)
    s.air(0, 9, 17, 1.16, 1220, 5450, .28)
    s.air(4, 12, 18, 1.24, 200, 1330, 2.55)
    s.pitch(9, 31, .30, 1105, 196, 29, attack=6)
    s.air(37, 16, 45, 1.21, 564, 3350, .21)
    s.air(64, 8, 23, .66, 1930, 7100, .52)
    s.pitch(41, 19, .117, 224, 1260, 40, attack=22, grit=.1)
    return s.pcm(-4.25)


def guard():
    # Hollow two-plate clang. Resonances are deliberately inharmonic.
    s = Sound(284, 9005)
    s.air(0, .25, 9, 1.51, 870, 7750, .74)
    s.pitch(0, 26, .81, 517, 187, 8)
    for i, f in enumerate((523, 779, 1170, 1640, 2432, 3187, 4530)):
        s.pitch(1, 66-i*6, .38*.87**i, 1.045*f, f, 4, grit=.08)
        s.pitch(7, 26, .165*.85**i, 1.06*f, 1.018*f, 10, grit=.05)
    s.air(9, 2, 22, .65, 800, 4800)
    return s.pcm(-3.7)


def snap():
    # Three staggered brittle fractures, followed by prismatic debris.
    s = Sound(349, 9006)
    s.pitch(0, 25, .72, 483, 159, 5, grit=.5)
    for d, level in ((0, 2.12), (8, 1.72), (24, 1.43)):
        s.air(d, .2, 5, level, 579, 8670)
        s.pitch(d, 7, level/3.5, 2460, 655, 2)
    s.air(17, 4, 27, .96, 1600, 7980, .4)
    for j in range(18):
        d = 15 + j**1.25*6 + s.rng.uniform(0, 5)
        hz = s.rng.uniform(1550, 5200)
        s.pitch(d, 23, .285*.91**j, hz*1.08, hz, 10, grit=.02)
        s.air(d, .2, 5, .42*.94**j, 2220, 8300)
    return s.pcm(-3.25)


def burst():
    # Rising charge resolves into a very short, wide-band blast and a fifth.
    s = Sound(602, 9007)
    s.air(0, 21, 24, 1.2, 300, 2100, 3.4)
    s.pitch(0, 20, .4, 160, 1190, 40, 21)
    s.pitch(3, 18, .2, 250, 1790, 40, 24)
    s.air(38, .25, 46, 2.25, 440, 8350, .25)
    s.pitch(39, 69, 1.39, 642, 93, 16, grit=.48)
    s.air(40, 7, 97, 1.81, 113, 2220, .31)
    s.pitch(74, 88, .69, 282, 88, 21, grit=.37)
    for j, f in enumerate((440, 660, 880, 1319, 1760, 2637)):
        s.pitch(39+j*22, 90-j*7, .28*.89**j, f*1.145, f, 8, attack=3, grit=.12)
    s.air(143, 13, 104, .72, 1670, 6570, .18)
    return s.pcm(-2.9)


def bruise():
    # A pair of rough, downward resonances, distinct from a successful jab.
    s = Sound(280, 9008)
    s.air(0, .18, 23, 1.52, 400, 3700, .55)
    s.pitch(0, 33, .86, 442, 137, 7, grit=.39)
    s.air(1, .21, 4, 1.34, 1140, 7330)
    s.pitch(12, 49, .45, 251, 94, 46, attack=7, grit=.64)
    s.pitch(17, 48, .38, 271, 89, 41, attack=9, grit=.53)
    s.air(12, 13, 44, 1.46, 273, 2040, .31)
    return s.pcm(-3.35)


def step():
    s = Sound(135, 9009)
    s.air(0, .6, 10, .91, 370, 3080, .6)
    s.pitch(2, 13, .43, 271, 96, 6)
    s.air(10, 6, 23, .56, 1340, 6310, .4)
    s.air(27, 3, 18, .63, 450, 2400)
    return s.pcm(-5.5)


def cache():
    s = Sound(380, 9010)
    s.air(0, .15, 9, .77, 890, 7150)
    for j, f in enumerate((659, 988, 1245, 1480)):
        s.pitch(j*40, 36+j*5, .63*.91**j, f*1.07, f, 1.5, 1.4, .14)
        s.pitch(j*40, 10, .16, f*4.02, f*4, 2, 1.1, 0)
    return s.pcm(-4.6)


def talk():
    s = Sound(94, 9011)
    s.air(0, .35, 6, .64, 940, 6300, .55)
    s.pitch(0, 15, .66, 492, 719, 8, 2, .23)
    s.pitch(1, 11, .17, 1260, 1090, 7, 1.8, .13)
    return s.pcm(-5.1)


def gate():
    # A relay, a rising electrical motor and the metallic latch.
    s = Sound(479, 9012)
    s.air(0, .4, 13, 1.22, 810, 6250)
    s.pitch(0, 14, .58, 906, 311, 3)
    s.air(14, 40, 91, 1.35, 337, 2110, 1.6)
    for k in (1, 2.03, 3):
        s.pitch(12, 116, .22/k, 132*k, 348*k, 96, 26, grit=.52)
    for j in range(9):
        s.air(19+j*20, .7, 5, .69, 415, 3380)
    s.air(222, .24, 20, 1.54, 720, 6780, .67)
    s.pitch(222, 26, .63, 622, 138, 6)
    for f in (369, 554, 1120, 2115):
        s.pitch(227, 49, .17, 1.15*f, f, 1.2, grit=.06)
    return s.pcm(-4.25)


BANK = (jab, boot, slam, slip, guard, snap, burst, bruise, step, cache, talk, gate)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    total = 0
    for cue in BANK:
        path = OUT / (cue.__name__ + ".wav")
        raw = encode(cue())
        if not args.check:
            OUT.mkdir(parents=True, exist_ok=True)
            path.write_bytes(raw)
        verify(path, raw)
        assert len(raw) < 60 * 1024
        total += len(raw)
    print(f"Total {total:,} bytes")
    assert total <= 220_000


if __name__ == "__main__":
    main()
