"""Bake and check the four resident Chroma Impact combat effects. Stdlib only."""

from __future__ import annotations

import argparse
import io
import math
import random
import struct
import wave
from pathlib import Path

RATE = 22050
OUT = Path(__file__).resolve().parents[1] / "res" / "audio"
TAU = math.tau


def samples(ms):
    return round(RATE * ms / 1000)


def db(value):
    return 20 * math.log10(max(value, 1e-10))


class Sound:
    """All layer times in milliseconds. Each sound owns a repeatable noise stream."""

    def __init__(self, length, seed):
        self.mix = [0.] * samples(length)
        self.rng = random.Random(seed)

    def layer(self, delay, attack, decay, level, source):
        start = samples(delay)
        for i in range(start, min(len(self.mix), start + samples(attack + decay * 8))):
            t = (i - start) * 1000 / RATE
            env = min(1., t / attack) * math.exp(-max(0., t - attack) / decay)
            self.mix[i] += level * env * source(t)

    def pitch(self, delay, decay, level, hi, lo, sweep, attack=.55, grit=.2):
        # Integral of an exponential pitch fall, with odd and even harmonics
        # for audibility on the small driver even if the body drops below 100 Hz.
        def source(t):
            p = TAU * .001 * (lo*t + (hi-lo)*sweep*(1 - math.exp(-t/sweep)))
            return math.sin(p) + grit*(math.sin(2*p) + .65*math.sin(3*p))
        self.layer(delay, attack, decay, level, source)

    def air(self, delay, attack, decay, level, low, high, end=1.):
        # Difference of two low passes. Sweep both corners for a moving air edge.
        slow = fast = 0.
        def source(t):
            nonlocal slow, fast
            x = self.rng.uniform(-1, 1)
            k = -TAU / RATE * (end + (1-end)*math.exp(-t/(attack+decay)))
            slow += (x-slow) * (1-math.exp(k*low))
            fast += (x-fast) * (1-math.exp(k*high))
            return fast - slow
        self.layer(delay, attack, decay, level, source)

    def pcm(self, peak):
        # Soft saturation, subsonic/DC removal, then a click-free tail.
        bass = 0.
        result = []
        for i, sample in enumerate(self.mix):
            sig = math.tanh(sample)
            bass += .019 * (sig - bass)
            fade = min(1., (len(self.mix)-1-i)/samples(13))
            result.append((sig-bass)*fade)
        gain = 32767 * 10**(peak/20) / max(map(abs, result))
        return [round(v*gain) for v in result]


def strike():
    s = Sound(173, 2601)
    # Glove snap, palm resonance and three brittle, off-grid crackles.
    s.air(0, .25, 8, 1.95, 1350, 8100)
    s.pitch(0, 29, .98, 490, 126, 8, grit=.37)
    s.pitch(3, 17, .42, 948, 302, 5)
    s.air(3, 1, 24, 1.24, 360, 2800, .47)
    for delay, vol in ((6, .92), (13, .70), (23, .43)):
        s.air(delay, .24, 4, vol, 1100, 6500)
    s.air(19, 3, 32, .63, 140, 1120)
    return s.pcm(-3.1)


def crush():
    s = Sound(385, 2602)
    # Main impact. The delayed, lower "floor" hit occupies the freeze frames.
    s.air(0, .25, 13, 2.1, 1150, 8800)
    s.pitch(0, 46, 1.23, 381, 103, 10, grit=.46)
    s.pitch(1, 30, .72, 1120, 247, 9)
    s.air(3, 1.3, 47, 1.8, 210, 2700, .55)
    s.pitch(42, 62, .84, 205, 81, 12, attack=1.5, grit=.38)
    s.air(41, 1.2, 20, 1.02, 380, 5400)
    for j in range(10):
        s.air(54+10*j+s.rng.uniform(0, 9), .6, 8, .58*.86**j, 670, 4800)
    s.air(24, 13, 75, .98, 110, 1200, .38)
    return s.pcm(-2.3)


def rush():
    s = Sound(218, 2603)
    # A quick inhalation followed by an outward, fluttering ribbon of noise.
    s.air(0, 23, 15, 1.1, 280, 1260, 4.3)
    s.air(14, 14, 39, .92, 1300, 7200, .10)
    s.air(21, 22, 47, 1.22, 410, 2350, .16)
    s.pitch(12, 28, .16, 680, 151, 21, attack=18)
    s.air(56, 6, 29, .53, 730, 3900, .20)
    return s.pcm(-4.4)


def shatter():
    s = Sound(512, 2604)
    # Metallic contact, a bright open fifth and scattered inharmonic fragments.
    s.air(0, .22, 12, 1.8, 1750, 9000)
    s.pitch(0, 28, .82, 1230, 252, 4)
    for hz, level, decay in ((985, .37, 54), (1480, .30, 77), (2469, .20, 92),
                             (3221, .12, 65), (5057, .11, 34)):
        s.pitch(.5, decay, level, hz*1.013, hz, 5, grit=.04)
    s.air(5, 6, 65, .80, 1020, 5800, .33)
    for j in range(13):
        delay = 12 + j**1.42*7 + s.rng.uniform(0, 9)
        hz = s.rng.uniform(1700, 5650)
        s.pitch(delay, 16+j*.8, .19*.925**j, hz, hz*.89, 19, grit=0)
        s.air(delay, .22, 5, .32*.9**j, 1870, 8700)
    return s.pcm(-3.0)


def encode(pcm):
    buf = io.BytesIO()
    with wave.open(buf, "wb") as f:
        f.setparams((1, 2, RATE, 0, "NONE", "not compressed"))
        f.writeframes(struct.pack(f"<{len(pcm)}h", *pcm))
    return buf.getvalue()


def verify(path, expected):
    raw = path.read_bytes()
    if raw != expected or len(raw) >= 65536:
        raise ValueError(f"Stale or oversized clip: {path}")
    with wave.open(io.BytesIO(raw), "rb") as f:
        assert f.getparams()[:3] == (1, 2, RATE) and f.getcomptype() == "NONE"
        n = f.getnframes()
        pcm = struct.unpack(f"<{n}h", f.readframes(n))
    peak = max(map(abs, pcm)) / 32768
    rms = math.sqrt(sum(x*x for x in pcm)/n)/32768
    assert pcm[0] == pcm[-1] == 0 and .5 < peak < .85 and .03 < rms < .32
    assert abs(sum(pcm)/n) < 8
    print(f"{path.name:13} {1000*n/RATE:3.0f} ms  {len(raw):5} B  "
          f"peak {db(peak):5.1f} dBFS  RMS {db(rms):5.1f} dBFS")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="validate without writing")
    args = parser.parse_args()
    for generator in (strike, crush, rush, shatter):
        path = OUT / (generator.__name__ + ".wav")
        raw = encode(generator())
        if not args.check:
            OUT.mkdir(parents=True, exist_ok=True)
            path.write_bytes(raw)
        verify(path, raw)


if __name__ == "__main__":
    main()
