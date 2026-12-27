"""Play charts transposed from C major / A minor. One cell = a sixteenth."""
from dataclasses import dataclass
import re


@dataclass(frozen=True)
class Section:
    changes: str
    line: str
    solo: str
    groove: str
    band: str
    answer: str = ''
    guest: str = ''


@dataclass(frozen=True)
class Song:
    name: str
    bpm: int
    shift: int
    swing: float
    parts: tuple[Section, ...]

    @property
    def bars(self):
        return sum(len(part.changes.split()) for part in self.parts)

    @property
    def seconds(self):
        return self.bars * 240 / self.bpm

    def validate(self):
        for part in self.parts:
            chords = part.changes.split()
            assert part.answer == '' or part.guest
            for change in chords:
                syms = change.split(':')
                assert 1 <= len(syms) <= 2
                for sym in syms:
                    harmony(sym, self.shift)
            for line in [part.line, part.answer]:
                if not line:
                    continue
                bars = line.split('|')
                if len(bars) != len(chords):
                    raise ValueError(f"{self.name} {part.changes} has {len(bars)} bars of melody")
                for bar in bars:
                    list(events(bar, self.shift))


# Entries are (bass MIDI, keyboard voicing), individually voiced to keep
# guide tones close across the chord changes in each line.
VOICES = {
    'C':     (36, (52, 55, 60, 64)), 'C6':    (36, (52, 55, 57, 62)),
    'C9':    (36, (52, 55, 58, 62)), 'CM':    (36, (52, 55, 59, 62)),
    'C/E':   (40, (52, 55, 60, 64)), 'C/G':   (31, (52, 55, 60, 64)),
    'C/B':   (35, (52, 55, 60, 64)), 'C#o':   (37, (52, 55, 58, 61)),
    'Dm':    (38, (53, 57, 60, 64)), 'Dm7':   (38, (53, 57, 60, 65)),
    'Dm/F':  (41, (50, 57, 60, 65)), 'D7':    (38, (54, 57, 60, 64)),
    'D/F#':  (30, (50, 57, 60, 64)), 'Ds':    (38, (55, 57, 60, 64)),
    'Eb':    (39, (51, 55, 58, 63)), 'EbM':   (39, (55, 58, 62, 65)),
    'Em':    (40, (52, 55, 59, 62)), 'Em/B':  (35, (52, 55, 59, 64)),
    'E7':    (40, (52, 56, 59, 62)), 'E/G#':  (32, (52, 56, 59, 62)),
    'Es':    (40, (52, 57, 59, 62)), 'F':     (41, (53, 57, 60, 65)),
    'FM':    (41, (53, 57, 60, 64)), 'F/A':   (33, (53, 57, 60, 65)),
    'F6':    (41, (50, 57, 60, 65)), 'Fm':    (41, (53, 56, 60, 62)),
    'Fo':    (30, (54, 57, 60, 64)), 'G':     (31, (55, 59, 62, 67)),
    'G/B':   (35, (50, 55, 59, 62)), 'G13':   (31, (53, 57, 59, 64)),
    'G7':    (31, (53, 55, 59, 62)), 'Gm':    (31, (53, 58, 62, 65)),
    'Gs':    (31, (53, 57, 60, 62)), 'G#o':   (32, (53, 56, 59, 62)),
    'Ab':    (32, (51, 56, 60, 63)), 'AbM':   (32, (55, 56, 60, 63)),
    'Am':    (33, (52, 57, 60, 64)), 'Am7':   (33, (52, 55, 60, 64)),
    'Am9':   (33, (52, 55, 59, 60)), 'Am/G':  (31, (52, 57, 60, 64)),
    'A7':    (33, (52, 55, 57, 61)), 'A/C#':  (37, (52, 55, 57, 61)),
    'Bb':    (34, (53, 58, 62, 65)), 'BbM':   (34, (53, 57, 58, 62)),
    'Bø':    (35, (53, 57, 59, 62)), 'B7':    (35, (51, 54, 57, 63)),
    'Bm':    (35, (54, 57, 59, 62)), 'Bm/D':  (38, (54, 57, 59, 62)),
}


def harmony(sym, shift):
    root, notes = VOICES[sym]
    bass = root + shift
    if bass < 29:
        bass += 12
    if bass > 44:
        bass -= 12
    return bass, tuple(n + shift for n in notes)


# Upper case is one octave up, "_" one octave down, "." a rest.
# A gate count defaults to 2. Prefix ~ scoops into the note, suffix * clips it.
TOKEN = re.compile(r'(~?)(_?)([a-gA-G.])([b#]?)(\d*)([*!]?)')


def events(bar, shift=0):
    pos = 0
    for tok in bar.split():
        m = TOKEN.fullmatch(tok)
        if not m:
            raise ValueError(f'Unknown note "{tok}" in {bar}')
        slide, low, name, acc, count, accent = m.groups()
        dur = int(count) if count else 2
        if dur <= 0 or pos + dur > 16:
            raise ValueError(f'{bar} overflows a 16-cell bar at "{tok}"')
        if name != '.':
            midi = 60 + (0, 2, 4, 5, 7, 9, 11)['cdefgab'.index(name.lower())]
            midi += shift + 12 * (name.isupper() - bool(low)) + {'#': 1, 'b': -1, '': 0}[acc]
            yield pos, dur, midi, bool(slide), accent
        pos += dur
