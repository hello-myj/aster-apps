#!/usr/bin/env python3
"""Procedural SFX synthesis for 《極彩夜行 CHROMA NIGHTWALK》.

Generates the 13 short sound effects used by the game (see src/platform_aster.c
k_cue_paths) directly into res/audio/.

Constraints enforced by this script:
  * PCM16, mono, 22050 Hz
  * duration <= 1.4 s  (=> file <= ~62 KiB, below the 64 KiB device limit)
  * peak normalised to -3 dBFS, never clipped
  * electronic / synth timbre (no bare sine "beep" tones)

Usage:  python tools/audio/synth_sfx.py
"""

from __future__ import annotations

import os
import sys
import wave

import numpy as np
from scipy import signal

SR = 22050
PEAK = 10.0 ** (-3.0 / 20.0)          # -3 dBFS
MAX_DURATION = 1.4

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
OUT_DIR = os.path.join(ROOT, "res", "audio")


# --------------------------------------------------------------------------
# building blocks
# --------------------------------------------------------------------------
def n_samples(duration: float) -> int:
    return max(1, int(round(duration * SR)))


def t_axis(n: int) -> np.ndarray:
    return np.arange(n, dtype=np.float64) / SR


def phase_of(freq) -> np.ndarray:
    """freq: scalar or per-sample array -> phase in cycles."""
    f = np.asarray(freq, dtype=np.float64)
    if f.ndim == 0:
        f = np.full(1, float(f))
    return np.cumsum(f) / SR


def osc(freq, kind: str = "saw", duty: float = 0.5, n: int | None = None) -> np.ndarray:
    """Band-limited-ish oscillator. `freq` may be a per-sample array."""
    ph = phase_of(freq)
    if n is not None:
        ph = ph[:n]
    if kind == "saw":
        return signal.sawtooth(ph, width=0.5)
    if kind == "square":
        return signal.square(ph, duty=duty)
    if kind == "tri":
        return signal.sawtooth(ph, width=0.5)          # Chamberlin-ish triangle
    if kind == "sin":
        return np.sin(2.0 * np.pi * ph)
    raise ValueError(kind)


def noise(n: int, seed: int = 0) -> np.ndarray:
    rng = np.random.default_rng(seed)
    return rng.standard_normal(n)


def exp_env(n: int, tau: float, delay: float = 0.0) -> np.ndarray:
    t = t_axis(n)
    e = np.zeros(n)
    idx = t >= delay
    e[idx] = np.exp(-(t[idx] - delay) / max(tau, 1e-6))
    return e


def adsr(n: int, a: float, d: float, s: float, r: float) -> np.ndarray:
    t = t_axis(n)
    total = n / SR
    out = np.zeros(n)
    na = int(a * SR)
    nd = int(d * SR)
    nr = int(r * SR)
    na = max(0, min(na, n))
    nd = max(0, min(nd, max(0, n - na)))
    nr = max(0, min(nr, max(0, n - na - nd)))
    ns = max(0, n - na - nd - nr)
    pos = 0
    if na:
        out[pos:pos + na] = np.linspace(0.0, 1.0, na, endpoint=False)
        pos += na
    if nd:
        out[pos:pos + nd] = np.linspace(1.0, s, nd, endpoint=False)
        pos += nd
    if ns:
        out[pos:pos + ns] = s
        pos += ns
    if nr:
        out[pos:pos + nr] = np.linspace(s, 0.0, nr)
    return out


def swell(n: int, rise: float = 0.5) -> np.ndarray:
    """Smooth up/down hump envelope, peak at `rise` fraction of the buffer."""
    x = np.linspace(0.0, 1.0, n)
    peak = max(1e-6, rise)
    out = np.where(x < peak, np.sin(np.pi * x / (2 * peak)), np.cos(np.pi * (x - peak) / (2 * (1 - peak))))
    return np.maximum(out, 0.0)


def _wn(cutoff) -> np.ndarray | float:
    """Normalised cutoff(s) for scipy; keeps scalars scalar (butter needs
    Wn[0] < Wn[1] for arrays)."""
    if np.isscalar(cutoff):
        return float(np.clip(cutoff, 20.0, SR * 0.45)) / (SR / 2.0)
    arr = np.asarray(cutoff, dtype=np.float64)
    if arr.size and np.allclose(arr, arr[0]):
        return float(np.clip(arr[0], 20.0, SR * 0.45)) / (SR / 2.0)
    return np.clip(arr, 20.0, SR * 0.45) / (SR / 2.0)


def lowpass(x: np.ndarray, cutoff, order: int = 4) -> np.ndarray:
    sos = signal.butter(order, _wn(cutoff), btype="low", output="sos")
    return signal.sosfilt(sos, x)


