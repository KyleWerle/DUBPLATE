"""Fit the vinyl's crackle to a measured record's pops: print the few numbers render_noise.inc keeps.

    py -3.11 tools/sounds/crackle_fit.py POPS.json [--check]

POPS.json is a crackle index: {"seconds": s, "bedDb": dB, "pops": [{"t": s, "d": s, "pk": dB}, ...]}, each pop's start, length
and peak, cut from a long recording of a record's surface. What the firmware keeps from it:

  the timing   pops come in two moods, a burst and a calm, each a steady chance a moment at its own rate; after each pop
               the mood stays or turns by a fixed chance. Fitted to the gaps' spread, the counts' spread second to second
               and how much one gap foretells the next. The knob's rate scales both.
  the peaks    17 quantiles of the peak (dB under the loudest): a pop's peak is read between them by a uniform draw.
  the lengths  17 quantiles of the length (ms); a loud pop tends to be a long one: the length's draw is the peak's own
               with chance CORR, else its own (keeps both spreads as measured; the rank correlation is CORR).

--check simulates the fitted model and prints its figures beside the record's.
"""
import json
import sys

import numpy as np

NQ = 17
SEC = 1.0


def stats(t, seconds):
    """The timing's figures: gaps' quantiles over their mean, gaps' spread (cv), counts' spread a second (var / mean), lag-1 corr of log gaps."""
    g = np.diff(t)
    h, _ = np.histogram(t, bins=int(seconds / SEC), range=(0, int(seconds / SEC) * SEC))
    q = np.percentile(g, [10, 25, 50, 75, 90]) / g.mean()
    lg = np.log(np.maximum(g, 1e-6))
    return {"q": q, "cv": g.std() / g.mean(), "disp": h.var() / h.mean(), "lag": np.corrcoef(lg[:-1], lg[1:])[0, 1]}


def simulate(kb, kc, sb, sc, n, rng, rate=1.0):
    """Gaps of the two-mood model at mean rate `rate`: kb, kc the moods' rates against the mean; sb, sc the chance a mood stays."""
    pb = (1 - sc) / ((1 - sb) + (1 - sc))
    norm = pb / kb + (1 - pb) / kc                      # the mean gap at rate 1: scale so it is 1 / rate
    lb, lc = kb * norm * rate, kc * norm * rate
    u, e = rng.random(n), rng.exponential(1.0, n)
    gaps = np.empty(n)
    burst = rng.random() < pb
    for i in range(n):
        gaps[i] = e[i] / (lb if burst else lc)
        burst = u[i] < sb if burst else u[i] >= sc
    return gaps


def score(a, b):
    return (np.abs(np.log(a["q"] / b["q"])).sum() + 2 * abs(np.log(a["cv"] / b["cv"])) + abs(np.log(a["disp"] / b["disp"])) +
            2 * abs(a["lag"] - b["lag"]))


def fit_timing(t, seconds):
    want, rate = stats(t, seconds), len(t) / seconds
    rng = np.random.default_rng(1)
    best = None
    for kb in (2.0, 3.0, 4.0, 6.0, 8.0):
        for kc in (0.3, 0.45, 0.6, 0.75, 0.9):
            for sb in (0.3, 0.5, 0.7, 0.85):
                for sc in (0.7, 0.85, 0.93, 0.97):
                    gaps = simulate(kb, kc, sb, sc, 12000, rng, rate)
                    s = score(stats(np.cumsum(gaps), gaps.sum()), want)
                    if best is None or s < best[0]:
                        best = (s, kb, kc, sb, sc)
    return best[1:], want, rate


def quantiles(x):
    return np.percentile(x, np.linspace(0, 100, NQ))


def spearman(a, b):
    ra, rb = np.argsort(np.argsort(a)), np.argsort(np.argsort(b))
    return np.corrcoef(ra, rb)[0, 1]


def main(argv):
    d = json.load(open(argv[1], encoding="utf-8"))
    pops = d["pops"]
    t = np.array([p["t"] for p in pops])
    length = np.array([p["d"] for p in pops])
    pk = np.array([p["pk"] for p in pops])
    (kb, kc, sb, sc), want, rate = fit_timing(t, d["seconds"])
    pkq = quantiles(pk) - pk.max()
    dq = quantiles(length) * 1000
    corr = spearman(pk, length)
    print(f"/* {len(pops)} pops in {d['seconds']:.1f} s ({rate:.2f} a second), bed {d['bedDb']} dB, the loudest {pk.max():.1f} dB */")
    pb = (1 - sc) / ((1 - sb) + (1 - sc))
    norm = pb / kb + (1 - pb) / kc
    print(f"#define VN_BURST {kb * norm:.3f}f   /* the burst's rate against the mean */")
    print(f"#define VN_CALM {kc * norm:.3f}f    /* the calm's */")
    print(f"#define VN_STAY_B {sb:.2f}f   /* the chance a burst goes on after a pop */")
    print(f"#define VN_STAY_C {sc:.2f}f   /* the chance a calm does */")
    print(f"#define VN_CORR {corr:.2f}f     /* the chance a pop's length takes its peak's draw */")
    print("static const float VN_PK_DB[" + str(NQ) + "] = {" + ", ".join(f"{x:.1f}f" for x in pkq) + "};")
    print("static const float VN_MS[" + str(NQ) + "] = {" + ", ".join(f"{x:.2f}f" for x in dq) + "};")
    if "--check" in argv:
        rng = np.random.default_rng(2)
        gaps = simulate(kb, kc, sb, sc, len(pops) * 20, rng, rate)
        got = stats(np.cumsum(gaps), gaps.sum())
        for k in ("cv", "disp", "lag"):
            print(f"{k:5} record {want[k]:.3f}  model {got[k]:.3f}")
        print("gaps' quantiles / mean (10 25 50 75 90): record", want["q"].round(3), " model", got["q"].round(3))
        u = rng.random(len(pops) * 20)
        same = rng.random(len(u)) < corr
        ud = np.where(same, u, rng.random(len(u)))
        grid = np.linspace(0, 1, NQ)
        mpk, md = np.interp(u, grid, quantiles(pk)), np.interp(ud, grid, dq)
        print(f"peak dB median: record {np.median(pk):.1f}  model {np.median(mpk):.1f};  length ms median: record "
              f"{np.median(length) * 1000:.2f}  model {np.median(md):.2f};  rank corr: record {corr:.2f}  model {spearman(mpk, md):.2f}")


if __name__ == "__main__":
    main(sys.argv)
