#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Static checks on the browser build: the page is this build, it carries DUBPLATE's styles, and it cannot bring an older
# firmware's presets back.
#   test_web.py build/emu build/emu/DUBPLATE.html
import base64, re, sys, os, hashlib
d, solo_path = sys.argv[1], sys.argv[2]
here = os.path.dirname(os.path.abspath(__file__))
fails = []
def check(c, m):
    if not c: fails.append(m)
wasm = open(os.path.join(d, 'amb.wasm'), 'rb').read()
page = open(os.path.join(d, 'index.html')).read()
solo = open(solo_path).read()
presets = open(os.path.join(here, '..', '..', 'firmware', 'src', 'resources', 'dk_styles.h')).read()
styles = re.findall(r'DK_GENRE\(\d+, "([A-Z]+)"', presets)
# 1. the standalone page embeds exactly this wasm
m = re.search(r'const \w+_WASM_B64 = "([A-Za-z0-9+/=]+)"', solo)
check(m and base64.b64decode(m.group(1)) == wasm, f'{os.path.basename(solo_path)} embeds a different wasm than build/emu/amb.wasm')
# 2. the engine in the wasm carries every style's name, and none of the genre names of the firmwares it came from
strs = set(re.findall(rb'[A-Za-z0-9 .#+\-]{3,}', wasm))
check(len(styles) >= 10, f'{len(styles)} styles read from dk_styles.h')
for n in styles:
    check(n.encode() in strs, f'wasm lacks the style {n}')
for n in [b'DARKTECH', b'HORROR', b'DARKEDM', b'INDUSTR', b'DARKRAVE', b'DYSTOPIA', b'RITUAL',
          b'HYPNO', b'LOFI', b'AMAPIANO', b'TRIPHOP', b'MF EPRHOD1', b'WINEGLASS', b'Boom Bap']:
    check(n not in strs, f'wasm still carries the old name {n.decode()}')
# 3. storage: a key of its own; the older firmwares' keys are never read
keys = re.findall(r'localStorage\.(?:get|set|remove)Item\((\w+)', page)
check('STORE_KEY' in keys, 'the page does not use STORE_KEY')
check('const STORE_KEY = "dubplate-emu-store-v1"' in page, 'STORE_KEY is not the DUBPLATE key')
check(not re.search(r'getItem\(\s*"(hyp1|dark1)', page), 'the page reads an older firmware\'s key')
# 4. the page gets its style names from the engine, and has no list of its own
check('web_genre_name' in open(os.path.join(d, 'worklet.js')).read(), 'the worklet does not read the style names from the engine')
# 5. the page really loads this build (no stale cache)
check('cache: "no-store"' in page or m, 'neither a cache-busting fetch nor an embedded wasm')
print(f'web: wasm {len(wasm)} B sha256 {hashlib.sha256(wasm).hexdigest()[:16]}, standalone {len(solo)} B, {len(fails)} failures')
for f in fails: print('  FAIL', f)
sys.exit(1 if fails else 0)
