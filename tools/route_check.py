"""Find where PERFORM's route jumps: a station that moves other than one bar left on a bar line.

Reads the lines `routelog FILE` writes in the host (ms bars pos now queued sec dj_n mixing kind:at ...) and prints each frame
whose stations differ from the frame before in a way a bar's passing does not explain, with the frames around it.
"""
import argparse
from pathlib import Path

KINDS = "INTRO A B C BREAK BUILD DROP OUTRO".split()   # (SR_*: the sections are the save ring's)


def parse(line):
    f = line.split()
    head = dict(zip("ms bars pos now queued sec djn mixing".split(), map(int, f[:8])))
    head["st"] = [tuple(map(int, s.split(":"))) for s in f[8:]]
    return head


def expected(prev, cur):
    """The stations prev should show in cur's frame: each a bar nearer if a bar line passed, those passed dropped."""
    step = 1 if cur["pos"] < prev["pos"] else 0   # (the step wrapping: a bar line)
    return [(k, a - step) for k, a in prev["st"] if a - step >= 1]


def name(k):
    return KINDS[k] if 0 <= k < len(KINDS) else str(k)


def show(r):
    st = " ".join(f"{name(k)}@{a}" for k, a in r["st"])
    return f"{r['ms']:>8} bar {r['bars']:>4}.{r['pos']:<2} now {name(r['now']):6} q {r['queued']:>2} sec {r['sec']} dj_n {r['djn']:>2} mix {r['mixing']}  {st}"


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("log", type=Path)
    ap.add_argument("--all", action="store_true", help="every change, not only the jumps")
    args = ap.parse_args()
    rows = [parse(l) for l in args.log.read_text().splitlines() if l.strip()]
    jumps = 0
    for i in range(1, len(rows)):
        prev, cur = rows[i - 1], rows[i]
        if cur["st"] == prev["st"] and not args.all:
            continue
        want = expected(prev, cur)
        common = min(len(want), len(cur["st"]))
        jumped = any(a != wa for (k, a), (wk, wa) in zip(cur["st"][:common], want[:common]) if k == wk) or any(
            k != wk for (k, _), (wk, _) in zip(cur["st"][:common], want[:common]))
        if args.all or jumped:
            jumps += jumped
            print("--" if jumped else "  ", show(prev))
            print("->" if jumped else "  ", show(cur))
    print(f"{len(rows)} frames, {jumps} jumps")


if __name__ == "__main__":
    main()
