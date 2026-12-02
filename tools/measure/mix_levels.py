"""Measure each piece's loudness and the balance of its parts, for the mastering targets.

    py -3.11 tools/measure/mix_levels.py OUTDIR
    py -3.11 tools/measure/mix_levels.py --refs FILE ...     (reference tracks: LUFS, peak, PLR, LRA and the low bands only)

OUTDIR holds the renders of tools/measure/mix_levels.sh: mix/ (the whole piece) and one folder per soloed part (kick/, snare/,
bass/), the same pieces in each, matched by sort order. Per piece, and the median per style:
  LUFS    integrated loudness of the mix (ITU-R BS.1770: K-weighted, gated)
  peak    the mix's sample peak, dBFS
  PLR     peak to loudness, dB: how much room the transients have (club masters near 8, open dynamic mixes 11 to 14)
  LRA     the spread of 3 s loudness, 10th to 95th percentile, dB: how much the piece moves
  kick, snare, bass
          each part alone, LUFS against the mix's LUFS (0: as loud as everything together)
  sub     the bass's share of the mix's energy under 100 Hz, percent
  30-80, 80-150
          the mix's energy in each band against its whole energy, dB: the sub and the low body
The first 2 s are skipped (the fade in).
"""
import glob
import math
import os
import sys
import wave

import numpy as np
from scipy.signal import lfilter

PARTS = ("kick", "snare", "bass")
STYLES = ("HEAVY", "MINIMAL", "GHOST", "FOOTWORK", "BATTLE", "DRILL", "ATMOS", "GRIME", "DAYBREAK", "ROOTS")


def read(path):
    if not path.lower().endswith(".wav"):
        import soundfile
        x, rate = soundfile.read(path, always_2d=True)
        return x[2 * rate:], rate
    with wave.open(path) as w:
        frames = w.readframes(w.getnframes())
        rate, channels, width = w.getframerate(), w.getnchannels(), w.getsampwidth()
    dtype = {2: np.int16, 4: np.int32}[width]
    x = np.frombuffer(frames, dtype=dtype).astype(np.float64) / float(np.iinfo(dtype).max)
    return x.reshape(-1, channels)[2 * rate:], rate


def biquad_shelf(rate, gain_db=4.0, q=1.0 / math.sqrt(2.0), fc=1500.0):
    a_ = 10.0 ** (gain_db / 40.0)
    w0 = 2.0 * math.pi * fc / rate
    alpha = math.sin(w0) / (2.0 * q)
    c, s = math.cos(w0), 2.0 * math.sqrt(a_) * alpha
    b = [a_ * ((a_ + 1) + (a_ - 1) * c + s), -2 * a_ * ((a_ - 1) + (a_ + 1) * c), a_ * ((a_ + 1) + (a_ - 1) * c - s)]
    a = [(a_ + 1) - (a_ - 1) * c + s, 2 * ((a_ - 1) - (a_ + 1) * c), (a_ + 1) - (a_ - 1) * c - s]
    return b, a


def biquad_highpass(rate, q=0.5, fc=38.0):
    w0 = 2.0 * math.pi * fc / rate
    alpha = math.sin(w0) / (2.0 * q)
    c = math.cos(w0)
    return [(1 + c) / 2, -(1 + c), (1 + c) / 2], [1 + alpha, -2 * c, 1 - alpha]


def k_weight(x, rate):
    for b, a in (biquad_shelf(rate), biquad_highpass(rate)):
        x = lfilter(b, a, x, axis=0)
    return x


def block_loudness(xk, rate, seconds, hop):
    n, h = int(seconds * rate), int(hop * rate)
    if len(xk) < n:
        return np.array([])
    starts = range(0, len(xk) - n + 1, h)
    ms = np.array([np.mean(xk[s:s + n] ** 2, axis=0).sum() for s in starts])
    return -0.691 + 10.0 * np.log10(np.maximum(ms, 1e-12))


