"""A listening page for one part's sounds: each audition WAV with its measurements, the pieces that play it now, and
the styles whose pool holds it.

    py -3.11 tools/sounds/sound_page.py build/sounds/PART "CONTEXT"

PART is the WAVs' prefix (tests/dark/render_sounds.mjs): pad, bass, acid, pluck, kick, snare, hat or perc. CONTEXT says
where they were rendered ("ATMOS A01"). Writes DIR/index.html, brightest first; red marks the bright ones (10 % or more
of the energy above 4 kHz). Open it in a browser and play down the list.
"""
import collections
import glob
import html
import os
import re
import sys

sys.path.insert(0, os.path.dirname(__file__))
from sound_pools import full_pools, own_pools, piece_sounds, presets  # noqa: E402
from sound_metrics import measure  # noqa: E402

STYLES = [d["name"] for d in presets.load_all()]


def bright(hi):
    return hi >= 10


def pieces_by_sound(part):
    """Each sound's pieces, by id ("F01")."""
    use = collections.defaultdict(list)
    for pid, num in piece_sounds(part):
        use[num].append(pid)
    return use


def main():
    folder, context = sys.argv[1], sys.argv[2]
    wavs = sorted(glob.glob(os.path.join(folder, "*.wav")))
    part = os.path.basename(wavs[0]).split("_", 1)[0]
    pool = own_pools(part)                                    # the picks (the tick boxes)
    full = full_pools(part)                                   # with the borrowed sounds, as FLIP sees them
    use = pieces_by_sound(part)
    rows = []
    for path in wavs:
        m = measure(path)
        if m is None:
            continue
        base = os.path.basename(path)
        num = int(re.match(r"[a-z]+_(\d+)_", base).group(1))
        name = base.rsplit(".", 1)[0].split("_", 2)[2].replace("_", " ")
        styles = []                              # the pools that hold it: "HEAVY" picked, "(HEAVY)" borrowed (128: RARE)
        for s, own, whole in zip(STYLES, pool or [], full or []):
            if num in {v & 127 for v in own}:
                styles.append(s)
            elif num in {v & 127 for v in whole}:
                styles.append(f"({s})")
        rows.append((num, name, base, styles, use.get(num, []), *m))
    rows.sort(key=lambda r: (-r[6], -r[5]))      # the brightest first, then by centroid (the pads and basses have no top)
    title = f"DUBPLATE {part} sounds"
    pool_head = "<th>pools</th>" if pool else ""
    out = [f"<!doctype html><meta charset=utf-8><title>{title}</title>",
           "<style>body{font:14px system-ui;background:#141418;color:#ddd;margin:24px}td,th{padding:4px 10px;text-align:left}"
           "tr.harsh td{color:#e88}th{color:#999;font-weight:normal;position:sticky;top:0;background:#141418}audio{height:28px}"
           "td.pc{color:#999;font-size:12px}th.st,td.st{text-align:center;padding:4px 3px;font-size:11px}"
           "td.st{border-left:1px solid #2a2a33}td.st:hover,td.st:has(input:checked){background:#25253a}"
           "input[type=checkbox]{width:18px;height:18px;cursor:pointer}tbody tr:hover td{background:#1d1d24}</style>",
           f"<h1>{title}</h1><p>Each sound alone in {html.escape(context)}, brightest first. Red: bright (10 % or more of its "
           "energy above 4 kHz). Pieces: the factory pieces that play it now. Pools in brackets: borrowed to fill a short pool. Clang (the energy off one note's harmonics) means "
           "little for a pad: its chord reads as clang.</p>"
           "<p>Tick the styles each sound belongs in (ticked now: its pool, or the styles whose pieces play it), then "
           "<button onclick=picks()>copy the picks</button> and paste them back.</p><textarea id=out rows=9 cols=100></textarea>",
           f"<table><thead><tr><th>#</th><th>sound</th><th>play</th>{''.join(f'<th class=st>{s}</th>' for s in STYLES)}"
           f"{pool_head}<th>pieces</th><th>centroid Hz</th><th>&gt;4 kHz %</th><th>noise %</th><th>clang %</th><th>level dB</th>"
           "</tr></thead><tbody>"]
    letters = [d["letter"] for d in presets.load_all()]          # the piece letters, in STYLES' order
    for num, name, base, styles, pieces, c, hi, flat, between, lvl in rows:
        cls = " class=harsh" if bright(hi) else ""
        pool_cell = f"<td>{' '.join(styles) or '-'}</td>" if pool else ""
        on = {letters[STYLES.index(s)] for s in styles if not s.startswith("(")} if pool else {p[0] for p in pieces}
        boxes = "".join(f"<td class=st><input type=checkbox data-s={L} data-n={num}{' checked' if L in on else ''} "
                        f"title='{html.escape(name)} in {S}'></td>" for L, S in zip(letters, STYLES))
        out.append(f"<tr{cls}><td>{num}</td><td>{html.escape(name)}</td><td><audio controls preload=none src='{base}'></audio></td>"
                   f"{boxes}{pool_cell}<td class=pc>{' '.join(pieces) or '-'}</td><td>{c:.0f}</td><td>{hi:.1f}</td>"
                   f"<td>{flat:.1f}</td><td>{between:.1f}</td><td>{lvl:.1f}</td></tr>")
    out[-1] += "</tbody>"
    out.append("</table>")
    out.append("<script>const NAMES={" + ",".join(f"{r[0]}:'{r[1]}'" for r in rows) + "};"
               f"function picks(){{const by={{}};for(const L of {letters!r})by[L]=[];"
               "document.querySelectorAll('input[type=checkbox]:checked').forEach(b=>by[b.dataset.s].push(+b.dataset.n));"
               f"const t=Object.entries(by).map(([L,v])=>'{part} '+L+': '+v.sort((a,b)=>a-b).map(n=>n+' '+NAMES[n]).join(', ')).join('\\n');"
               "const o=document.getElementById('out');o.value=t;o.select();navigator.clipboard&&navigator.clipboard.writeText(t);}</script>")
    open(os.path.join(folder, "index.html"), "w", encoding="utf-8").write("\n".join(out))
    print(os.path.join(folder, "index.html"))


if __name__ == "__main__":
    main()
