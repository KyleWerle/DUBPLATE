#!/usr/bin/env python3
"""DUBPLATE's typeface (assets/fonts/dubplate.glyphs) to the files that use it.

  py -3.11 tools/art/dp_font.py [--js PATH] [--sheet PATH]

Writes assets/fonts/dp-{xs,s,b,m,l}.bdf for tools/gen_font.py (DP_FONTSET=dubplate):
  XS  the [xs] face, cell 12
  S   the master face, plain (the bridges inked), cell 16
  B   the master face, cut (the bridges open), cell 16
  M   the cut face at 2x, cell 24
  L   the cut face at 3x, cell 32
--js writes every face as row strings for the UX boards; --sheet writes a specimen PNG.
"""
import argparse
import json
from pathlib import Path

FONTS = Path(__file__).resolve().parents[2] / "assets" / "fonts"
SOURCE = FONTS / "dubplate.glyphs"

# (role, face, cut, scale, cell height, the glyph's row 0 in the cell, letter spacing). The cells and the caps' centres
# match Chakra Petch's (the layouts were placed around it); the spacing is split around each letter (an odd pixel on
# its left), so text centred by its advance (text_c) is centred on its ink, to the half pixel.
ROLES = [("xs", "xs", False, 1, 15, 3, 1),
         ("s", "master", False, 1, 18, 3, 2),
         ("b", "master", True, 1, 18, 3, 2),
         ("m", "master", True, 2, 26, 1, 3),
         ("l", "master", True, 3, 35, 0, 4),
         ("mk", "hand", False, 1, 14, 1, 1)]          # the white label's titles: the [marker] face as a pen writes it


def parse(path):
    """{face: {char: (width, first row, [rows])}}"""
    faces, face, glyph = {}, None, None
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.startswith("# "):
            continue
        if line.startswith("[") and line.endswith("]"):
            face = faces.setdefault(line[1:-1], {})
            continue
        if line.startswith("== "):
            words = line[3:].split()
            name, top, width = words[0], 0, None
            for w in words[1:]:
                if w.startswith("@"):
                    top = int(w[1:])
                else:
                    width = int(w)
            char = " " if name == "space" else name
            glyph = [width, top, []]
            face[char] = glyph
            continue
        glyph[2].append(line)
    out = {}
    for name, glyphs in faces.items():
        out[name] = {}
        for char, (width, top, rows) in glyphs.items():
            widths = {len(r) for r in rows}
            if len(widths) > 1:
                raise SystemExit(f"dp_font: [{name}] {char!r} has rows of widths {sorted(widths)}")
            out[name][char] = (width if width is not None else widths.pop(), top, rows)
    return out


