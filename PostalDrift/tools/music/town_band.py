"""Low-key instruments and small ensemble for the six Postal Drift towns."""
from functools import lru_cache

import numpy as np

from arrange import Session
from synth import RATE, TAU, filt, harmonics, time, unit, voice


TOWN_VOICES = {'flugel', 'melodica', 'vibes', 'celesta', 'whistle', 'clav', 'felt', 'upright'}


@lru_cache(256)
def solo(sound, note, gate_ms, slide):
    gate = gate_ms / 1000
    release = {'vibes': .59, 'celesta': .71, 'felt': .43, 'whistle': .22,
               'clav': .082, 'upright': .085}.get(sound, .16)
    t = time(gate + release)
    rng = np.random.default_rng(4731 + note)
    f = 440 * 2 ** ((note - 69) / 12)
    bend = -.105 if slide else -.022 if sound in ('flugel', 'whistle') else .011
    p = TAU * f * (t + bend * .023 * (1 - np.exp(-t / .023)))
    q = p + f * .00118 * np.sin(TAU * (4.7 + .094 * (note % 5)) * t) * np.clip((t - .12) / .2, 0, 1)

    def env(attack, decay, hold):
        return np.minimum(1., t / min(attack, gate * .64)) * (hold + (1 - hold) * np.exp(-t / decay))

    def air(lo, hi):
        return unit(filt(rng.normal(size=len(t)), (lo, hi), 'band'))

    if sound == 'flugel':
        # A single soft brass voice. The spectral swell outlasts the attack.
        colour = .65 + .31 * np.sin(np.minimum(t * 17, np.pi / 2))
        y = harmonics(q, (1, .79, .38, .24, .18, .09, .07), colour)
        y += .12 * air(336, 2400) * np.exp(-t / .072)
        y = filt(np.tanh(.94 * y), 3520) * env(.043, .23, .68)
    elif sound == 'melodica':
        y = harmonics(q, (1, .46, .29, .18, .14, .06))
        y += .69 * harmonics(q * .993, (1, .41, .18, .17)) + .085 * air(756, 2790)
        y *= env(.027, .32, .56)
    elif sound in ('vibes', 'celesta'):
        # The vibraphone's rotating resonator modulates the sustained tone.
        y = np.sin(p) + .24 * np.sin(2.008 * p)
        if sound == 'vibes':
            y += .19 * np.sin(4.004 * p) * np.exp(-t / .052)
            y += .11 * np.sin(9.88 * p) * np.exp(-t / .037)
            y *= env(.0048, .39, .18) * (.84 + .16 * np.sin(27 * t))
        else:
            y += .53 * np.sin(2.986 * p) * np.exp(-t / .119)
            y += .12 * np.sin(5.327 * p) * np.exp(-t / .085)
            y += .24 * np.sin(1.005 * p)
            y *= env(.002, .246, .062)
    elif sound == 'whistle':
        y = np.sin(q * .999) + .119 * np.sin(q * 1.999) + .066 * np.sin(q * 2.996)
        y += air(1520, 7230) * (.12 + .53 * np.exp(-t / .052))
        y *= env(.046, .36, .75) * (.97 + .03 * np.cos(27.8 * t))
    elif sound == 'clav':
        # Move the wah peak from the eighth partial to the second as the
        # string damps. Stop adding partials well below the Nyquist frequency.
        centre = 1.63 + 6.74 * np.exp(-t / .086)
        y = air(732, 4560) * .15 * np.exp(-t / .018)
        for k in range(1, min(13, int(12400 / f))):
            weight = (.83 + 2.9 * np.exp(-((centre - k) / 1.29) ** 2)) / k
            y += weight * np.sin(p * k * (1 + .000026 * k * k))
        y = np.tanh(.95 * y) * env(.0025, .136, .068)
    elif sound == 'felt':
        y = .072 * air(194, 1171) * np.exp(-t / .031)
        for k, weight in enumerate((1, .63, .21, .11, .072, .04), 1):
            u = k * p * (1 + .000035 * k ** 2)
            y += weight * (np.sin(u) + .39 * np.sin(u * 1.0027)) * np.exp(-t * k * .76)
        y *= env(.009, .15, .73)
    elif sound == 'upright':
        y = .196 * air(214, 1304) * np.exp(-t / .029)
        y += harmonics(p, (1, .86, .51, .36, .18, .17, .12), np.exp(-t / .39))
        y += .24 * filt(y, (123, 388), 'band')
        y *= env(.007, .264, .16)
    else:
        raise ValueError(sound)
    front = y[:round(min(gate, .21) * RATE)]
    y *= .4 / max(.024, np.sqrt(np.mean(front ** 2)))
    y *= np.clip((t[-1] - t) / release, 0., 1.) ** 2
    return y.astype(np.float32)


