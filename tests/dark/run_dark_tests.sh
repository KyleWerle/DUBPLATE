#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The style checks: build the host tools and the browser engine, then check the factory recipes, the FM voices, the browser
# build and every piece's render. The render needs node (Windows only here: just test-web runs the node tests).
#   tests/dark/run_dark_tests.sh [--no-browser]
set -u
cd "$(dirname "$0")/../.."
FAIL=0; BROWSER=1
for a in "$@"; do case $a in --no-browser) BROWSER=0;; esac; done
mkdir -p build/dark
step() { name=$1; shift; if "$@" > build/dark/$name.log 2>&1; then echo "  ok   $name: $(tail -1 build/dark/$name.log | cut -c1-150)"; else echo "  FAIL $name"; tail -8 build/dark/$name.log | sed 's/^/       /'; FAIL=1; fi; }
step build-host    sh host/build_host.sh
step build-tools   sh tests/dark/build_tools.sh
step build-wasm    sh web/emu/build_clang.sh
step build-html    python3 -I tools/make_standalone.py build/emu build/emu/DUBPLATE.html
step fm-voices     sh -c 'python3 -I tools/gen_dark_fm.py build/dark/fm6_dark_check.h && cmp build/dark/fm6_dark_check.h firmware/src/resources/fm6_dark.h'
step recipes       sh -c 'build/dark/recipe_dump > build/dark/recipes.jsonl && python3 -I tests/dark/test_recipes.py build/dark/recipes.jsonl'
step web-static    python3 -I tests/dark/test_web.py build/emu build/emu/DUBPLATE.html
if command -v node >/dev/null 2>&1; then
    step engine-render sh -c 'node tests/dark/render_all.mjs build/emu/amb.wasm build/dark/render_stats.json 6 && python3 -I tests/dark/test_audio.py build/dark/render_stats.json'
else
    echo "  skip engine-render (no node in this shell)"
fi
[ $BROWSER = 1 ] && step browser python3 tests/dark/browser_test.py build/emu/DUBPLATE.html build/dark/browser.json 700
[ $FAIL = 0 ] && echo "style checks passed" || echo "style checks FAILED"
exit $FAIL
