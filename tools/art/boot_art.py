"""Write the boot card's picture as firmware data: the needle-drop plate and arm frames, run-length coded, as a C header.

    py -3.11 tools/art/boot_art.py [assets/startup] [firmware/src/resources/boot_data.h]

Input, all 120 x 120 (drawn 2 x 2 on the 240 x 240 screen), in the folder:
    needle-plate.png      the turntable without the arm
    needle-01.png ...     the arm's frames over the plate, in order: the first half swings in and hovers while the
                          piece loads, the second half lowers onto the record at the load's end (the last is down)

A frame is the whole picture with the arm in it (or the arm alone on transparent). The arm is what differs from the
plate. All the frames' arms share one box (their union), so each frame is a small sprite in that box.

The colours: every picture's colours together, the ones the screen can't tell apart (the same in RGB565) made one,
then the nearest pairs merged until 15 are left; index 15 is "the plate shows through" in a sprite. Each colour gets a
role for the style's light (boot.c): the label, a light (lit by the lamp), or a dark (shaded toward the style's hue).
The label is the colour under the label's middle (LABEL_AT).

The runs are the scenes' code (tools/art/scene_c.py): a byte a run, (length - 1) << 4 | colour, at most 16, never across
a row; each row's first run.
"""
import pathlib
import sys

from PIL import Image

W = H = 120
LABEL_AT = (12, 68)       # a pixel in the middle of the record's label
LIGHT_LUM = 0.3           # brighter than this: lit by the lamp
CLEAR = 15


def lum(c):
    return (0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2]) / 255


def rgb565(c):
    return (c[0] >> 3, c[1] >> 2, c[2] >> 3)


def load(path):
    im = Image.open(path)
    if im.size != (W, H):
        sys.exit(f"{path}: {im.size[0]} x {im.size[1]}, wants {W} x {H}")
    im = im.convert("RGBA")
    return [(r, g, b) if a >= 128 else None for r, g, b, a in im.get_flattened_data()]


def palette(pictures, keep):
    """The colours of all the pictures, at most 15 (the colour keep stays its own): a map from each colour to its index,
    and the palette."""
    count = {}
    for px in pictures:
        for c in px:
            if c is not None:
                count[c] = count.get(c, 0) + 1
    groups = {}                                       # the screen's colours: the most used of each stands for it
    for c, n in count.items():
        groups.setdefault(c if c == keep else rgb565(c), []).append(c)
    reps = {k: max(v, key=lambda c: count[c]) for k, v in groups.items()}
    to = {c: reps[c if c == keep else rgb565(c)] for c in count}
    pal = sorted(set(reps.values()), key=lum)
    while len(pal) > CLEAR:                          # still too many: the nearest two made one
        a, b = min(((a, b) for i, a in enumerate(pal) for b in pal[i + 1:] if keep not in (a, b)),
                   key=lambda p: sum((x - y) ** 2 for x, y in zip(*p)))
        keep, drop = (a, b) if count.get(a, 0) >= count.get(b, 0) else (b, a)
        print(f"  merged {drop} into {keep}")
        for c in to:
            if to[c] == drop:
                to[c] = keep
        pal.remove(drop)
    return {c: pal.index(to[c]) for c in to}, pal


def runs(px, w, h):
    data, rows = [], []
    for y in range(h):
        rows.append(len(data))
        row, x = px[y * w:(y + 1) * w], 0
        while x < w:
            k = 1
            while x + k < w and row[x + k] == row[x] and k < 16:
                k += 1
            data.append((k - 1) << 4 | row[x])
            x += k
    return data, rows


def block(decl, vals, per=24):
    lines = [", ".join(str(v) for v in vals[i:i + per]) for i in range(0, len(vals), per)]
    return f"static const {decl} = {{\n    " + ",\n    ".join(lines) + "\n};\n"


