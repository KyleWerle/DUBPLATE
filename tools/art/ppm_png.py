# SPDX-License-Identifier: GPL-3.0-only
"""Every .ppm screen in a folder as a .png beside it: python tools/art/ppm_png.py build/docshots"""
import sys
from pathlib import Path

from PIL import Image


def main():
    for ppm in sorted(Path(sys.argv[1]).glob("*.ppm")):
        Image.open(ppm).convert("RGB").save(ppm.with_suffix(".png"), optimize=True)
        print(ppm.with_suffix(".png").name)


if __name__ == "__main__":
    main()
