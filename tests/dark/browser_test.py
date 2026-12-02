#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# DUBPLATE browser test: the standalone page in headless Chromium.  Switches on, clicks every style and piece in the preset browser, checks the page and
# the engine agree on what is selected, and measures the audio that actually leaves the AudioContext (an AnalyserNode on the worklet's output).
# DARK-1 and HYP-1 saves are planted in localStorage first: they must not be read.
#   browser_test.py build/emu/DUBPLATE.html out.json [ms-per-preset]
import json, sys
from playwright.sync_api import sync_playwright
page_file, out = sys.argv[1], sys.argv[2]
MS = int(sys.argv[3]) if len(sys.argv) > 3 else 1200
INIT = """
window.__tap = null;
const _AWN = window.AudioWorkletNode;
window.AudioWorkletNode = class extends _AWN { constructor(ctx, name, o) { super(ctx, name, o);
  const an = ctx.createAnalyser(); an.fftSize = 2048; this.connect(an); window.__tap = an; window.__ctx = ctx; } };
try { for (const f of ['hyp1', 'dark1']) { localStorage.setItem(f + '-emu-store', JSON.stringify({0: 'AAAA'})); localStorage.setItem(f + '-emu-midimap', '{}'); } } catch (e) {}
"""
STYLES, PIECES = 10, 10
res, fails = [], []
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required', '--no-sandbox'])
    pg = b.new_page(viewport={'width': 1100, 'height': 1300})
    errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)))
    pg.on('console', lambda m: errs.append(m.text) if m.type == 'error' else None)
    pg.add_init_script(INIT)
    pg.goto('file://' + __import__('os').path.abspath(page_file))
    assert 'DUBPLATE' in pg.title(), pg.title()
    pg.click('#go')
    pg.wait_for_function('window.darkNow && window.__tap', timeout=30000)
    pg.wait_for_timeout(4500)                      # the boot cards
    pg.keyboard.down('Space'); pg.wait_for_timeout(200); pg.keyboard.up('Space')   # power-up waits stopped: Space is PLAY (held past a frame)
    ng = pg.eval_on_selector_all('#pr-genres button', 'e => e.length'); npc = pg.eval_on_selector_all('#pr-pieces button', 'e => e.length')
    print('style buttons', ng, 'piece buttons', npc)
    if ng != STYLES or npc != PIECES: fails.append(f'buttons {ng}x{npc}')
    keys = pg.evaluate('Object.keys(localStorage)')
    pg.screenshot(path=out.replace('.json', '_start.png'))
    probe = """() => { const an = window.__tap, a = new Float32Array(an.fftSize); let pk = 0, s = 0, n = 0;
      return new Promise(res => { const t0 = performance.now(); const f = () => { an.getFloatTimeDomainData(a); for (const v of a) { pk = Math.max(pk, Math.abs(v)); s += v*v; n++; }
        if (performance.now() - t0 < %d) setTimeout(f, 30); else res({pk, rms: Math.sqrt(s/n)}); }; f(); }); }""" % MS
    for g in range(ng):
        pg.click(f'#pr-genres button[data-g="{g}"]')
        for i in range(npc):
            pg.click(f'#pr-pieces button[data-i="{i}"]')
            try:
                pg.wait_for_function(f'window.darkNow && window.darkNow.g === {g} && window.darkNow.i === {i}', timeout=5000)
            except Exception:
                fails.append(f'select {g}/{i} -> {pg.evaluate("JSON.stringify(window.darkNow)")}; screen: {pg.inner_text("#status")}; log {pg.evaluate("JSON.stringify([ambLast.sw, ambLast.sl, ambLast.ring])")}')
                continue
            a = pg.evaluate(probe)
            nm = pg.evaluate('window.darkNow')
            res.append({'g': g, 'i': i, 'genre': nm['genre'], 'piece': nm['piece'], **a})
            if a['pk'] < 0.005: fails.append(f'silent {g}/{i}')
        if g in (0, 5, STYLES - 1): pg.screenshot(path=out.replace('.json', f'_g{g}.png'))
    keys2 = pg.evaluate('Object.keys(localStorage)')
    info = pg.inner_text('#pr-info')
    b.close()
json.dump({'localStorageKeysAtStart': keys, 'localStorageKeysAtEnd': keys2, 'info': info, 'errors': errs[:10], 'results': res, 'fails': fails}, open(out, 'w'), indent=1)
print('presets measured', len(res), 'fails', fails[:10], 'errors', errs[:5]); print(info)
sys.exit(1 if fails or len(res) != STYLES * PIECES else 0)
