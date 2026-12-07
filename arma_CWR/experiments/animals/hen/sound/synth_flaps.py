"""A wing-flap burst for the hen's bolt, made from nothing (filtered noise), 48 kHz mono 24-bit WAV.

    python synth_flaps.py <out.wav> [--flaps 7] [--rate 5.7] [--seed 3]

Each flap is a short band-passed noise burst (the downstroke whoosh, 70 ms, with a soft feather rattle on top),
spaced at the run clip's flap rate (5.7 per second, one per stride), loudest first and tapering as the hen gets
away; little claw ticks at the stride rate under it. Agents cannot hear: the owner must listen before use.
"""
import argparse
import wave

import numpy as np

SR = 48000


def bandpass(x, lo, hi):
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / SR)
    w = np.clip((f - lo * 0.7) / (lo * 0.3), 0, 1) * np.clip((hi * 1.4 - f) / (hi * 0.4), 0, 1)
    return np.fft.irfft(X * w, len(x))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('--flaps', type=int, default=7)
    ap.add_argument('--rate', type=float, default=5.7)
    ap.add_argument('--seed', type=int, default=3)
    a = ap.parse_args()
    rng = np.random.default_rng(a.seed)
    dur = a.flaps / a.rate + 0.4
    out = np.zeros(int(SR * dur))
    for k in range(a.flaps):
        t0 = int(SR * (0.05 + k / a.rate + rng.uniform(-0.006, 0.006)))
        n = int(SR * 0.085)
        env = np.exp(-np.linspace(0, 1, n) * 5.0) * np.clip(np.linspace(0, 1, n) * 25, 0, 1)
        whoosh = bandpass(rng.standard_normal(n), 250, 2200) * env
        rattle = bandpass(rng.standard_normal(n), 2500, 9000) * env * (rng.random(n) < 0.08) * 3.0
        g = 0.9 * (0.82 ** k)
        out[t0:t0 + n] += g * (whoosh + 0.35 * rattle)
        # claw ticks on the road, two per flap
        for j in (0.25, 0.75):
            tt = t0 + int(SR * j / a.rate)
            m = int(SR * 0.006)
            tick = bandpass(rng.standard_normal(m), 3000, 12000) * np.exp(-np.linspace(0, 8, m))
            out[tt:tt + m] += 0.25 * g * tick
    out = out / (np.max(np.abs(out)) + 1e-9) * 0.7
    pcm = (out * (2 ** 23 - 1)).astype(np.int32)
    b = bytearray()
    for v in pcm:
        b += int(v).to_bytes(4, 'little', signed=True)[:3]
    with wave.open(a.out, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(3)
        w.setframerate(SR)
        w.writeframes(bytes(b))
    print('wrote', a.out, '%.2f s' % dur)


if __name__ == '__main__':
    main()
