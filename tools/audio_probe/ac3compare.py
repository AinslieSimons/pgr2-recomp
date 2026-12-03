#!/usr/bin/env python3
"""Compare Apple's decode of test.ac3 (dec.wav, float) with ref.raw: delay, gain and SNR per channel (AC-3 order)."""
import sys, struct
import numpy as np
d = sys.argv[1]
ref = np.fromfile(d + '/ref.raw', dtype='<f4').reshape(-1, 6)
w = open(d + '/dec.wav', 'rb').read()
i = w.find(b'data')
dec = np.frombuffer(w[i + 8:i + 8 + struct.unpack_from('<I', w, i + 4)[0]], dtype='<f4').reshape(-1, 6)
names = ['L', 'C', 'R', 'Ls', 'Rs', 'LFE']
# the delay: best match of the summed channels
a, b = ref.sum(1), dec.sum(1)
best = max(range(0, 1024), key=lambda k: float(np.dot(a[:len(b) - k], b[k:len(b)])) if k < len(b) else -1e9)
for c in range(6):
    r = ref[2048:len(dec) - best - 2048, c]
    x = dec[2048 + best:len(dec) - 2048, c]
    n = min(len(r), len(x)); r, x = r[:n], x[:n]
    er = float(np.dot(r, r))
    g = float(np.dot(r, x)) / er if er > 0 else 0
    err = x - g * r
    snr = 10 * np.log10(er * g * g / max(float(np.dot(err, err)), 1e-20)) if er > 0 else float('nan')
    print(f"{names[c]:>3}: delay {best}, gain {g:+.4f}, snr {snr:6.1f} dB, rms in {np.sqrt(er/n):.4f} out {np.sqrt(np.dot(x,x)/n):.4f}")

if len(sys.argv) > 2:  # per frame: error against the input, dB below the input, worst channel
    n = min(len(ref), len(dec) - best) // 1536
    for f in range(1, n - 1):
        r = ref[f * 1536:(f + 1) * 1536]
        x = dec[f * 1536 + best:(f + 1) * 1536 + best]
        worst = 1e9
        for c in range(5):  # the full range channels (the LFE carries only its low band)
            er = float(np.dot(r[:, c], r[:, c])); ee = float(np.dot(x[:, c] - r[:, c], x[:, c] - r[:, c]))
            if er > 0: worst = min(worst, 10 * np.log10(er / max(ee, 1e-30)))
        print(f"frame {f}: level {10*np.log10(max(float(np.mean(r*r)),1e-30)):6.1f} dB, worst full range snr {worst:6.1f} dB")
