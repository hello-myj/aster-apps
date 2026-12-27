"""Build 20 self-contained Aster PCM effects and matching C offsets."""
from argparse import ArgumentParser
from io import BytesIO
from pathlib import Path
import wave

import numpy as np
from scipy import signal

ROOT = Path(__file__).resolve().parents[2]
BANK = ROOT / "res/snd/fx.bin"
HEADER = ROOT / "tools/music/fx.h"
PREVIEW = ROOT / "build/music/effects.wav"
RATE = 22050
TAU = np.pi * 2
# Symbol, envelope length in milliseconds, peak (linear).
CUES = (
    ("TAP", 98, .50), ("BACK", 130, .48), ("ERR", 180, .47),
    ("COIN", 254, .57), ("MAIL", 422, .57), ("REV", 380, .23),
    ("SKID", 322, .36), ("BOOST", 592, .51), ("CRASH", 401, .54),
    ("GO", 382, .57), ("COUNTIN", 166, .48), ("STAR", 330, .54),
    ("WIN", 1203, .62), ("LOSE", 780, .52), ("UNLOCK", 689, .54),
    ("JUMP", 326, .50), ("NEAR", 253, .40), ("TURN", 166, .40),
    ("STAMP", 193, .53), ("CHIME", 430, .50),
)


def unit(x):
    return x / np.max(abs(x))


def phase(f):
    return TAU / RATE * np.cumsum(f)


def envelope(t, end, attack=.0015, release=.010):
    return np.clip(t / attack, 0, 1) * np.clip((end - t) / release, 0, 1)


