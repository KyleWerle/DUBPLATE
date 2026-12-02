#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""DUBPLATE's logo everywhere it shows, made from the hand drawings in assets/branding/ (never changed here):

  web/img/dubplate-symbol.svg, web/img/dubplate-logo.svg   the symbol and the logo, ink as currentColor, red kept
  web/img/dubplate-logo-light.svg                          the logo in cream ink, for the README on a dark theme
  web/img/favicon.png (64 x 64)                            the symbol in ink on a cream rounded square
  docs/card.png (240 x 240)                                the firmware hub's card: the symbol, the wordmark under it
  web/amb_installer.html, web/editor/index.html,
  web/emu/index.html                                       their inline logos (<svg class="logo...">) and favicons

  py -3.11 tools/art/brand.py        (Windows: Edge headless draws the PNGs; Pillow reduces them)

The PNGs are drawn four times larger and reduced, so the edges stay smooth at every size."""
import base64
import re
import subprocess
import tempfile
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
BRANDING = ROOT / "assets" / "branding"
WEB_IMG = ROOT / "web" / "img"
PAGES = [ROOT / "web" / "amb_installer.html", ROOT / "web" / "editor" / "index.html", ROOT / "web" / "emu" / "index.html"]
EDGE = Path("C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe")
INK, CREAM = "#141213", "#f6f1e4"
OVERDRAW = 4


def light_ink(svg):
    return svg.replace(f'fill="{INK}"', 'fill="currentColor"')


def write_text(path, text):
    path.write_text(text, encoding="utf-8", newline="\n")


def render(html, size, out):
    """Draw the HTML at OVERDRAW times SIZE in Edge headless, then reduce it to SIZE (transparent where the page is)."""
    big = (size[0] * OVERDRAW, size[1] * OVERDRAW)
    with tempfile.TemporaryDirectory(prefix="brand_") as tmp:
        page, shot = Path(tmp) / "page.html", Path(tmp) / "shot.png"
        write_text(page, html)
        subprocess.run([str(EDGE), "--headless=new", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1",
                        f"--user-data-dir={Path(tmp) / 'profile'}", "--default-background-color=00000000",
                        f"--window-size={big[0]},{big[1]}", f"--screenshot={shot}", page.as_uri()],
                       check=True, capture_output=True, timeout=60)
        with Image.open(shot) as im:
            im = im.convert("RGBA").crop((0, 0, *big)).resize(size, Image.LANCZOS)
    im.save(out, "PNG", optimize=True)
    print(f"{out.relative_to(ROOT)}: {size[0]} x {size[1]}, {out.stat().st_size} B")


def page_html(body, width, height):
    return (f'<!doctype html><html><head><meta charset="utf-8"><style>html,body{{margin:0;width:{width}px;height:{height}px;'
            f'overflow:hidden;background:transparent}}svg{{display:block;overflow:visible}}</style></head><body>{body}</body></html>')


def favicon_html(symbol, side):
    pad = round(side * 0.08)
    return page_html(f'<div style="width:{side}px;height:{side}px;border-radius:{round(side * 0.2)}px;background:{CREAM};'
                     f'box-sizing:border-box;padding:{pad}px">'
                     + symbol.replace("<svg ", f'<svg width="{side - 2 * pad}" height="{side - 2 * pad}" ', 1) + "</div>", side, side)


def card_html(symbol, logo, side):
    """The symbol large, the wordmark (the logo cropped to its letters, x 107 to 505, y 14 to 74) under it."""
    k = side / 240
    mark = logo.replace('viewBox="0 0 509 88"', 'viewBox="107 14 398 60"', 1)
    return page_html(f'<div style="width:{side}px;height:{side}px;background:{CREAM};display:flex;flex-direction:column;'
                     f'align-items:center;justify-content:center;gap:{round(16 * k)}px">'
                     + symbol.replace("<svg ", f'<svg width="{round(140 * k)}" height="{round(140 * k)}" ', 1)
                     + mark.replace("<svg ", f'<svg style="overflow:hidden" width="{round(184 * k)}" height="{round(184 * k * 60 / 398)}" ', 1)
                     + "</div>", side, side)


def inline_into_pages(logo, favicon):
    """Each page's <svg class="logo..."> becomes the logo (its class kept) and its favicon the new one, inline: the pages stay single files."""
    markup = re.sub(r"<svg xmlns=\"[^\"]*\" ", "<svg ", logo.strip())
    icon = "data:image/png;base64," + base64.b64encode(favicon.read_bytes()).decode()
    for path in PAGES:
        text = path.read_text(encoding="utf-8")
        text, logos = re.subn(r'<svg class="(logo[^"]*)"[^>]*>.*?</svg>',
                              lambda m: markup.replace("<svg ", f'<svg class="{m.group(1)}" aria-label="DUBPLATE" ', 1), text, flags=re.S)
        text, icons = re.subn(r'(<link rel="icon" type="image/png" href=")[^"]*(")', lambda m: m.group(1) + icon + m.group(2), text)
        write_text(path, text)
        print(f"{path.relative_to(ROOT)}: {logos} logo(s), {icons} favicon")


def main():
    symbol = (BRANDING / "wrong-count.svg").read_text(encoding="utf-8")
    logo = (BRANDING / "dubplate-wrong-count.svg").read_text(encoding="utf-8")
    WEB_IMG.mkdir(parents=True, exist_ok=True)
    write_text(WEB_IMG / "dubplate-symbol.svg", light_ink(symbol))
    write_text(WEB_IMG / "dubplate-logo.svg", light_ink(logo))
    write_text(WEB_IMG / "dubplate-logo-light.svg", logo.replace(f'fill="{INK}"', f'fill="{CREAM}"'))
    render(favicon_html(symbol, 64 * OVERDRAW), (64, 64), WEB_IMG / "favicon.png")
    render(card_html(symbol, logo, 240 * OVERDRAW), (240, 240), ROOT / "docs" / "card.png")
    inline_into_pages(light_ink(logo), WEB_IMG / "favicon.png")


if __name__ == "__main__":
    main()
