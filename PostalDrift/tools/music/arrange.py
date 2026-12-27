"""Arranger and circular stereo bus mixer for the Postal Drift charts."""
from dataclasses import dataclass
from functools import lru_cache
import re

import numpy as np
from scipy import signal

from chart import events, harmony
from synth import RATE, filt, kit, time, voice


@dataclass(frozen=True)
class Groove:
    kit: str
    kicks: tuple
    snare: tuple
    hats: str
    bass: str
    figures: tuple
    level: float = 1.
    perc: str = ''


# Each bass figure names a note and its duration in sixteenths. "d" leads
# chromatically into the next bass, "o" plays an octave pop.
GROOVES = {
    'breeze': Groove('live', ((0, 6, 8, 14), (0, 3, 7, 10, 14)), (4, 12), 'funk', 'bass',
                     ('r3o1.2f1o1r3f1.2o2', 'r3o1.2r1f3o2.2f1d1')),
    'lounge': Groove('rim', ((0, 7, 10), (0, 6, 10, 15)), (4, 12), 'swing', 'bass',
                     ('r5.2f3o3.1f2', 'r3.2o1f4.1r3.1d1'), .76, 'shaker'),
    'calypso': Groove('rim', ((0, 6, 11), (0, 3, 8, 11, 14)), (4, 12), 'open', 'bass',
                      ('r4.2f3o2r3f2', 'r2.1o3r2.1f2o3.1d1'), .92, 'island'),
    'bossa': Groove('rim', ((0, 6, 8, 14), (0, 6, 8, 14)), (0, 3, 6, 10, 13), 'soft', 'bass',
                    ('r5.1f2o5.1f2', 'r6f2o4.2f1d1'), .74, 'latin'),
    'mist': Groove('wood', ((0, 8), (0, 6, 10)), (4, 12), 'shuffle', 'bass',
                   ('r6f2o6f2', 'r4.2o2f4.2d2'), .82, 'forest'),
    'garage': Groove('club', ((0, 6, 10), (0, 7, 9, 14)), (4, 12), 'swing', 'sub',
                     ('r3.3r2.1f1o3.2r1', 'r4.2f1r2o3.2r2'), .94, 'shaker'),
    'snow': Groove('club', ((0, 6, 8, 11), (0, 3, 6, 10, 14)), (4, 12), 'ticks', 'sub',
                   ('r6o2r3f3o2', 'r3f3o2r4.2o2'), .90),
    'horizon': Groove('house', ((0, 4, 8, 12), (0, 4, 8, 12, 15)), (4, 12), 'open', 'sub',
                      ('.2r2.2o2.2r2.2f2', 'r2o2.2f2.2r2.1o1f2'), .93),
    'punk': Groove('rock', ((0, 2, 6, 8, 10), (0, 3, 6, 8, 11, 14)), (4, 12), 'ride', 'pick',
                   ('r2r2r2o2r2r2r2f2', 'r2r2o2f2r2r2f2d2'), 1.10),
    'salsa': Groove('live', ((0, 3, 6, 11, 14), (0, 6, 8, 11, 14)), (4, 12), 'funk', 'bass',
                    ('r3.3f2r3.3o2', 'r2.1o3f2r3.2r1f1d1'), .99, 'latin'),
    'dojo': Groove('drums', ((0, 3, 6, 8, 10, 14), (0, 2, 6, 8, 11, 14)), (4, 12), 'shuffle', 'pick',
                   ('r3r1.2o2r3f1.2r2', 'r2f2o2r2r3f1o2f2'), 1.09, 'forest'),
    'breaks': Groove('tight', ((0, 7, 10), (0, 2, 7, 10, 15)), (4, 12), 'funk', 'reese',
                     ('r6.1o1.2r4.2', 'r3.1f2.1r3o3.2d1'), 1.08, 'breaks'),
    'wave': Groove('rock', ((0, 4, 8, 12), (0, 3, 4, 8, 11, 14)), (4, 12), 'ticks', 'reese',
                   ('r2o2r2o2r2o2f2o2', 'r2o2r2o2r2f2o2d2'), 1.03),
    'euro': Groove('house', ((0, 4, 8, 12), (0, 4, 7, 8, 12, 14)), (4, 12), 'open', 'pick',
                   ('r2r1o1r2r1o1r2r1o1r2f2', 'r2r1o1r2f2r2r1o1f2o2'), 1.11),
    'chip': Groove('tight', ((0, 3, 6, 8, 11), (0, 2, 6, 8, 11, 14)), (4, 12), 'ticks', 'sub',
                   ('r2o1r1.2f2r2o1r1f2o2', 'r2o2r3f1o2r2.2d2'), 1.02),
    'midnight': Groove('rim', ((0, 7, 11), (0, 5, 10)), (4, 12), 'brush', 'bass',
                       ('r5.2f3o4.2', 'r4.2f3o3.2d2'), .70, 'shaker'),
    'slow': Groove('soft', ((0, 8, 11), (0, 6, 10)), (4, 12), 'soft', 'bass',
                   ('r7f1o6f2', 'r6f2r6d2'), .75),
    'half': Groove('tight', ((0, 6), (0, 3, 10)), (8,), 'ticks', 'sub',
                   ('r6.2f6.2', 'r8o6d2'), .80),
    'lift': Groove('live', ((0, 8), (0, 8, 14)), (4, 12), 'soft', 'bass',
                   ('r6.2o5.1f2', 'r4f4o4f2d2'), .81),
    'still': Groove('none', ((), ()), (), 'none', 'bass', ('r14.2', 'r11.2f3'), .62),
    'solo': Groove('none', ((), ()), (), 'none', 'bass', ('.16', '.16'), .60),
}


