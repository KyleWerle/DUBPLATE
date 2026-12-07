"""How a scenario's break moves from bar to bar, from its MIDI out log, in the terms the references are measured in
(the hub's break_bars.py and docs/dubstep/UPDRAFT.md).

    just vary NAME BPM [SKIP_BARS=0] [BARS=64]
    py -3.11 tools/measure/bar_variety.py build/scenarios/NAME/midi_out.txt BPM [SKIP_BARS=0] [BARS=64]

Bars count from PLAY (the log's FA), the first SKIP_BARS skipped (UPDRAFT's drumless opening: 16). Channel 10's kick (36)
and snare (38, 39) round to the nearest sixteenth. A snare under 0.6 of the backbeat's median velocity is a ghost.
Kick string: x a hit. Snare string: x a hit, g a ghost. Figures as break_bars.py: ghosts a bar; the share of steps
that differ (hit or not) from the bar after, two on and four on (kick and snare averaged); different bars
(kick + snare strings) in each 32-bar window; the last bar of each 4 against the mean bar.
"""
import collections
import statistics
import sys

KICK, SNARES = 0x24, (0x26, 0x27)


def read(path, bpm, skip):
    step_ms = 15000.0 / bpm
    start, hits = None, []
    for line in open(path, encoding="utf-8"):
        head, _, data = line.partition(":")
        parts = data.split()
        if not head.strip().endswith("ms") or not parts:
            continue
        t = float(head.split()[0])
        if parts[0] == "FA" and start is None:
            start = t
        if len(parts) < 3:
            continue
        status, note, vel = (int(p, 16) for p in parts[:3])
        if status == 0x99 and vel and note in (KICK,) + SNARES:
            hits.append((t, note, vel))
    out = []
    for t, note, vel in hits:
        q = round((t - start) / step_ms) - skip * 16
        if q >= 0:
            out.append((q // 16, q % 16, note, vel))
    return out


def differ(a, b):
    return sum((x != ".") != (y != ".") for x, y in zip(a, b)) / 16


def main():
    path, bpm = sys.argv[1], float(sys.argv[2])
    skip = int(sys.argv[3]) if len(sys.argv) > 3 else 0
    n = int(sys.argv[4]) if len(sys.argv) > 4 else 64
    hits = [h for h in read(path, bpm, skip) if h[0] < n]
    back = [v for b, s, note, v in hits if note in SNARES and s in (4, 12)]
    if not back:
        sys.exit("no backbeat snares: the drums did not play in these bars")
    cut = 0.6 * statistics.median(back)
    kick = [["."] * 16 for _ in range(n)]
    snare = [["."] * 16 for _ in range(n)]
    for b, s, note, v in hits:
        if note == KICK:
            kick[b][s] = "x"
        elif v >= cut:
            snare[b][s] = "x"
        elif snare[b][s] == ".":
            snare[b][s] = "g"
    kick = ["".join(r) for r in kick]
    snare = ["".join(r) for r in snare]
    for b in range(n):
        print(f"{b + 1:>4}  {kick[b]}  {snare[b]}")

    ghosts = [sum(c == "g" for c in r) for r in snare]
    by_step = [sum(r[s] == "g" for r in snare) for s in range(16)]
    print(f"\nghost snares a bar: {sum(ghosts) / n:.2f}")
    print("ghosts by step: " + " ".join(str(v) for v in by_step))

    def pair(k):
        return statistics.mean(statistics.mean([differ(kick[b], kick[b + k]), differ(snare[b], snare[b + k])])
                               for b in range(n - k))
    print(f"bar n against n+1: {pair(1):.2f}; n+2: {pair(2):.2f}; n+4: {pair(4):.2f}")
    rows = [k + s for k, s in zip(kick, snare)]
    wins = [len(set(rows[w:w + 32])) for w in range(0, n - 31, 32)]
    print(f"different bars (kick+snare) in each 32: {wins}; in 40: {len(set(rows[:40]))}; in all {n}: {len(set(rows))}")

    kmean = statistics.mean(r.count("x") for r in kick)
    smean = statistics.mean(sum(c != "." for c in r) for r in snare)
    print(f"\nphrase ends: mean bar kicks {kmean:.1f}, snares + ghosts {smean:.1f}")
    for b in range(3, n, 4):
        k, s = kick[b].count("x"), sum(c != "." for c in snare[b])
        mark = "  <- edit?" if abs(k - kmean) >= 2 or abs(s - smean) >= 3 or kick[b] == "." * 16 else ""
        print(f"bar {b + 1:>3}: kicks {k}, snares {s}{mark}")


main()
