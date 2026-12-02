"""How the bass line changes from bar to bar, from a scenario's MIDI out log.

    py -3.11 tools/measure/bass_bars.py build/scenarios/NAME/midi_out.txt BPM

Takes the bass channel's note-ons (0x92), counts bars from the first one, and prints each bar as its steps and notes
relative to the bar's first note, then how many distinct bar figures there were, the longest run of one figure, and how many distinct rhythms
(the notes move with the chords, so the rhythms say more about a loop).
"""
import sys


def main():
    path, bpm = sys.argv[1], float(sys.argv[2])
    hits = []
    for line in open(path):
        ms, _, rest = line.partition(" ms: ")
        b = rest.split()
        if len(b) == 3 and b[0] == "92" and int(b[2], 16) > 0:
            hits.append((int(ms), int(b[1], 16)))
    if not hits:
        sys.exit("no bass notes")
    step_ms, t0 = 60000.0 / bpm / 4, hits[0][0]
    bars = {}
    for ms, n in hits:
        s = round((ms - t0) / step_ms)
        bars.setdefault(s // 16, []).append((s % 16, n))
    figs = []
    for k in sorted(bars):
        notes = bars[k]
        fig = tuple((s, n - notes[0][1]) for s, n in notes)
        figs.append(fig)
        print(f"bar {k:3d}  " + " ".join(f"{s}:{d:+d}" for s, d in fig))
    run = best = 1
    for a, b in zip(figs, figs[1:]):
        run = run + 1 if a == b else 1
        best = max(best, run)
    rhythms = [tuple(s for s, _ in f) for f in figs]
    print(f"{len(figs)} bars, {len(set(figs))} distinct figures, longest run of one figure {best}, "
          f"{len(set(rhythms))} distinct rhythms")


main()