def tabular_digits(face):
    """the digits share one advance, so a changing number does not jiggle"""
    w = max(face[d][0] for d in "0123456789")
    for d in "0123456789":
        gw, top, rows = face[d]
        pad = w - gw
        face[d] = (w, top, ["." * (pad // 2) + r + "." * (pad - pad // 2) for r in rows])


def marker_hand(face):
    """the [marker] face as a pen writes it: each stroke a pixel wider, a letter now and then a pixel off the line
    (the same letter always the same way), and the capitals written as the small letters"""
    out = {}
    for ch, (w, top, rows) in face.items():
        if ch == " ":
            out[ch] = (w, top, rows)
            continue
        wide = ["".join("#" if (r + ".")[x] == "#" or ("." + r)[x] == "#" else "." for x in range(w + 1)) for r in rows]
        out[ch] = (w + 1, top + [0, 0, 1, 0, -1, 0][ord(ch) * 7 % 6], wide)
    for ch in "ABCDEFGHIJKLMNOPQRSTUVWXYZ":
        out.setdefault(ch, out[ch.lower()])
    return out


def bitmap(glyph, cut, scale, cell, row0):
    """the glyph in its cell: a list of cell rows, each a list of 0/1 (width = glyph width x scale)"""
    gw, top, rows = glyph
    w = gw * scale
    grid = [[0] * w for _ in range(cell)]
    for r, row in enumerate(rows):
        for c, ch in enumerate(row):
            if ch == "#" or (ch == "+" and not cut):
                for dy in range(scale):
                    y = row0 + (top + r) * scale + dy
                    if 0 <= y < cell:
                        for dx in range(scale):
                            grid[y][c * scale + dx] = 1
    return grid


def write_bdf(path, name, glyphs, cell, ascent, spacing):
    maxw = max(1, max(len(g[0]) for g in glyphs.values()))
    descent = cell - ascent
    lines = ["STARTFONT 2.1", f"FONT -dubplate-{name}-medium-r-normal--{cell}-0-0-0-c-0-iso10646-1",
             f"SIZE {cell} 75 75", f"FONTBOUNDINGBOX {maxw + spacing} {cell} 0 {-descent}", "STARTPROPERTIES 2",
             f"FONT_ASCENT {ascent}", f"FONT_DESCENT {descent}", "ENDPROPERTIES", f"CHARS {len(glyphs)}"]
    for code in sorted(glyphs):
        grid = glyphs[code]
        w = len(grid[0])
        nbytes = max(1, (w + 7) // 8)
        lines += [f"STARTCHAR U+{code:04X}", f"ENCODING {code}", "SWIDTH 0 0", f"DWIDTH {w + spacing} 0",
                  f"BBX {max(w, 1)} {cell} {(spacing + 1) // 2} {-descent}", "BITMAP"]
        for row in grid:
            v = 0
            for x, bit in enumerate(row):
                v |= bit << (nbytes * 8 - 1 - x)
            lines.append(f"{v:0{nbytes * 2}X}")
        lines.append("ENDCHAR")
    lines.append("ENDFONT")
    path.write_text("\n".join(lines) + "\n")


def sheet(faces, path):
    from PIL import Image, ImageDraw
    lines = [("xs", "THE QUICK BROWN FOX  0123456789", "the quick brown fox jumps / TEMPO EVOLVE STYLE"),
             ("s", "THE QUICK BROWN FOX 0123456789", "E Aeolian  the lake took a breath"),
             ("b", "THE QUICK BROWN FOX 0123456789", "ATMOS HEAVY GHOST FOOTWORK"),
             ("m", "136 ATMOS 8 BARS", None),
             ("l", "140 DROP", None)]
    roles = {r[0]: r for r in ROLES}
    scale, pad = 3, 8
    rendered = []
    for role, a, b in lines:
        for text in (a, b):
            if text:
                rendered.append(render_line(faces, roles[role], text))
    rendered.append(render_marker(faces, "the lake took a breath"))
    w = max(len(r[0]) for r in rendered) + 2 * pad
    h = sum(len(r) + 6 for r in rendered) + 2 * pad
    img = Image.new("RGB", (w * scale, h * scale), (12, 13, 17))
    d = ImageDraw.Draw(img)
    y = pad
    for r in rendered:
        for ry, row in enumerate(r):
            for x, bit in enumerate(row):
                if bit:
                    d.rectangle([(pad + x) * scale, (y + ry) * scale, (pad + x + 1) * scale - 1,
                                 (y + ry + 1) * scale - 1], fill=(238, 241, 247))
        y += len(r) + 6
    img.save(path)


def render_line(faces, role, text):
    _, face, cut, scale, cell, row0, spacing = role
    glyphs = faces[face]
    rows = [[] for _ in range(cell)]
    for ch in text:
        g = glyphs.get(ch) or glyphs.get(ch.upper()) or glyphs["?"]
        grid = bitmap(g, cut, scale, cell, row0)
        for y in range(cell):
            rows[y] += grid[y] + [0] * spacing
    return rows


def render_marker(faces, text):
    return render_line(faces, ("marker", "marker", False, 1, 14, 1, 1), text)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--js", help="write the faces as a script for the UX boards")
    ap.add_argument("--sheet", help="write a specimen PNG")
    args = ap.parse_args()
    faces = parse(SOURCE)
    tabular_digits(faces["master"])
    tabular_digits(faces["xs"])
    faces["hand"] = marker_hand(faces["marker"])
    for role, face, cut, scale, cell, row0, spacing in ROLES:
        glyphs = {ord(ch): bitmap(g, cut, scale, cell, row0) for ch, g in faces[face].items()}
        ascent = row0 + {"master": 10, "xs": 7, "hand": 9}[face] * scale
        write_bdf(FONTS / f"dp-{role}.bdf", role, glyphs, cell, min(ascent, cell), spacing)
        missing = [chr(c) for c in range(32, 127) if c not in glyphs]
        print(f"dp-{role}.bdf: {len(glyphs)} glyphs, cell {cell}" + (f", missing {''.join(missing)!r}" if missing else ""))
    if args.js:
        data = {name: {ch: {"w": g[0], "top": g[1], "rows": g[2]} for ch, g in glyphs.items()}
                for name, glyphs in faces.items() if name != "hand"}
        Path(args.js).write_text("/* generated by fm1-dubplate tools/art/dp_font.py from assets/fonts/dubplate.glyphs */\n"
                                 "const DPF = " + json.dumps(data, separators=(",", ":")) + ";\n", encoding="utf-8")
        print(f"wrote {args.js}")
    if args.sheet:
        sheet(faces, args.sheet)
        print(f"wrote {args.sheet}")


if __name__ == "__main__":
    main()