def highpass(x: np.ndarray, cutoff, order: int = 4) -> np.ndarray:
    sos = signal.butter(order, _wn(cutoff), btype="high", output="sos")
    return signal.sosfilt(sos, x)


def bandpass(x: np.ndarray, lo, hi, order: int = 3) -> np.ndarray:
    lo_a = np.asarray(lo, dtype=np.float64)
    hi_a = np.asarray(hi, dtype=np.float64)
    if lo_a.ndim == 0 and hi_a.ndim == 0:
        wn = [float(np.clip(lo_a, 20.0, SR * 0.44)) / (SR / 2.0),
              float(np.clip(hi_a, 40.0, SR * 0.46)) / (SR / 2.0)]
    else:
        lo_m = float(np.mean(lo_a))
        hi_m = float(np.mean(hi_a))
        wn = [float(np.clip(lo_m, 20.0, SR * 0.44)) / (SR / 2.0),
              float(np.clip(hi_m, 40.0, SR * 0.46)) / (SR / 2.0)]
    if wn[1] <= wn[0]:
        wn[1] = min(wn[0] * 1.5, 0.98)
    sos = signal.butter(order, wn, btype="bandpass", output="sos")
    return signal.sosfilt(sos, x)


def svf(x: np.ndarray, fc, q: float = 2.0, mode: str = "bp") -> np.ndarray:
    """Chamberlin state-variable filter with per-sample cutoff (for sweeps)."""
    fc = np.clip(np.asarray(fc, dtype=np.float64), 20.0, SR * 0.16)
    f = 2.0 * np.sin(np.pi * fc / SR)
    damp = 1.0 / max(q, 0.5)
    low = band = 0.0
    out = np.zeros(len(x))
    for i in range(len(x)):
        high = x[i] - low - damp * band
        band += f[i] * high
        low += f[i] * band
        if mode == "lp":
            out[i] = low
        elif mode == "hp":
            out[i] = high
        else:
            out[i] = band
    return out


def soft_clip(x: np.ndarray, drive: float = 1.4) -> np.ndarray:
    return np.tanh(x * drive) / np.tanh(drive)


def glide(f0: float, f1: float, n: int, curve: float = 1.0) -> np.ndarray:
    """Per-sample exponential frequency glide from f0 to f1."""
    x = np.linspace(0.0, 1.0, n) ** curve
    return f0 * (f1 / f0) ** x


def mix(*layers) -> np.ndarray:
    n = max(len(l) for l in layers)
    out = np.zeros(n)
    for l in layers:
        out[:len(l)] += l
    return out


# --------------------------------------------------------------------------
# the 13 cues
# --------------------------------------------------------------------------
def sfx_select() -> np.ndarray:
    """UI select / confirm: short bright crystalline blip."""
    n = n_samples(0.20)
    t = t_axis(n)
    f = 1180.0 * np.exp(-t / 0.030) + 760.0
    body = 0.65 * osc(f, "saw", n=n) + 0.35 * osc(f * 2.0, "sin", n=n)
    body = lowpass(body, 5200.0, 3)
    e = exp_env(n, 0.040)
    tick = highpass(noise(n, 11), 5200.0, 3) * exp_env(n, 0.004)
    return 0.85 * body * e + 0.30 * tick


def sfx_move() -> np.ndarray:
    """Footstep / move: very light, very short filtered scuff."""
    n = n_samples(0.13)
    t = t_axis(n)
    thud = osc(glide(165.0, 105.0, n), "sin", n=n) * exp_env(n, 0.028)
    scuff = bandpass(noise(n, 12), 700.0, 4200.0, 2) * exp_env(n, 0.016)
    return 0.45 * thud + 0.80 * scuff


def sfx_shoot() -> np.ndarray:
    """Weapon blaster: synth "pew" - fast downward saw sweep + air transient."""
    n = n_samples(0.24)
    t = t_axis(n)
    f = 320.0 + 1500.0 * np.exp(-t / 0.035)
    body = osc(f, "saw", n=n)
    body = lowpass(body, 4200.0, 3) * exp_env(n, 0.055)
    sub = osc(f * 0.5, "square", n=n) * exp_env(n, 0.030) * 0.35
    air = highpass(noise(n, 13), 3400.0, 3) * exp_env(n, 0.006) * 0.55
    return body + sub + air


def sfx_hit() -> np.ndarray:
    """Enemy hit: short punchy impact."""
    n = n_samples(0.18)
    t = t_axis(n)
    body = osc(glide(230.0, 70.0, n), "sin", n=n) * exp_env(n, 0.038)
    metal = (osc(1720.0, "sin", n=n) * 0.5 + osc(2590.0, "sin", n=n) * 0.3) * exp_env(n, 0.022)
    click = bandpass(noise(n, 14), 1500.0, 7000.0, 2) * exp_env(n, 0.009) * 0.8
    return 0.95 * body + 0.45 * metal + 0.75 * click