def integrated(xk, rate):
    lk = block_loudness(xk, rate, 0.4, 0.1)
    lk = lk[lk > -70.0]
    if not len(lk):
        return -70.0
    gate = -0.691 + 10.0 * math.log10(np.mean(10.0 ** ((lk + 0.691) / 10.0))) - 10.0
    lk = lk[lk > gate]
    return -0.691 + 10.0 * math.log10(np.mean(10.0 ** ((lk + 0.691) / 10.0)))


def loudness_range(xk, rate):
    st = block_loudness(xk, rate, 3.0, 1.0)
    st = st[st > -70.0]
    if len(st) < 2:
        return 0.0
    gate = -0.691 + 10.0 * math.log10(np.mean(10.0 ** ((st + 0.691) / 10.0))) - 20.0
    st = st[st > gate]
    return float(np.percentile(st, 95) - np.percentile(st, 10))


def low_energy(x, rate, fc=100.0):
    spec = np.fft.rfft(x.mean(axis=1))
    freqs = np.fft.rfftfreq(len(x), 1.0 / rate)
    return float(np.sum(np.abs(spec[freqs < fc]) ** 2))


def bands(x, rate):
    power = np.abs(np.fft.rfft(x.mean(axis=1))) ** 2
    freqs = np.fft.rfftfreq(len(x), 1.0 / rate)
    total = max(float(power.sum()), 1e-12)
    return {name: 10.0 * math.log10(max(float(power[(freqs >= lo) & (freqs < hi)].sum()), 1e-12) / total)
            for name, lo, hi in (("30-80", 30.0, 80.0), ("80-150", 80.0, 150.0))}


def mix_row(path):
    x, rate = read(path)
    xk = k_weight(x, rate)
    lufs = integrated(xk, rate)
    row = {
        "name": os.path.basename(path).rsplit(".", 1)[0],
        "LUFS": lufs,
        "peak": 20.0 * math.log10(max(float(np.max(np.abs(x))), 1e-9)),
        "LRA": loudness_range(xk, rate),
    }
    row["PLR"] = row["peak"] - lufs
    row.update(bands(x, rate))
    return row, x, rate


def measure(out):
    mixes = sorted(glob.glob(os.path.join(out, "mix", "*.wav")))
    solos = {p: sorted(glob.glob(os.path.join(out, p, "*.wav"))) for p in PARTS}
    rows = []
    for k, path in enumerate(mixes):
        row, x, rate = mix_row(path)
        lufs = row["LUFS"]
        mix_low = low_energy(x, rate)
        for p in PARTS:
            if k < len(solos[p]):
                y, _ = read(solos[p][k])
                row[p] = integrated(k_weight(y, rate), rate) - lufs
                if p == "bass":
                    row["sub"] = 100.0 * low_energy(y, rate) / max(mix_low, 1e-12)
        rows.append(row)
    return rows


COLS = ("LUFS", "peak", "PLR", "LRA") + PARTS + ("sub", "30-80", "80-150")


def line(name, row):
    return f"{name:34}" + "".join(f"{row.get(c, float('nan')):8.1f}" for c in COLS)


def main():
    if sys.argv[1] == "--refs":
        print(f"{'piece':34}" + "".join(f"{c:>8}" for c in COLS))
        for path in sys.argv[2:]:
            row = mix_row(path)[0]
            print(line(row["name"][:34], row))
        return
    rows = measure(sys.argv[1])
    print(f"{'piece':34}" + "".join(f"{c:>8}" for c in COLS))
    for r in rows:
        print(line(r["name"], r))
    print()
    for g, style in enumerate(STYLES):
        mine = [r for r in rows if r["name"].startswith(f"{g:02d}_")]
        if mine:
            print(line(f"{style} median ({len(mine)})", {c: float(np.median([r[c] for r in mine if c in r] or [float('nan')])) for c in COLS}))


if __name__ == "__main__":
    main()
