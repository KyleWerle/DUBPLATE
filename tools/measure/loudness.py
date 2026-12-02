"""Print each WAV's loudness and how much it moves.

    py -3.11 tools/measure/loudness.py build/demos/*.wav

RMS and peak are in dBFS over the whole file. MOVE is the spread of 400 ms RMS windows (90th minus 10th percentile,
in dB): a flat wall of sound reads near 0, a piece that breathes reads higher. The first 2 s are skipped (the fade in).
"""
import math
import sys
import wave

import numpy as np


def read(path):
    with wave.open(path) as w:
        frames = w.readframes(w.getnframes())
        rate, channels, width = w.getframerate(), w.getnchannels(), w.getsampwidth()
    dtype = {2: np.int16, 4: np.int32}[width]
    x = np.frombuffer(frames, dtype=dtype).astype(np.float64) / float(np.iinfo(dtype).max)
    return x.reshape(-1, channels).mean(axis=1), rate


def db(v):
    return 20.0 * math.log10(max(v, 1e-9))


def main():
    print(f"{'file':28} {'RMS':>7} {'peak':>7} {'MOVE':>6}")
    for path in sys.argv[1:]:
        x, rate = read(path)
        x = x[2 * rate:]
        win = int(0.4 * rate)
        windows = [db(float(np.sqrt(np.mean(x[i:i + win] ** 2)))) for i in range(0, len(x) - win, win)]
        move = float(np.percentile(windows, 90) - np.percentile(windows, 10))
        rms = db(float(np.sqrt(np.mean(x ** 2))))
        peak = db(float(np.max(np.abs(x))))
        print(f"{path.replace(chr(92), '/').split('/')[-1]:28} {rms:7.1f} {peak:7.1f} {move:6.1f}")


if __name__ == "__main__":
    main()
