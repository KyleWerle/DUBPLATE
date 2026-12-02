"""The bass level with a sound swapped in against the piece's own (tests/dark/render_swap.mjs): LUFS and RMS of each render.

    py -3.11 tools/measure/swap_level.py HOME.wav SWAPPED.wav ...
"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
from mix_levels import integrated, k_weight, read  # noqa: E402


def level(path):
    x, rate = read(path)
    return integrated(k_weight(x, rate), rate), 10.0 * np.log10(np.mean(x ** 2) + 1e-20)


def main():
    hl, hr = level(sys.argv[1])
    print(f"{os.path.basename(sys.argv[1]):20} {hl:6.1f} LUFS {hr:6.1f} RMS")
    for path in sys.argv[2:]:
        sl, sr = level(path)
        print(f"{os.path.basename(path):20} {sl:6.1f} LUFS {sr:6.1f} RMS   {sl - hl:+5.1f} LUFS {sr - hr:+5.1f} RMS")


if __name__ == "__main__":
    main()
