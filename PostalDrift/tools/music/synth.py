"""Postal Drift. Voice synthesis at 32 kHz, no recordings or sample libraries."""
from functools import lru_cache

import numpy as np
from scipy import signal

RATE = 32000
TAU = 2 * np.pi


def filt(y, frequency, kind='low', order=2):
    sos = signal.butter(order, frequency, fs=RATE, btype=kind, output='sos')
    return signal.sosfilt(sos, y, axis=0)


def unit(y):
    return y / max(np.max(np.abs(y)), 1e-9)


def time(seconds):
    return np.arange(round(seconds * RATE)) / RATE


def harmonics(p, weights, decay=1.):
    return sum(w * np.sin(i * p) * decay ** (i - 1) for i, w in enumerate(weights, 1) if w)


@lru_cache(640)
def voice(sound, note, gate_ms, scoop=False):
    """A single mono note. The gate controls the damper, not the tail length."""
    f = 440 * 2 ** ((note - 69) / 12)
    gate = gate_ms / 1000
    release = {
        'cloud': .75, 'strings': .38, 'cello': .32, 'organ': .08, 'flute': .18,
        'keys': .30, 'piano': .33, 'bell': .64, 'pan': .29, 'koto': .17,
        'mallet': .28, 'nylon': .19, 'clean': .14, 'power': .074, 'guitar': .105,
        'bass': .052, 'pick': .054, 'sub': .049, 'reese': .068
    }.get(sound, .113)
    t = time(gate + release)
    rng = np.random.default_rng(335 + note)
    bend = -.125 if scoop else -.028 if sound in ('reed', 'horn', 'flute', 'guitar') else .01
    settle = .035 if scoop else .012
    p = TAU * f * (t + bend * settle * (1 - np.exp(-t / settle)))
    # Pitch vibrato gradually enters on longer held notes.
    vibrato = f * .00142 * np.sin(TAU * (4.9 + note % 4 * .19) * t) * np.clip((t - .084) / .16, 0, 1)
    q = p + vibrato

    def env(attack, decay, sustain):
        return np.minimum(1, t / min(attack, gate * .72)) * (sustain + (1 - sustain) * np.exp(-t / decay))

    def noise(lo, hi):
        return unit(filt(rng.standard_normal(len(t)), (lo, hi), 'band'))

    if sound == 'keys':
        # FM tine electric piano. The hammer excites a higher mode briefly.
        mod = (1.29 * np.exp(-t / .106) + .11) * np.sin(2.004 * p)
        y = np.sin(p + mod) + .32 * np.sin(p * 1.002 + mod * .42)
        y += .22 * np.sin(p * 3.987) * np.exp(-t / .072)
        y *= env(.003, .54, .15) * (.94 + .06 * np.cos(t * 29 + note))
    elif sound == 'piano':
        # Detuned string pair, stretched partials, soft key thump.
        y = .115 * noise(82, 1320) * np.exp(-t / .026)
        for k, a in enumerate((1, .63, .26, .23, .13, .054, .041, .026, .018), 1):
            partial = p * k * np.sqrt(1 + .000067 * k ** 2)
            y += a * (np.sin(partial) + .51 * np.sin(partial * .9978 + .14)) * np.exp(-t * k * .84)
        y *= env(.003, .11, .72)
    elif sound in ('bell', 'pan', 'mallet'):
        ratios = {'bell': (2.004, 3.007, 4.107, 5.23), 'pan': (1.993, 2.976, 4.01, 5.94),
                  'mallet': (3.99, 9.75, 2.015, 5.17)}[sound]
        amps = {'bell': (.53, .27, .26, .12), 'pan': (.78, .61, .35, .12),
                'mallet': (.38, .14, .25, .11)}[sound]
        y = np.sin(p)
        for k, (ratio, amp) in enumerate(zip(ratios, amps), 1):
            if ratio * f < 13600:
                y += amp * np.sin(p * ratio) * np.exp(-t * k * (3.4 if sound != 'mallet' else 14))
        if sound == 'pan':
            y += .41 * np.sin(p * 1.014 + 1.33 * np.exp(-t / .039) * np.sin(p))
        y *= env(.002, {'bell': .41, 'pan': .23, 'mallet': .171}[sound], .026)
    elif sound in ('clean', 'nylon', 'guitar', 'power', 'koto'):
        # Pick position sets the nulls of a plucked string. Pickup and neck
        # position change the partials before the amplifier's overdrive.
        pos = {'clean': .106, 'nylon': .217, 'guitar': .159, 'power': .124, 'koto': .081}[sound]
        wave = q if sound in ('guitar', 'koto') else p
        y = .12 * noise(1170, 7110) * np.exp(-t / .018)
        for k in range(1, min(14, int(13600 / f))):
            amp = np.sin(np.pi * k * pos) * np.sin(np.pi * .308 * k) / k ** 1.24
            y += amp * np.sin(wave * k * np.sqrt(1 + k * k * .000043)) * np.exp(-t * k * .75)
        if sound in ('guitar', 'power'):
            y += .171 * np.sin(wave * 1.004) * np.exp(-t / 1.8)
            y += .085 * np.sin(wave * 2.985) + .04 * np.sin(wave * 4.006)
            y = np.tanh(y * (5.24 if sound == 'guitar' else 6.95))
            y = filt(y + .76 * filt(y, (818, 3290), 'band'), 4550, 'low', 3)
            y *= env(.006, .52, .65)
        elif sound == 'koto':
            y += .19 * np.sin(q * 1.006 + .28 * np.sin(p)) * np.exp(-t / .28)
            y *= env(.0017, .156, .13)
        else:
            y += .125 * np.sin(p * 1.003)
            y *= env(.002, .35, .11)
    elif sound in ('cello', 'strings', 'cloud'):
        cloud = sound == 'cloud'
        partials = (1, .3, .19, .06, .05) if cloud else (1, .68, .54, .29, .23, .24, .13, .11, .07, .06)
        y = np.zeros_like(t)
        for i in (-1, 0, 1):
            w = q * (1 + i * .0028) + i * .39 + .27 * np.sin(7.9 * t + i * 1.8)
            y += harmonics(w, partials)
        if sound == 'cello':
            y += .17 * noise(252, 3000)
            y += 1.6 * filt(y, (315, 802), 'band')
        y = np.tanh(y * .24) * env(.161 if cloud else .066, .46, .78)
    elif sound == 'organ':
        y = np.sin(p * .5) * .24 + harmonics(p, (1, .52, .39, .27, .10, .12))
        y *= (.82 + .18 * np.sin(t * 38)) * env(.004, .026, .62)
    elif sound == 'flute':
        y = harmonics(q, (1, .39, .21, .09, .05)) + .19 * np.sin(2 * q) * np.exp(-t / .054)
        y += (.22 + .46 * np.exp(-t / .091)) * noise(1050, 6810)
        y *= env(.033, .17, .76) * (.95 + .05 * np.sin(t * 27))
    elif sound == 'horn':
        # Trumpets open their filters just after the attack.
        y = np.zeros_like(t)
        for scale, phase in ((.993, -.33), (1.001, .09), (1.005, .32)):
            w = q * scale + phase
            y += harmonics(w, (1, .82, .67, .51, .39, .32, .21, .15, .10),
                           .89 + .105 * np.sin(np.minimum(t * 35, np.pi / 2)))
        y = np.tanh(.29 * y) * env(.019, .18, .48)
    elif sound in ('reed', 'accordion'):
        partials = (1, .47, .48, .25, .17, .18, .09, .08, .04, .04)
        y = harmonics(q, partials)
        if sound == 'accordion':
            y += harmonics(q * 1.008 + .21, (1, .31, .46, .19, .09))
            y += .32 * np.sin(q / 2)
        else:
            y += .14 * noise(1540, 5100)
            y += .75 * filt(y, (595, 1304), 'band')
            y += .28 * np.sin(2 * q + .6 * np.sin(q))
            y = np.tanh(.68 * y)
        y *= env(.021, .17, .73)
    elif sound in ('saw', 'pulse', 'chip', 'arp'):
        if sound == 'saw':
            y = sum(harmonics(q * s + i * .49, (1, .5, .33, .25, .2, .16, .14, .12, .11))
                    for i, s in enumerate((.991, .997, 1, 1.004, 1.009), -2))
            y = np.tanh(y * .24)
        elif sound == 'chip':
            y = harmonics(p, (1, .62, .29, 0, -.158, -.173, -.114, 0, .102))
        elif sound == 'pulse':
            y = harmonics(q, (1, 0, .31, 0, .16, 0, .114, 0, .081))
            y += .34 * np.sin(q * 1.004) + .3 * np.sin(q * .5)
        else:
            y = harmonics(p, (1, .73, .51, .35, .18, .12), np.exp(-t * 6))
            y += .42 * np.sin(p * 2.002 + .63)
        y *= env(.003, .099 if sound == 'arp' else .23, .054 if sound == 'arp' else .60)
    elif sound in ('bass', 'pick', 'sub', 'reese'):
        w = p + TAU * f * .00131 * (1 - np.exp(-t / .007))
        if sound in ('pick', 'bass'):
            y = harmonics(w, (1, .62, .37, .18, .14, .08, .08, .04))
            y += harmonics(w, (0, 0, 0, 0, .21, .23, .34, .28, .22, .18, .20, .19, .137)) * np.exp(-t / .044)
            y += .29 * noise(380, 3010) * np.exp(-t / .025)
            y = np.tanh(y * (1.69 if sound == 'pick' else .88))
        elif sound == 'reese':
            y = np.zeros_like(t)
            for s in (.986, 1.016):
                y += harmonics(p * s, (1, .7, .6, .4, .3, .2, .15, .13, .109, .098))
            y = np.sin(p) + .82 * np.tanh(y + .7 * filt(y, (290, 1160), 'band'))
        else:
            y = .98 * np.sin(p) + .53 * np.sin(w * 2) + .21 * np.sin(w * 3) + .13 * np.sin(w * 4)
            y += .41 * np.sin(p * 7 + 1.31 * np.sin(p * 3)) * np.exp(-t / .047)
        y *= env(.003, .16, .61)
    else:
        raise ValueError(f'Unknown voice {sound}')
    # Consistent energy for groups with very different numbers of oscillators.
    front = y[:min(round(gate * RATE), int(RATE * .21))]
    y *= .4 / max(.023, np.sqrt(np.mean(front ** 2)))
    y *= np.clip((t[-1] - t) / release, 0, 1) ** 2
    return y.astype(np.float32)