def sfx_break() -> np.ndarray:
    """Colour-shield shatter: glass shards + bright impact."""
    n = n_samples(0.75)
    rng = np.random.default_rng(101)
    out = np.zeros(n)
    ping = (osc(3480.0, "sin", n=n) * 0.6 + osc(5230.0, "sin", n=n) * 0.4) * exp_env(n, 0.018)
    out += 0.55 * ping
    out += 0.80 * bandpass(noise(n, 15), 2200.0, 8200.0, 3) * exp_env(n, 0.028)
    for _ in range(15):
        start = int((0.05 + rng.random() * 0.48) * SR)
        dur = int((0.018 + rng.random() * 0.05) * SR)
        if start + dur >= n:
            break
        seg = highpass(rng.standard_normal(dur), 3200.0, 3)
        seg = bandpass(seg, 3600.0, 9800.0, 3)
        seg = seg * exp_env(dur, 0.011)
        out[start:start + dur] += seg * (0.45 + rng.random() * 0.7)
    return out


def sfx_dash() -> np.ndarray:
    """Dash: air whoosh, band-passed noise sweeping upward."""
    n = n_samples(0.42)
    t = t_axis(n)
    fc = 380.0 * np.exp(t / 0.11)
    whoosh = svf(noise(n, 16), fc, q=1.8, mode="bp") * swell(n, 0.55)
    tone = osc(glide(500.0, 1700.0, n), "tri", n=n) * swell(n, 0.5) * 0.25
    return 1.0 * whoosh + tone


def sfx_pickup() -> np.ndarray:
    """Pickup: bright ascending two-tone (perfect fifth)."""
    n1 = n_samples(0.085)
    n2 = n_samples(0.20)
    a = osc(880.0 + 25.0 * np.sin(2 * np.pi * 6.0 * t_axis(n1)), "square", n=n1) * exp_env(n1, 0.035)
    b = osc(1320.0 + 30.0 * np.sin(2 * np.pi * 7.0 * t_axis(n2)), "square", n=n2) * exp_env(n2, 0.075)
    a = lowpass(a, 6000.0, 3) * 0.8
    b = lowpass(b, 7000.0, 3)
    return np.concatenate([a, b])


def sfx_error() -> np.ndarray:
    """Invalid action: dull, low, short."""
    n = n_samples(0.20)
    t = t_axis(n)
    body = osc(glide(160.0, 118.0, n), "square", n=n) * exp_env(n, 0.060)
    body = lowpass(body, 780.0, 3)
    rasp = bandpass(noise(n, 17), 200.0, 900.0, 2) * exp_env(n, 0.030) * 0.35
    return 0.95 * body + rasp


def sfx_door() -> np.ndarray:
    """Door: mechanical slide + latch clank."""
    n = n_samples(0.75)
    t = t_axis(n)
    slide_fc = 600.0 + 700.0 * (t / (n / SR))
    slide = svf(noise(n, 18), slide_fc, q=3.0, mode="bp") * swell(n, 0.45)
    rumble = osc(74.0, "tri", n=n) * (0.5 + 0.5 * swell(n, 0.5)) * 0.30
    out = 0.9 * slide + rumble
    # latch clank
    cl = int(0.60 * SR)
    cn = n - cl
    if cn > 0:
        clank = bandpass(noise(cn, 19), 1200.0, 5200.0, 3) * exp_env(cn, 0.012)
        ring = (osc(1880.0, "sin", n=cn) * 0.6 + osc(2760.0, "sin", n=cn) * 0.35) * exp_env(cn, 0.045)
        out[cl:] += 0.9 * clank + 0.5 * ring
    return out


def sfx_explode() -> np.ndarray:
    """Explosion: sub drop + filtered noise body."""
    n = n_samples(1.15)
    t = t_axis(n)
    body = svf(noise(n, 20), 150.0 + 2600.0 * np.exp(-t / 0.20), q=0.9, mode="lp")
    body = body * exp_env(n, 0.30)
    sub = osc(glide(110.0, 32.0, n, curve=0.7), "sin", n=n) * exp_env(n, 0.32) * 1.25
    crack = bandpass(noise(n, 21), 1400.0, 9000.0, 3) * exp_env(n, 0.010) * 0.55
    rumble = bandpass(noise(n, 22), 60.0, 320.0, 2) * exp_env(n, 0.45) * 0.9
    return soft_clip(0.85 * body + sub + crack + rumble, 1.3)


def sfx_skill() -> np.ndarray:
    """Skill release: rising resonant sweep with shimmer."""
    n = n_samples(0.85)
    t = t_axis(n)
    f = 190.0 * np.exp(t / 0.26)
    body = osc(f, "saw", n=n)
    body = svf(body, 500.0 + 5200.0 * (t / (n / SR)), q=4.5, mode="lp")
    e = adsr(n, 0.02, 0.10, 0.75, 0.18)
    shimmer = bandpass(noise(n, 23), 4000.0, 9500.0, 3) * exp_env(n, 0.22) * 0.30
    zap = osc(glide(700.0, 2600.0, n), "square", n=n) * exp_env(n, 0.30) * 0.25
    return body * e * 0.9 + shimmer + zap


