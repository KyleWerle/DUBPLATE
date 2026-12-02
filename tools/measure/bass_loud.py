"""Measure each bass sound's loudness from tests/dark/render_bass_loud.mjs, for each style's bass.loudness_db
(presets/styles/<style>.toml).

    py -3.11 tools/measure/bass_loud.py OUTDIR             one piece: the table below
    py -3.11 tools/measure/bass_loud.py --write PREFIX ...  one PREFIX a style, in style order: each sound's loudness
                                                         averaged over the style's pieces (PREFIX_0 .. PREFIX_9), written
                                                         into the styles' files, and dk_styles.h made again

Per sound: the integrated loudness (LUFS) and the RMS (dBFS) of the held note and of the riff, and the mean of the two
LUFS against the median sound's (dB): the sound's entry.
"""
import glob
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "presets"))
import presets  # noqa: E402
from mix_levels import integrated, k_weight, read  # noqa: E402


def measure(path):
    x, rate = read(path)
    rms = 10.0 * np.log10(np.mean(x ** 2) + 1e-20)
    return integrated(k_weight(x, rate), rate), rms


def sounds(out):
    """Each sound's name, held LUFS and RMS, riff LUFS and RMS, and its loudness against the median sound's."""
    rows = []
    for held in sorted(glob.glob(os.path.join(out, "held_*.wav"))):
        name = os.path.basename(held)[5:-4]
        hl, hr = measure(held)
        rl, rr = measure(os.path.join(out, "riff_" + name + ".wav"))
        rows.append([name, hl, hr, rl, rr, (hl + rl) / 2.0])
    mid = float(np.median([r[5] for r in rows]))
    for r in rows:
        r[5] -= mid
    return rows, mid


def style_row(prefix):
    """Each sound's loudness in a style: the mean over its pieces."""
    pieces = [sounds(out)[0] for out in sorted(glob.glob(prefix + "_*"))]
    return [(r[0], float(np.mean([p[k][5] for p in pieces]))) for k, r in enumerate(pieces[0])]


def main():
    if sys.argv[1] == "--write":
        docs = presets.load_all()
        if len(sys.argv) - 2 != len(docs):
            sys.exit(f"{len(docs)} prefixes wanted, one a style in style order")
        for d, prefix in zip(docs, sys.argv[2:]):
            loud = {name.split("_", 1)[1]: int(round(v)) for name, v in style_row(prefix)}
            moved = [f"{k} {d['bass']['loudness_db'][k]} -> {v}" for k, v in loud.items() if d["bass"]["loudness_db"].get(k) != v]
            print(f"{d['name']}: " + (", ".join(moved) or "as it was"))
            presets.edit(d["name"], {"bass.loudness_db." + k: v for k, v in loud.items()})
        presets.regenerate()
        return
    rows, mid = sounds(sys.argv[1])
    print(f"{'sound':12} {'held LUFS':>9} {'RMS':>6} {'riff LUFS':>9} {'RMS':>6} {'loud':>5}")
    for name, hl, hr, rl, rr, loud in rows:
        print(f"{name:12} {hl:9.1f} {hr:6.1f} {rl:9.1f} {rr:6.1f} {int(round(loud)):5d}")
    print(f"median {mid:.1f} LUFS")


if __name__ == "__main__":
    main()
