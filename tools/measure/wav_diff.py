"""Where two renders part and what the difference is: the first sample that differs, the difference's level against the render's,
and its spectrum by octave (dB under the render's own level in each band).

    py -3.11 tools/measure/wav_diff.py A.wav B.wav [A2.wav B2.wav ...]
"""
import sys

import numpy as np
import soundfile as sf

OCTAVES = [(20, 125), (125, 500), (500, 2000), (2000, 4000), (4000, 8000), (8000, 16000), (16000, 22050)]


def db(x):
    return 20 * np.log10(max(float(x), 1e-12))


def band_rms(x, sr, lo, hi):
    spec = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / sr)
    return np.sqrt((np.abs(spec[(f >= lo) & (f < hi)]) ** 2).sum() / len(x) ** 2 * 2)


def compare(pa, pb):
    a, sr = sf.read(pa, always_2d=True)
    b, _ = sf.read(pb, always_2d=True)
    n = min(len(a), len(b))
    a, b = a[:n], b[:n]
    d = b - a
    where = np.nonzero(np.abs(d).max(1) > 0)[0]
    name = pa.replace("\\", "/").rsplit("/", 1)[-1]
    if not len(where):
        print(f"{name}: sample-identical")
        return
    rms_a, rms_d = np.sqrt((a ** 2).mean()), np.sqrt((d ** 2).mean())
    print(f"{name}: first difference at {where[0] / sr:.3f} s; the difference {db(rms_d) - db(rms_a):+.1f} dB against the render "
          f"(render {db(rms_a):.1f} dBFS, difference {db(rms_d):.1f} dBFS, its peak {db(np.abs(d).max()):.1f} dBFS)")
    am, dm = a.mean(1), d.mean(1)
    cols = []
    for lo, hi in OCTAVES:
        ra, rd = band_rms(am, sr, lo, hi), band_rms(dm, sr, lo, hi)
        cols.append(f"{lo}-{hi} Hz {db(rd):6.1f} ({db(rd) - db(ra):+5.1f})")
    print("    difference by band, dBFS (against the render's band): " + "; ".join(cols))


args = sys.argv[1:]
for i in range(0, len(args), 2):
    compare(args[i], args[i + 1])