def effect(index):
    name, ms, peak = CUES[index]
    # Keep the next RIFF header 4-byte aligned without inter-file padding.
    n = round(ms * RATE / 2000) * 2
    t = np.arange(n) / RATE
    end = t[-1]
    rng = np.random.default_rng(4823 + index)

    def noise(lo, hi):
        sos = signal.butter(2, [lo, hi], btype='band', fs=RATE, output='sos')
        return unit(signal.sosfilt(sos, rng.normal(size=n)))

    def hit(start, hz, tau, amount):
        u = np.maximum(0, t - start)
        p = TAU * hz * (u + .002 * (1 - np.exp(-u / .005)))
        return (np.sin(p) + .4 * np.sin(p * 1.61)) * np.exp(-u / tau) * amount

    def bell(delay, note, tau=.090, level=1):
        u = np.maximum(0, t - delay)
        p = TAU * 440 * 2 ** ((note - 69) / 12) * u
        x = (np.sin(p) + .23 * np.sin(p * 2.003) + .16 * np.sin(p * 3.96) * np.exp(-u / .034))
        return x * level * np.minimum(1., u / .0025) * np.exp(-u / tau)

    def toot(delay, note, dur, level=1.):
        u = t - delay
        p = TAU * 440 * 2 ** ((note - 69) / 12) * (u - .001 * (1 - np.exp(-np.maximum(0, u) / .012)))
        x = .62 * np.sin(p) + .32 * np.sin(2 * p) + .2 * np.sin(3 * p) + .08 * np.sin(5 * p)
        return np.tanh(x * 1.3) * envelope(u, dur, .012, .032) * level

    if name == 'TAP':
        y = bell(0, 81, .021) + bell(.024, 86, .027, .68) + hit(0, 342, .008, .78)
    elif name == 'BACK':
        y = bell(0, 78, .029) + bell(.041, 74, .047) + hit(.038, 250, .016, .65)
    elif name == 'ERR':
        y = toot(0, 58, .077) + toot(.079, 53, .098) + toot(.068, 54, .089, .29)
    elif name == 'COIN':
        y = bell(0, 83, .043) + bell(.052, 88, .075, .82) + bell(.056, 100, .05, .22)
    elif name == 'MAIL':
        # A whisper of paper, then the three notes of the dispatch bell.
        rustle = noise(1100, 6200) * abs(noise(24, 82))
        y = 3 * rustle * envelope(t, .16, .018, .095)
        y += bell(.033, 74) + bell(.104, 78) + bell(.165, 81, .123)
    elif name == 'REV':
        # Two firings per revolution, with a little unevenness between cylinders.
        # Keep the low fundamental out of the speaker's high-excursion range.
        f = 102 + 1.74 * np.sin(17 * t) + noise(20, 40) * 3
        p = phase(f)
        exhaust = np.sin(p) + .40 * np.sin(1.5 * p) + .52 * np.sin(2 * p + .71)
        exhaust += .49 * np.sin(3 * p) + .3 * np.sin(4 * p) + .18 * np.sin(6 * p)
        y = .74 * np.tanh(exhaust) + noise(370, 1580) * (.47 + .25 * np.sin(p / 2))
        y += noise(1700, 3900) * .18 + .12 * np.sin(p * 5.6)
        y *= envelope(t, end, .006, .008)
    elif name == 'SKID':
        p = phase(917 + 79 * np.sin(24 * t) + 188 * noise(26, 84))
        y = noise(625, 3100) * .75 + noise(1300, 6800) * .37
        y += .29 * np.sin(p) + .15 * np.sin(p * 1.047) + .105 * np.sin(p * 1.627)
        y *= (.85 + .33 * noise(16, 97)) * envelope(t, end, .018, .067)
    elif name == 'BOOST':
        p = phase(74 + 206 * (1 - np.exp(-t / .155)))
        y = hit(0, 80, .10, 1.) + 1.8 * noise(220, 5100) * np.exp(-t / .21)
        y += 1.3 * noise(100, 900) * envelope(t, end, .095, .35)
        y += (.18 * np.sin(p * 4.032) + .4 * np.sin(1.98 * p) + .25 * np.sin(p)) * envelope(t, .54, .096, .28)
        y = np.tanh(1.3 * y) * envelope(t, end, .003, .173)
    elif name == 'CRASH':
        y = hit(0, 89, .084, 1.3) + noise(129, 2900) * np.exp(-t / .133) * 2.7
        rattle = noise(2250, 7100)
        for i, pos in enumerate((.003, .018, .063, .11, .145, .216, .306)):
            y += (.85 * hit(pos, 318 + i * 88, .042, 1.) + rattle * envelope(t - pos, .043, .0005, .039)) * .69 ** i
        y = np.tanh(1.6 * y) * envelope(t, end, .001, .113)
    elif name == 'GO':
        y = toot(0, 86, .236) + toot(.008, 74, .222, .65) + bell(.086, 93, .12, .56)
    elif name == 'COUNTIN':
        y = toot(0, 74, .125) + bell(.006, 81, .069, .37)
    elif name == 'STAR':
        y = sum(bell(.033 * i, note, .084) for i, note in enumerate((74, 81, 85, 88, 93)))
    elif name == 'WIN':
        y = np.zeros_like(t)
        for i, note in enumerate((69, 71, 74, 76, 78, 76, 74)):
            when = (0, .094, .192, .284, .47, .56, .693)[i]
            dur = (.089, .09, .177, .16, .082, .09, .47)[i]
            y += toot(when, note, dur) + toot(when + .007, note - 12, dur, .47)
            y += bell(when, note + 12, .097, .47)
        y += toot(.70, 69, .383, .42) + toot(.71, 66, .36, .31)
        for when in (0, .285, .69):
            y += hit(when, 89, .082, .9)
            y += noise(820, 7900) * envelope(t - when, .23, .001, .228)
    elif name == 'LOSE':
        y = toot(0, 71, .15) + toot(.16, 69, .155) + toot(.334, 64, .33)
        y += bell(.344, 59, .24, .5) + hit(.31, 129, .18, .48)
    elif name == 'UNLOCK':
        y = hit(0, 293, .021, .91) + hit(.054, 486, .016, .79)
        y += sum(bell(.081 + i * .054, n, .145) for i, n in enumerate((66, 69, 74, 76, 78, 81, 86)))
    elif name == 'JUMP':
        p = phase(396 + 659 * np.sin(np.pi * .71 * t / end))
        y = hit(0, 138, .049, .89) + (np.sin(p) + .22 * np.sin(p * 2)) * .46
        y += noise(360, 3970) * .77
        y *= envelope(t, end, .006, .22)
    elif name == 'NEAR':
        p = phase(355 + 119 * np.tanh(30 * (.12 - t)))
        y = 1.46 * noise(128, 1440) + .92 * noise(1100, 5550) + .34 * np.sin(p) + .15 * np.sin(p * 2)
        y *= np.exp(-((t - .102) / .068) ** 2)
    elif name == 'TURN':
        y = hit(0, 794, .011, .92) + hit(.096, 638, .018, .97)
        y += bell(.004, 83, .031, .47) + bell(.096, 81, .029, .31)
    elif name == 'STAMP':
        y = hit(.009, 108, .043, 1.9) + hit(.015, 399, .016, .43) + hit(.09, 491, .019, .51)
        y += 1.6 * noise(180, 3440) * np.exp(-t / .048)
        y = np.tanh(1.44 * y)
    elif name == 'CHIME':
        y = bell(0, 78, .155) + bell(.15, 74, .144) + bell(.148, 69, .121, .40)
    else:
        raise ValueError(name)
    y *= envelope(t, end, .001, .004 if name == "REV" else min(.043, end / 7))
    return np.round(unit(y) * peak * 32767).astype('<i2')