def main():
    src = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "assets/startup")
    out_path = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else "firmware/src/resources/boot_data.h")
    plate = load(src / "needle-plate.png")
    frames = [load(p) for p in sorted(src.glob("needle-[0-9]*.png"))]
    if not frames:
        sys.exit(f"{src}: no needle-NN.png frames")
    if any(c is None for c in plate):
        sys.exit("needle-plate.png: the plate has transparent pixels")
    arms = [[c if c is not None and c != p else None for c, p in zip(f, plate)] for f in frames]
    to, pal = palette([plate] + arms, plate[LABEL_AT[1] * W + LABEL_AT[0]])

    box = [W, H, -1, -1]                             # the arms' union box
    for a in arms:
        for i, c in enumerate(a):
            if c is not None:
                x, y = i % W, i // W
                box = [min(box[0], x), min(box[1], y), max(box[2], x), max(box[3], y)]
    if box[2] < 0:
        sys.exit("the frames don't differ from the plate: no arm")
    bx, by, bw, bh = box[0], box[1], box[2] - box[0] + 1, box[3] - box[1] + 1

    label = to[plate[LABEL_AT[1] * W + LABEL_AT[0]]]
    roles = [2 if i == label else 1 if lum(c) > LIGHT_LUM else 0 for i, c in enumerate(pal)]

    plate_runs, plate_rows = runs([to[c] for c in plate], W, H)
    arm_runs, arm_first = [], []
    for a in arms:
        crop = [a[(by + y) * W + bx + x] for y in range(bh) for x in range(bw)]
        arm_first.append(len(arm_runs))
        arm_runs.extend(runs([CLEAR if c is None else to[c] for c in crop], bw, bh)[0])

    o = ["/* SPDX-License-Identifier: GPL-3.0-only */",
         f"/* GENERATED by tools/art/boot_art.py from {src.as_posix()} (needle-plate.png, needle-NN.png): do not edit. */",
         "/* The boot card's picture: the turntable (120 x 120 cells drawn 2 x 2) and the arm's frames over it. */", "",
         f"#define BOOT_W {W}\n#define BOOT_H {H}\n#define BOOT_CLEAR {CLEAR}   /* in an arm's frame: the plate shows through */",
         f"#define BOOT_NARM {len(arms)}   /* the arm's frames: the first half swings in and hovers, the rest lower it */",
         f"#define BOOT_ARM_X {bx}\n#define BOOT_ARM_Y {by}\n#define BOOT_ARM_W {bw}\n#define BOOT_ARM_H {bh}   /* the box every frame sits in */", "",
         f"static const uint8_t BOOT_RGB[{len(pal)}][3] = {{" + ", ".join(f"{{{r}, {g}, {b}}}" for r, g, b in pal) + "};",
         "enum { BOOT_DARK, BOOT_LIGHT, BOOT_LABEL };",
         f"static const uint8_t BOOT_ROLE[{len(pal)}] = {{" + ", ".join(str(r) for r in roles) + "};   /* how each colour takes the style's light */",
         f"#define BOOT_NCOL {len(pal)}", ""]
    o.append(block(f"uint16_t BOOT_ROW[BOOT_H]", plate_rows, 16).rstrip() + "   /* each row's first run in BOOT_RUNS */\n")
    o.append(block(f"uint8_t BOOT_RUNS[{len(plate_runs)}]", plate_runs))
    o.append(f"static const uint16_t BOOT_ARM[BOOT_NARM] = {{{', '.join(map(str, arm_first))}}};   /* each frame's first run in BOOT_ARM_RUNS */\n")
    o.append(block(f"uint8_t BOOT_ARM_RUNS[{len(arm_runs)}]", arm_runs))
    out_path.write_text("\n".join(o), newline="\n")
    print(f"{len(pal)} colours, plate {len(plate_runs)} runs, {len(arms)} arm frames in {bw} x {bh} at {bx},{by}: "
          f"{len(arm_runs)} runs; {len(plate_runs) + len(arm_runs) + 2 * H + 2 * len(arms) + 4 * len(pal)} B")


if __name__ == "__main__":
    main()
