#!/usr/bin/env python3
"""Levels of the game's sound recordings (XBE_AUDIO_WAV), 2 or 6 channels, numpy.

    wavchannels.py a.wav                 each channel: RMS and peak dBFS, seconds with sound (above -60 dBFS RMS),
                                         clipped samples; 6 channels: also each channel's level against the front pair
    wavchannels.py a.wav b.wav [c.wav]   two (or more) stereo recordings compared: the whole mix's RMS, per second RMS
                                         percentiles and octave band levels, side by side
--from S / --to S limit the seconds looked at.
"""
import argparse
import wave

import numpy as np

NAMES6 = ["FL", "FR", "C", "LFE", "BL", "BR"]


def load(path, t0, t1):
    w = wave.open(path, "rb")
    ch, rate, n = w.getnchannels(), w.getframerate(), w.getnframes()
    x = np.frombuffer(w.readframes(n), dtype="<i2").astype(np.float64).reshape(-1, ch) / 32768.0
    a = int(t0 * rate)
    b = len(x) if t1 is None else min(len(x), int(t1 * rate))
    return x[a:b], rate


def db(e):
    return 10 * np.log10(e) if e > 0 else -999.0


def one(path, t0, t1):
    x, rate = load(path, t0, t1)
    ch = x.shape[1]
    names = NAMES6 if ch == 6 else ["L", "R"][:ch]
    print(f"{path}: {ch} channels, {len(x) / rate:.1f} s")
    secs = len(x) // rate
    front = float(np.mean(x[:, :2] ** 2))
    for c in range(ch):
        v = x[:, c]
        e = float(np.mean(v * v))
        per = [float(np.mean(v[s * rate:(s + 1) * rate] ** 2)) for s in range(secs)]
        active = sum(1 for p in per if p > 1e-6)
        clip = int(np.sum(np.abs(v) >= 32767 / 32768))
        rel = f", {db(e) - db(front):+6.1f} dB against the front pair" if ch == 6 else ""
        print(f"  {names[c]:>3}: rms {db(e):6.1f} dBFS, peak {db(float(np.max(v * v))):6.1f}, sound in {active}/{secs} s, "
              f"{clip} clipped{rel}")


def bands(v, rate):
    spec = np.abs(np.fft.rfft(v * np.hanning(len(v)))) ** 2
    f = np.fft.rfftfreq(len(v), 1 / rate)
    out = []
    lo = 31.25
    while lo < 16000:
        hi = lo * 2
        out.append(float(spec[(f >= lo) & (f < hi)].sum()))
        lo = hi
    return out


def compare(paths, t0, t1):
    rows = []
    for p in paths:
        x, rate = load(p, t0, t1)
        m = x.mean(axis=1)
        secs = len(m) // rate
        per = np.array([db(float(np.mean(m[s * rate:(s + 1) * rate] ** 2))) for s in range(secs)])
        per = per[per > -200]
        # octave bands over 8 s pieces, averaged
        n = 8 * rate
        acc = None
        for s in range(0, len(m) - n, n):
            b = bands(m[s:s + n], rate)
            acc = b if acc is None else [a + c for a, c in zip(acc, b)]
        rows.append((p, len(x) / rate, db(float(np.mean(x * x))), np.percentile(per, [10, 50, 90]) if len(per) else [0, 0, 0], acc))
    for p, length, rms, pc, _ in rows:
        print(f"{p}: {length:.1f} s, rms {rms:6.2f} dBFS, per second p10/p50/p90 {pc[0]:6.2f} {pc[1]:6.2f} {pc[2]:6.2f}")
    print("octave bands (dB against the first file's total):")
    ref = sum(rows[0][4])
    lo = 31.25
    for k in range(len(rows[0][4])):
        print(f"  {lo:7.0f} Hz: " + "  ".join(f"{db(r[4][k] / ref):7.2f}" for r in rows))
        lo *= 2


ap = argparse.ArgumentParser()
ap.add_argument("files", nargs="+")
ap.add_argument("--from", dest="t0", type=float, default=0)
ap.add_argument("--to", dest="t1", type=float, default=None)
a = ap.parse_args()
if len(a.files) == 1:
    one(a.files[0], a.t0, a.t1)
else:
    compare(a.files, a.t0, a.t1)