class TownBand(Session):
    def __init__(self, i, song):
        super().__init__(i, song)
        rng = np.random.default_rng(708 + i)
        t = time(.40)
        brushes = unit(filt(rng.standard_normal(len(t)), (971, 7600), 'band'))
        brushes *= np.minimum(1., t / .021) * np.exp(-t / .119) * np.clip((.39 - t) / .074, 0, 1)
        for name in ('snare', 'tight', 'clap'):
            self.kit[name] = (.33 * np.pad(self.kit[name], (0, len(t) - len(self.kit[name]))) +
                              .87 * brushes).astype(np.float32)
        for name in ('kick', 'break', 'taiko'):
            hit = self.kit[name]
            self.kit[name] = (filt(hit, 1670) * np.exp(-time(len(hit) / RATE) / .236)).astype(np.float32)
        for name, gain in [('rim', .53), ('crash', .35), ('hi', .57), ('lo', .50),
                           ('riser', .2), ('open', .59), ('ride', .64)]:
            self.kit[name] *= gain

    def note(self, pos, gate, sound, n, amp, pan, bus='band', scoop=False):
        if bus == 'lead':
            amp *= .81 if sound in ('whistle', 'melodica', 'clav') else .93
        ms = max(28, round(gate * self.unit * 1000))
        generate = solo if sound in TOWN_VOICES else voice
        self.mix(bus, generate(sound, n, ms, scoop), self.at(pos), amp, pan)

    def bass(self, groove, i, start, span, sym, root, dest):
        if self.index == 22:
            # Walk into the next change by a semitone. Avoid playing a fifth
            # above an inverted bass, or a fourth on the short turnaround.
            third = 3 if 'm' in sym else 4
            path = (root, root + third, root + 7, dest - 1) if span == 16 else (root, dest - 1)
            for k, n in enumerate(path):
                self.note(start + 4 * k, 3.64, 'upright', n, .462 if k % 2 == 0 else .374, 0, 'bass')
        else:
            super().bass(groove, i, start, span, sym, root, dest)

    def backing(self, layers, i, start, span, root, notes):
        for layer in layers:
            if layer == 'wheel':
                # Every revolution the two blocks touch at a different pitch.
                for j, pos in enumerate((0, 3, 6, 8, 11, 14)):
                    if pos < span:
                        k = (0, 2, 1, 3, 2, 1)[j]
                        self.note(start + pos, 1.57, 'mallet', notes[k], .19 if j % 3 == 0 else .126,
                                  -.53 if j < 3 else .52)
            elif layer == 'mill':
                for pos in range(0, span, 4):
                    # A low note then a pair of upper notes on the offbeat.
                    self.note(start + pos, 2.68, 'nylon', notes[0], .196, -.32)
                    for k in (2, 3):
                        self.note(start + pos + 2 + .054 * k, 1.5, 'nylon', notes[k], .127, .34)
            elif layer in ('mute', 'skank'):
                funk = layer == 'mute'
                for pos in ((3, 6, 9, 11, 14) if funk else (2, 6, 10, 14)):
                    if pos < span:
                        for k in (1, 2, 3):
                            self.note(start + pos + k * .026, .59 if funk else 1.16,
                                      'clav' if funk else 'clean', notes[k] + 12,
                                      .079 if funk else .104, -.52)
            elif layer == 'orbit':
                for j, pos in enumerate((0, 4, 6, 9, 12, 14)):
                    k = (0, 2, 1, 3, 2, 1)[j]
                    if pos < span:
                        self.note(start + pos, 3.49, 'keys', notes[k], .184, .68 * np.cos(j * np.pi / 3))
            elif layer == 'feltpad':
                for k, n in enumerate(notes):
                    self.note(start + .077 * k, span * .83, 'felt', n, .137, (-.28, .59, -.54, .29)[k])
            else:
                super().backing((layer,), i, start, span, root, notes)

    def master(self):
        self.buffers['drums'] *= .76 if self.index in (20, 23) else .91
        self.buffers['band'] *= .90
        self.buffers['bass'] *= .84
        # A short, quiet cross-channel return gives the small ensemble width.
        band = self.buffers['band']
        band += .186 * np.roll(filt(band[:, ::-1], (397, 4410), 'band'), round(.023 * RATE), axis=0)
        return super().master() * np.float32(.854)