def sfx_victory() -> np.ndarray:
    """Victory: short bright arpeggio melody (C5 - E5 - G5 - C6)."""
    notes = [(523.25, 0.20), (659.25, 0.20), (783.99, 0.20), (1046.50, 0.34)]
    segs = []
    for f, dur in notes:
        n = n_samples(dur)
        t = t_axis(n)
        vib = f * (1.0 + 0.004 * np.sin(2 * np.pi * 5.5 * t))
        tone = osc(vib, "square", n=n) * 0.45 + osc(vib, "sin", n=n) * 0.55
        tone = lowpass(tone, 7000.0, 3) * adsr(n, 0.008, 0.10, 0.55, 0.10)
        segs.append(tone)
    out = np.concatenate(segs)
    # final shimmer
    tail = int(0.12 * SR)
    if tail > 0:
        shimmer = (osc(1046.5, "sin", n=tail) + osc(1567.98, "sin", n=tail) * 0.5) * exp_env(tail, 0.055)
        out = np.concatenate([out, shimmer * 0.35])
    return out


def sfx_defeat() -> np.ndarray:
    """Defeat: short descending melody (G4 - E4 - C4 - A3)."""
    notes = [(392.00, 0.20), (329.63, 0.20), (261.63, 0.20), (220.00, 0.30)]
    segs = []
    for f, dur in notes:
        n = n_samples(dur)
        t = t_axis(n)
        tone = osc(f * (1.0 - 0.02 * t / max(dur, 1e-6)), "saw", n=n) * 0.55 + osc(f * 0.5, "sin", n=n) * 0.45
        tone = lowpass(tone, 1500.0, 3) * adsr(n, 0.012, 0.09, 0.50, 0.10)
        segs.append(tone)
    out = np.concatenate(segs)
    tail = int(0.14 * SR)
    if tail > 0:
        rumble = osc(110.0, "sin", n=tail) * exp_env(tail, 0.07) * 0.45
        out = np.concatenate([out, rumble])
    return out


CUES = {
    "sfx_select": sfx_select,
    "sfx_move": sfx_move,
    "sfx_shoot": sfx_shoot,
    "sfx_hit": sfx_hit,
    "sfx_break": sfx_break,
    "sfx_dash": sfx_dash,
    "sfx_pickup": sfx_pickup,
    "sfx_error": sfx_error,
    "sfx_door": sfx_door,
    "sfx_explode": sfx_explode,
    "sfx_skill": sfx_skill,
    "sfx_victory": sfx_victory,
    "sfx_defeat": sfx_defeat,
}


# --------------------------------------------------------------------------
# writer
# --------------------------------------------------------------------------
def write_wav(path: str, x: np.ndarray) -> tuple[float, int]:
    x = np.asarray(x, dtype=np.float64)
    x = np.nan_to_num(x, nan=0.0, posinf=0.0, neginf=0.0)

    # de-click: 3 ms fade-in, 15 ms fade-out
    fi = min(int(0.003 * SR), len(x) // 2)
    fo = min(int(0.015 * SR), len(x) // 2)
    if fi > 0:
        x[:fi] *= np.linspace(0.0, 1.0, fi)
    if fo > 0:
        x[-fo:] *= np.linspace(1.0, 0.0, fo)

    peak = float(np.max(np.abs(x))) if len(x) else 0.0
    if peak > 0.0:
        x = x * (PEAK / peak)
    x = np.clip(x, -1.0, 1.0)

    pcm = (x * 32767.0).round().astype(np.int16)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())
    return len(x) / SR, os.path.getsize(path)


def main() -> int:
    os.makedirs(OUT_DIR, exist_ok=True)
    limit = int(MAX_DURATION * SR) * 2 + 44
    ok = True
    print(f"{'file':<20}{'dur(s)':>9}{'bytes':>10}{'KiB':>9}{'peak_dBFS':>12}")
    for name, fn in CUES.items():
        path = os.path.join(OUT_DIR, f"{name}.wav")
        dur, size = write_wav(path, fn())
        with wave.open(path, "rb") as w:
            assert w.getnchannels() == 1 and w.getsampwidth() == 2 and w.getframerate() == SR
        flag = "" if size <= limit else "  <-- OVER LIMIT"
        if size > limit:
            ok = False
        print(f"{name + '.wav':<20}{dur:>9.3f}{size:>10}{size / 1024:>9.1f}{-3.0:>12}{flag}")
    print("OK" if ok else "FAILED: size limit exceeded")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
