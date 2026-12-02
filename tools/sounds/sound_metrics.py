"""How bright and how noisy each sound is, from audition WAVs (tests/dark/render_sounds.mjs).

    py -3.11 tools/sounds/sound_metrics.py build/sounds/pluck/*.wav

For each WAV, over the frames where the sound plays (within 30 dB of its loudest):
  centroid  the spectral centroid, Hz: how bright it sounds;
  >4k       the share of the energy above 4 kHz, percent: the fizz and the click;
  flat      the spectral flatness of 150 Hz .. 10 kHz, percent: 0 is pure tones, 100 white noise;
  between   the share of the energy away from the strongest peaks' harmonic series, percent: the clang of FM sidebands
            that are not harmonics, and noise;
  level     the RMS while it plays, dBFS.
Sorted harshest first (by >4k plus between).
"""
import sys
import wave

import numpy as np

SR = 44100
N = 4096


def load(path):
    with wave.open(path, "rb") as w:
        x = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).astype(np.float32) / 32768.0
        return x.reshape(-1, w.getnchannels()).mean(axis=1)


def harmonic_share(mag, freqs):
    """The share of the energy within a quarter-semitone of the harmonics of the frame's strongest low peak."""
    band = (freqs > 40) & (freqs < 2000)
    f0 = freqs[band][np.argmax(mag[band])]
    p = mag ** 2
    near = np.zeros_like(p, dtype=bool)
    for h in range(1, int(10000 / f0) + 1):
        fh = f0 * h
        near |= np.abs(freqs - fh) < fh * 0.0145 + 12.0
    return p[near].sum() / max(p.sum(), 1e-20)


def measure(path):
    x = load(path)
    win = np.hanning(N)
    freqs = np.fft.rfftfreq(N, 1.0 / SR)
    frames = []
    for s in range(0, len(x) - N, N // 2):
        seg = x[s:s + N]
        frames.append((float(np.sqrt(np.mean(seg ** 2))), np.abs(np.fft.rfft(seg * win))))
    loudest = max(r for r, _ in frames)
    if loudest < 1e-5:
        return None
    act = [(r, m) for r, m in frames if r > loudest * 0.0316]
    cen, hi, flat, between = [], [], [], []
    band = (freqs > 150) & (freqs < 10000)
    for r, m in act:
        p = m ** 2
        tot = p.sum() + 1e-20
        cen.append((freqs * p).sum() / tot)
        hi.append(p[freqs > 4000].sum() / tot)
        b = m[band] + 1e-12
        flat.append(np.exp(np.mean(np.log(b))) / np.mean(b))
        between.append(1.0 - harmonic_share(m, freqs))
    lvl = 20 * np.log10(np.sqrt(np.mean([r * r for r, _ in act])) + 1e-12)
    return np.median(cen), 100 * np.median(hi), 100 * np.median(flat), 100 * np.median(between), lvl


def main():
    rows = []
    for path in sys.argv[1:]:
        m = measure(path)
        name = path.replace("\\", "/").rsplit("/", 1)[-1].rsplit(".", 1)[0]
        if m is None:
            print(f"{name:28} silent")
            continue
        rows.append((name, *m))
    rows.sort(key=lambda r: -(r[2] + r[4]))
    print(f"{'sound':28} {'centroid':>8} {'>4k':>5} {'flat':>5} {'between':>7} {'level':>6}")
    for name, c, h, f, b, l in rows:
        print(f"{name:28} {c:8.0f} {h:5.1f} {f:5.1f} {b:7.1f} {l:6.1f}")


if __name__ == "__main__":
    main()