KIT = {
    'live': ('kick', 'snare'), 'house': ('four', 'clap'), 'club': ('break', 'clap'),
    'rock': ('kick', 'big'), 'rim': ('kick', 'rim'), 'soft': ('kick', 'snare'),
    'wood': ('taiko', 'rim'), 'drums': ('break', 'big'), 'tight': ('break', 'tight'),
}


@lru_cache(None)
def bass_figure(s):
    out, pos = [], 0
    for kind, length in re.findall(r'([rofd.])(\d+)', s):
        if kind != '.':
            out.append((pos, kind, int(length)))
        pos += int(length)
    assert pos == 16, s
    return out


# Rhythm guitar / keyboard figures. Position, gate and accent.
COMP = {
    'funk': ('clean', .103, -0.49, [(1, .58, .45), (3, 1.4, 1.), (7, .72, .57), (10, 1.4, 1.), (14, 1., .77)]),
    'up': ('clean', .122, -.47, [(2, 1.4, 1), (6, .9, .72), (10, 1.3, .91), (14, .85, .73)]),
    'latin': ('nylon', .163, -.40, [(0, 2.4, 1), (3, 1.7, .75), (6, 2.7, 1), (10, 1.6, .91), (13, 1.8, .85)]),
    'keys': ('keys', .162, .25, [(0, 4.3, 1.), (6, 1.68, .7), (11, 3.2, .81)]),
    'laze': ('keys', .151, .21, [(0, 6.4, 1.), (7, 1.7, .63), (10, 4.3, .79)]),
    'organ': ('organ', .099, .34, [(0, 5.4, .79), (6, 1.44, 1), (10, 4.6, .78)]),
    'club': ('piano', .162, -.31, [(2, 1.6, .99), (6, 1.32, .86), (10, 1.62, 1), (14, 1.52, .75)]),
    'off': ('saw', .098, -.36, [(2, 1.03, 1), (6, .87, .85), (10, 1.12, 1), (14, 1, .8)]),
    'brass': ('horn', .134, .32, [(3, 1.7, 1.), (10, 1.47, 1), (14, 1, .69)]),
    'punch': ('horn', .127, -.28, [(0, 2.5, 1.), (6, 1.32, .72), (11, 2.6, .98)]),
    'mon': ('piano', .137, -.32, [(2, 1.61, .87), (5, 1.66, .93), (7, 2.48, 1.), (10, 1.62, .82), (14, 1.71, .97)]),
    'strum': ('nylon', .152, -.26, [(0, 6.74, 1.), (8, 4.11, .78), (14, 1.82, .67)]),
    'stabs': ('chip', .103, .33, [(0, 1, 1), (3, 1, .78), (6, 1.1, .94), (11, 1, .88), (14, 1., .77)]),
}

PICK = {
    'harp': ('nylon', .207, 2, 2.86, '01231232'),
    'piano': ('piano', .182, 2, 4.63, '02130213'),
    'plucks': ('koto', .147, 2, 1.61, '02031023'),
    'seq': ('arp', .139, 2, 1.53, '02312031'),
    'rpm': ('arp', .130, 1, .79, '02130231'),
    'bits': ('pulse', .111, 1, .65, '01230132'),
    'chimes': ('bell', .119, 4, 2., '0231'),
    'ice': ('mallet', .127, 2, 1.38, '03120132'),
    'bow': ('strings', .144, 2, 1.39, '01020312'),
}