def kit(seed):
    rng = np.random.default_rng(162 + seed)
    t = time(1.77)

    def noise(lo, hi):
        return unit(filt(rng.normal(size=len(t)), (lo, hi), 'band'))

    def fall(start, end, speed):
        return np.sin(TAU * (end * t + speed * (start - end) * (1 - np.exp(-t / speed))))

    def cut(x, duration, drive=1):
        x = np.tanh(x[:round(duration * RATE)] * drive)
        x[:18] *= np.linspace(0, 1, 18)
        x[-360:] *= np.linspace(1, 0, 360)
        return unit(x).astype(np.float32)

    d = {}
    # Three kick bodies: acoustic, tuned electronic, tight breakbeat.
    for name, root, decay, drive in [('kick', 59, .099, 1.7), ('four', 50, .15, 2.2), ('break', 72, .074, 2.4)]:
        shell = fall(177, root, .026) + .43 * fall(326, root * 2.002, .015)
        shell += .24 * fall(1052, 315, .006) * np.exp(-t / .017)
        y = shell * np.exp(-t / decay) + .93 * noise(802, 5190) * np.exp(-t / .011)
        d[name] = cut(y, .43, drive)
    for name, root, decay in [('snare', 186, .104), ('tight', 225, .069), ('big', 160, .155)]:
        y = (.63 * fall(341, root, .014) + .37 * fall(538, root * 1.69, .021)) * np.exp(-t / .062)
        y += (1.31 * noise(1250, 9310) + .86 * noise(359, 2490)) * np.exp(-t / decay)
        d[name] = cut(y, .366, 1.92)
    d['rim'] = cut((fall(1279, 899, .007) + .37 * fall(912, 673, .004)) * np.exp(-t / .023)
                   + noise(611, 7140) * np.exp(-t / .011), .136, 1.1)
    bursts = sum(np.roll(np.exp(-t / .008), round(delay * RATE)) for delay in (0, .009, .021, .033))
    d['clap'] = cut((noise(826, 4120) + .61 * noise(890, 7010)) * (bursts + .61 * np.exp(-t / .119)), .32, 1.58)
    for name, freq, decay in [('hi', 176, .114), ('lo', 107, .156), ('taiko', 74, .272),
                              ('conga', 264, .116), ('bongo', 412, .074)]:
        shell = fall(1.49 * freq, freq, .024) + .52 * fall(2.1 * freq, 1.51 * freq, .035)
        y = shell * np.exp(-t / decay) + noise(321, 2200) * np.exp(-t / .027)
        d[name] = cut(y, .83, 1.31)
    d['cow'] = cut((np.sin(TAU * 565 * t) + np.sin(TAU * 827 * t)) * np.exp(-t / .085), .35, 1.34)
    d['shaker'] = cut(noise(5580, 13500) * np.minimum(1, t / .019) * np.exp(-t / .052), .19, .78)
    metal = sum(.026 * np.sin(t * TAU * f) for f in (4114, 5109, 6133, 6288, 6852, 8237, 9799, 10011))
    for name, decay, hz in [('hat', .03, 5080), ('open', .122, 3810), ('ride', .29, 4680), ('crash', .47, 2510)]:
        y = metal + noise(hz, 12950)
        if name == 'ride':
            y += .099 * np.sin(TAU * 3070 * t) + .071 * np.sin(TAU * 3703 * t)
        if name == 'crash':
            y += .38 * noise(990, 6530)
        d[name] = cut(y * np.exp(-t / decay), min(1.62, decay * 4), 1.36)
    d['riser'] = cut(noise(479, 9051) * t ** 2, 1.)
    return d
