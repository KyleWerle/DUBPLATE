"""Lay screenshots out in a grid, scaled up, into one PNG.

    python3 tools/art/shot_sheet.py OUT.png COLUMNS SCALE SHOT.png...
"""
import sys

from PIL import Image


def main():
    out, cols, scale, shots = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4:]
    images = [Image.open(p).convert("RGB") for p in shots]
    w, h = images[0].size
    rows = (len(images) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * (w * scale + 4), rows * (h * scale + 4)), (60, 60, 60))
    for i, image in enumerate(images):
        big = image.resize((w * scale, h * scale), Image.NEAREST)
        sheet.paste(big, ((i % cols) * (w * scale + 4), (i // cols) * (h * scale + 4)))
    sheet.save(out)


if __name__ == "__main__":
    main()