class Session:
    def __init__(self, index, song):
        self.song = song
        self.index = index
        self.rng = np.random.default_rng(963 + index)
        self.buffers = {
            key: np.zeros((round(song.seconds * RATE), 2), dtype=np.float32)
            for key in ('drums', 'bass', 'lead', 'band', 'pad')}
        self.n = len(self.buffers['drums'])
        self.duck = np.zeros(self.n, dtype=np.float32)
        self.unit = 15 / song.bpm
        self.kit = kit(index)
        self.bar = 0

    def at(self, pos):
        # Swing only the offbeats. Interpolate displacements for strums.
        offset = self.song.swing * (1 - abs(pos % 2 - 1))
        return round((16 * self.bar + pos + offset) * self.unit * RATE) % self.n

    def mix(self, bus, x, start, amp, pan):
        stereo = x[:, None] * (amp * np.sqrt([1 - pan, 1 + pan])).astype(np.float32)
        n = min(len(stereo), self.n - start)
        self.buffers[bus][start:start + n] += stereo[:n]
        if n < len(stereo):
            self.buffers[bus][:len(stereo) - n] += stereo[n:]

    def note(self, pos, gate, sound, n, amp, pan, bus='band', scoop=False):
        x = voice(sound, n, max(28, round(gate * self.unit * 1000)), scoop)
        self.mix(bus, x, self.at(pos), amp, pan)

    def drums(self, groove, i, last):
        if groove.kit == 'none':
            return

        def hit(pos, name, amp, pan=0):
            self.mix('drums', self.kit[name], self.at(pos), amp * groove.level, pan)

        kick, snare = KIT[groove.kit]
        fill = last or i % 8 == 7
        for p in groove.kicks[i % 2]:
            hit(p, kick, .82 * (1 if p % 4 == 0 else .86))
            if groove.kit == 'drums' and p in (0, 8):
                hit(p, 'taiko', .46, -.19 if p else .19)
            tail = np.exp(-time(.33) / .084)
            offset = self.at(p)
            count = min(len(tail), self.n - offset)
            self.duck[offset:offset + count] = np.maximum(self.duck[offset:offset + count], tail[:count])
            if count < len(tail):
                left = len(tail) - count
                self.duck[:left] = np.maximum(self.duck[:left], tail[count:])

        for p in groove.snare:
            hit(p + .024, snare, .39 if snare == 'rim' else .514, -.055)
            if groove.kit in ('live', 'tight', 'rock'):
                hit(p + .084, 'clap', .26, .23)
            elif groove.kit == 'wood':
                hit(p + .048, 'hi', .4, .28)
            elif groove.kit == 'drums':
                hit(p + .026, 'rim', .38, .17)
                hit(p + .048, 'hi', .48, -.26)
            elif groove.kit in ('club', 'house'):
                hit(p, 'tight', .43, -.12)
        style = groove.hats
        for p in range(16):
            if p % 2 and style not in ('funk', 'swing', 'shuffle', 'ticks'):
                continue
            if p % 2 and style == 'ticks' and (p + i) % 3:
                continue
            vel = [.12, .062, .162, .075][p % 4]
            cymbal = 'hat'
            if style == 'brush':
                cymbal, vel = ('ride' if p in (2, 8) else 'shaker'), vel * .72
            elif style == 'soft':
                cymbal, vel = 'shaker', vel * .85
            elif style == 'open' and p % 4 == 2:
                cymbal = 'open'
            elif style == 'ride':
                cymbal = 'ride' if i % 4 >= 2 or p % 4 == 0 else 'open'
            elif style in ('funk', 'ticks', 'swing') and p == 14 and i % 2:
                cymbal = 'open'
            elif style == 'shuffle':
                cymbal = 'shaker' if p % 2 else 'hat'
            hit(p + self.rng.uniform(-.019, .019), cymbal, vel * self.rng.uniform(.85, 1.1),
                .34 if p % 2 == 0 else -.18)
        if groove.perc == 'island':
            for p in ((0, 3, 6, 11, 14) if i % 2 == 0 else (2, 6, 9, 11, 14)):
                hit(p, 'bongo' if p % 2 else 'conga', .24 if p % 3 == 0 else .175, -.48)
        elif groove.perc == 'latin':
            for p in ((3, 6, 9, 11, 14, 15) if i % 2 == 0 else (1, 3, 6, 10, 12, 14)):
                hit(p, 'conga' if p % 3 else 'bongo', .23 if p % 2 == 0 else .17, -.45)
            if i % 4 >= 2:
                for p in (0, 6, 10):
                    hit(p, 'cow', .14, .38)
        elif groove.perc == 'forest':
            for p in (3, 6, 11, 14):
                hit(p, 'lo' if p % 2 else 'hi', .21 if not p % 2 else .16, -.41)
        elif groove.perc == 'shaker':
            for p in (1, 3, 6, 9, 11, 14):
                hit(p, 'shaker', .143, -.55)
        elif groove.perc == 'breaks':
            for p in ((3, 6, 9, 13, 15) if i % 2 else (2, 5, 8, 11, 14)):
                hit(p + .031, 'tight', .16 if p % 2 else .114, -.24)
        if i == 0 and groove.hats != 'brush':
            hit(0, 'crash', .22, .26)
        if fill:
            if groove.kit in ('soft', 'rim'):
                for p in (11, 14, 15):
                    hit(p, 'rim', .23, -.26)
            else:
                for p, name in zip((10, 11, 13, 14, 15), ('tight', 'tight', 'hi', 'lo', 'tight')):
                    hit(p, name, .34 if p < 14 else .47, .16 * (p - 13))
                if groove.kit in ('house', 'club', 'tight'):
                    hit(16 - 1 / self.unit, 'riser', .255, .33)
        elif i % 4 == 3:
            for p in (11, 14, 15):
                hit(p, 'hi' if p != 15 else 'lo', .25, (p - 13) * .22)
        elif i % 2 and groove.kit not in ('soft', 'rim'):
            hit(9, snare, .145, -.18)

    def bass(self, groove, i, start, span, sym, root, dest):
        for p, key, length in bass_figure(groove.figures[i % 2]):
            if p >= span:
                break
            # With a written inversion the fifth above the *bass* may clash.
            fifth = 12 if '/' in sym else 6 if sym in ('Bø', 'Fo', 'C#o', 'G#o') else 7
            n = {'r': root, 'f': root + fifth, 'o': root + 12, 'd': dest - 1}[key]
            gate = min(span - p, length) * (.81 if groove.bass == 'pick' else .92)
            self.note(start + p, gate, groove.bass, n, .503 * groove.level * (1 if key == 'r' else .81),
                      0., 'bass', key == 'd')

    def backing(self, layers, i, start, span, root, notes):
        for layer in layers:
            if layer in ('cloud', 'strings'):
                for j, n in enumerate(notes):
                    self.note(start + .024 * j, span * .91, layer, n,
                              .108 if layer == 'cloud' else .124, (-.59, .48, -.33, .68)[j], 'pad')
            elif layer in COMP:
                sound, amp, pan, figure = COMP[layer]
                for pos, length, accent in figure:
                    if pos >= span:
                        continue
                    order = (0, 1, 2, 3) if pos % 4 == 0 else (3, 2, 1, 0)
                    for k, j in enumerate(order):
                        if layer == 'funk' and j == 0:
                            continue
                        octave = 12 if layer in ('funk', 'up', 'mon') else 0
                        self.note(start + pos + .038 * k, min(span - pos, length),
                                  sound, notes[j] + octave, amp * accent, pan + .08 * (j - 1.5))
            elif layer in PICK:
                sound, amp, step, gate, seq = PICK[layer]
                for j, pos in enumerate(range(0, span, step)):
                    n = notes[int(seq[j % len(seq)])]
                    octave = 12 if layer in ('chimes', 'seq', 'rpm', 'ice', 'bits') else 0
                    self.note(start + pos, gate, sound, n + octave, amp * (1 if j % 2 == 0 else .79),
                              -.48 if j % 2 == 0 else .49)
            elif layer in ('rock', 'drive'):
                for p in range(0, span, 2):
                    if layer == 'drive' and p in (2, 10):
                        continue
                    for j, n in enumerate((root + 12, root + 19)):
                        self.note(start + p + .036 * j, 1.74 if p % 4 == 0 else .93,
                                  'power', n, .171 if p % 4 == 0 else .128, -.55 if not j else .49)
            else:
                raise ValueError(f'Unknown backing {layer}')

    def melody(self, line, voices, i, guest=False):
        if not line:
            return
        for pos, dur, n, slide, accent in events(line.split('|')[i], self.song.shift):
            for j, sound in enumerate(voices.split()):
                pan = .39 if guest else -.064 if not j else .22
                pitch = n
                if sound.endswith('-'):
                    pitch -= 12
                elif sound.endswith('+'):
                    pitch += 12
                elif sound.endswith('~'):
                    # A parallel lower third within the natural major scale.
                    pitch -= 4 if (n - self.song.shift) % 12 in (4, 9, 11) else 3
                sound = sound.rstrip('+-~')
                amp = .248 if guest else .453 if not j else .185
                if sound == 'reed' and self.index == 16:
                    amp *= .72
                amp *= 1.09 if accent == '!' else 1 if dur >= 3 else .92
                amp *= self.rng.uniform(.95, 1.04)
                gate = dur * (.49 if accent == '*' else .873 if dur <= 2 else .941)
                self.note(pos + .026 * j, gate, sound, pitch, amp, pan, 'lead', slide)

    def render(self):
        parts = self.song.parts
        for part_no, part in enumerate(parts):
            chords = part.changes.split()
            next_chord = parts[(part_no + 1) % len(parts)].changes.split()[0].split(':')[0]
            groove = GROOVES[part.groove]
            for i, change in enumerate(chords):
                self.drums(groove, i, i + 1 == len(chords))
                syms = change.split(':')
                following = chords[i + 1].split(':')[0] if i + 1 < len(chords) else next_chord
                span = 16 // len(syms)
                for j, sym in enumerate(syms):
                    start = j * span
                    root, notes = harmony(sym, self.song.shift)
                    dest = harmony((syms + [following])[j + 1], self.song.shift)[0]
                    self.bass(groove, i, start, span, sym, root, dest)
                    self.backing(part.band.split(), i, start, span, root, notes)
                self.melody(part.line, part.solo, i)
                self.melody(part.answer, part.guest, i, True)
                self.bar += 1
        assert self.bar == self.song.bars
        return self.master()

    def master(self):
        lead, band, pad, drums, bass = (self.buffers[k] for k in ('lead', 'band', 'pad', 'drums', 'bass'))
        # Keep the bass dry. Filtered, independent reflection patterns on each
        # channel preserve the lead's centre while making room for the ensemble.
        wet = np.zeros_like(lead)
        t = time(1.31)
        for side in range(2):
            ir = filt(self.rng.normal(size=len(t)), (298, 6580), 'band') * np.exp(-t / .256)
            ir[:round(.021 * RATE)] = 0
            ir /= np.sqrt(np.sum(ir ** 2))
            send = .213 * lead[:, side] + .144 * band[:, side] + .108 * pad[:, side] + .067 * drums[:, side]
            tail = signal.fftconvolve(send, ir.astype(np.float32))
            wet[:, side] += tail[:self.n]
            wet[:len(tail) - self.n, side] += tail[self.n:]
        echoes = filt(lead, (362, 4610), 'band')
        for pos, amp in ((3, .156), (6, .091)):
            wet += np.roll(echoes[:, ::-1], round(pos * self.unit * RATE), axis=0) * amp
        pulse = self.duck[:, None]
        mix = drums + filt(bass, 4410) * (1 - .47 * pulse) + wet
        mix += filt(band, 137, 'high') * (1 - .17 * pulse) + filt(pad, 184, 'high') * (1 - .28 * pulse)
        mix += filt(lead, 112, 'high')
        mix = filt(filt(mix, 38, 'high'), 13050)
        target = (.163 if self.index in (8, 9, 10, 11, 12, 13, 15)
                  else .123 if self.index in (14, 16, 17) else .149)
        mix = .797 * np.tanh(mix * (target * 1.37 / np.sqrt(np.mean(mix ** 2))))
        if self.index == 17:
            # Let the final piano chord resolve fully when played as an album.
            n = round(2.16 * RATE)
            mix[-n:] *= np.cos(np.linspace(0, np.pi / 2, n))[:, None] ** 2
        # Move the splice slightly before the downbeat. The silent guard
        # catches LAME's pre-echo without blunting the first kick drum.
        mix = np.roll(mix, 256, axis=0)
        mix[:256] = 0
        mix[256:320] *= np.linspace(0., 1., 64)[:, None]
        mix[-512:-128] *= np.linspace(1., 0., 384)[:, None]
        mix[-128:] = 0
        return mix.astype('<f4')
