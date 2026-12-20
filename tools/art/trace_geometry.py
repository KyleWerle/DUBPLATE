"""Measure TRACE's tunnel from its scene (assets/scenes/scenes.js) and print the geometry scene.c keeps for its sweep.

    py -3.11 tools/art/trace_geometry.py assets/scenes/scenes.js

The tunnel is four arches, one behind the other. Each arch is a band lighter or darker than the wall around it: a top
edge and two posts down to the water. The eye picks a window around each band and says if the band is lighter or
darker (ARCHES); the script finds the band in the window. The band is where the mean colour along a strip of scan
lines stands furthest past the window's median: down the ceiling between the vanishing point and the pipes for the
tops, across the walls above the water for the posts (the outer arch's left post higher up, over the lamp-lit panel).

The vanishing point is where the arches shrink to nothing: one line is fitted through the arches' top-left corners,
one through their posts. The sweep's ring follows those lines; the trace and the lit edges follow the bands themselves.
"""
import base64
import json
import statistics
import sys

W = 120
WATER = 44.5                      # the posts' foot: the last wall row before the reflection (row 44), its lower edge
TOP_STRIP = range(40, 53)         # the columns the tops are measured down
POST_STRIP = range(36, 43)        # the rows the posts are measured across
HIGH_STRIP = range(6, 15)         # the outer arch's left post: the rows over the lamp-lit panel
ARCHES = [                        # each arch's windows, outer to inner: its top (rows), left post, right post (columns), each
    ((range(2, 9), 1), (range(8, 18), 1), (range(95, 108), 1)),         # band lighter (1) or darker (-1) than the wall
    ((range(12, 21), 1), (range(21, 30), 1), (range(74, 86), 1)),
    ((range(22, 29), 1), (range(29, 36), 1), (range(62, 72), 1)),
    ((range(29, 35), -1), (range(35, 40), -1), (range(53, 61), 1)),
]


def scene(path):
    src = open(path, encoding="utf-8").read()
    return list(base64.b64decode(json.loads(src[src.index("{"):src.rindex("}") + 1])["trace"]["px"]))


def band(profile, at, sign):
    """the first and last cell of the run around the cell furthest past the window's median, of cells at least 0.6 as far"""
    med = statistics.median(profile)
    off = [sign * (v - med) for v in profile]
    peak = off.index(max(off))
    lo = hi = peak
    while lo > 0 and off[lo - 1] >= 0.6 * off[peak]:
        lo -= 1
    while hi + 1 < len(off) and off[hi + 1] >= 0.6 * off[peak]:
        hi += 1
    return at[lo], at[hi]


def fit(xs, ys):
    mx, my = statistics.fmean(xs), statistics.fmean(ys)
    k = sum((x - mx) * (y - my) for x, y in zip(xs, ys)) / sum((x - mx) ** 2 for x in xs)
    return k, my - k * mx


def main():
    px = scene(sys.argv[1])
    at = lambda x, y: px[y * W + x]
    down = lambda w: band([statistics.fmean(at(x, y) for x in TOP_STRIP) for y in w[0]], list(w[0]), w[1])
    across = lambda w, strip: band([statistics.fmean(at(x, y) for y in strip) for x in w[0]], list(w[0]), w[1])
    arches = [(down(t), across(l, HIGH_STRIP if k == 0 else POST_STRIP), across(r, POST_STRIP)) for k, (t, l, r) in enumerate(ARCHES)]
    mid = lambda b: (b[0] + b[1]) / 2.0
    tops, lefts, rights = ([mid(a[k]) for a in arches] for k in range(3))
    kt, ct = fit(lefts, tops)         # the top-left corners: top = kt * left + ct
    kr, cr = fit(lefts, rights)       # the right posts against the left: right = kr * left + cr
    vx = cr / (1.0 - kr)              # where an arch shrinks to nothing: left == right
    vy = kt * vx + ct
    print(f"vanishing point ({vx:.1f}, {vy:.1f}); per cell of depth: right {-kr:.2f}, up {kt:.2f}")
    for t, l, r in zip(tops, lefts, rights):
        d = vx - l
        print(f"  arch at depth {d:4.1f}: top {t:5.1f} left {l:5.1f} right {r:5.1f}   on the fitted lines: top {vy - kt * d:5.1f} right {vx - kr * d:5.1f}")
    print(f"\n#define TR_VX {vx:.1f}f\n#define TR_VY {vy:.1f}f\n#define TR_RIGHT {-kr:.2f}f\n#define TR_UP {kt:.2f}f\n#define TR_WATER {WATER:.1f}f")
    print("static const tr_arch_t TR_ARCH[%d] = {%s};" % (len(arches), ", ".join(
        "{%s}" % ", ".join(f"{v}" for b in a for v in b) for a in arches)))


if __name__ == "__main__":
    main()