def wave_bytes(samples):
    output = BytesIO()
    with wave.open(output, 'wb') as wav:
        wav.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
        wav.writeframes(samples.tobytes())
    return output.getvalue()


def c_table(offsets):
    rows = ["// Generated with res/snd/fx.bin by tools/music/effects.py",
            "#pragma once", "", "enum {"]
    for row in range(0, len(CUES), 4):
        rows.append("    " + " ".join(f"FX_{name}," for name, *_ in CUES[row:row+4]))
    rows.extend(["    FX_COUNT", "};", f"#define FX_BYTES {offsets[-1]}u", "",
                 "// Byte offsets. Each slice includes a 44-byte PCM WAV header.",
                 "static const unsigned int fx_start[FX_COUNT + 1] = {"])
    for row in range(0, len(offsets), 5):
        rows.append("    " + " ".join(f"{o}u," for o in offsets[row:row+5]))
    rows.extend(["};", ""])
    return '\n'.join(rows)


def build():
    bank = bytearray()
    offsets = [0]
    for i in range(len(CUES)):
        bank.extend(wave_bytes(effect(i)))
        offsets.append(len(bank))
    BANK.parent.mkdir(parents=True, exist_ok=True)
    BANK.write_bytes(bank)
    HEADER.write_text(c_table(offsets), encoding='ascii', newline='\n')


def check(preview=False):
    bank = BANK.read_bytes()
    assert len(bank) <= 360 * 1024
    offsets, strips = [0], []
    for name, ms, peak in CUES:
        start = offsets[-1]
        size = 8 + int.from_bytes(bank[start+4:start+8], 'little')
        raw = bank[start:start+size]
        assert len(raw) == size and size % 4 == 0 and size <= 69632
        assert raw[:4] == b'RIFF' and raw[8:20] == b'WAVEfmt \x10\0\0\0' and raw[36:40] == b'data'
        with wave.open(BytesIO(raw), 'rb') as wav:
            assert wav.getparams()[:3] == (1, 2, RATE)
            n = wav.getnframes()
            assert n * 2 + 44 == size and abs(n - RATE * ms / 1000) <= 1
            pcm = np.frombuffer(wav.readframes(n), '<i2')
            assert len(pcm) == n and pcm[0] == pcm[-1] == 0
            y = pcm.astype(float) / 32767
            assert abs(np.max(abs(y)) - peak) <= .5 / 32767
            print(f"{name:8} {ms:4} ms  {size:5} B   peak {peak:.2f}  RMS {np.std(y):.3f}")
            if preview:
                strips.extend([pcm, np.zeros(RATE // 5, dtype='<i2')])
        offsets.append(start + size)
    assert len(bank) == offsets[-1] and HEADER.read_text('ascii') == c_table(offsets)
    print(f"{len(CUES)} effects, {len(bank):,} bytes")
    if preview:
        PREVIEW.parent.mkdir(exist_ok=True, parents=True)
        PREVIEW.write_bytes(wave_bytes(np.concatenate(strips)))


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='Validate existing bank and header only')
    parser.add_argument('--preview', action='store_true', help='Export build/music/effects.wav')
    opts = parser.parse_args()
    if not opts.check:
        build()
    check(opts.preview)
