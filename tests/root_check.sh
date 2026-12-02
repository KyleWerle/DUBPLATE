#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The tree of seeds (amb.h), on the host: tests/scenarios/root.amb run four ways.
#   twice on root 5: the renders before and after FLIP and FLIP's landing are the same
#   on root 6: the render differs, and FLIP lands elsewhere
#   on root 5 with FLIP tapped 10 ms later: the render before it is the same; another stir, so FLIP lands elsewhere
# Needs build/host/amb_host (host/build_host.sh).
set -e
cd "$(dirname "$0")/.."
out=build/roots
sc=tests/scenarios/root.amb
rm -rf "$out"
mkdir -p "$out/a" "$out/b" "$out/c" "$out/d"
sed 's/^root 5$/root 6/' "$sc" > "$out/root6.amb"
sed 's/^wait 1500 # before FLIP$/wait 1510/' "$sc" > "$out/later.amb"
build/host/amb_host "$sc" "$out/a" > "$out/a.log"
build/host/amb_host "$sc" "$out/b" > "$out/b.log"
build/host/amb_host "$out/root6.amb" "$out/c" > "$out/c.log"
build/host/amb_host "$out/later.amb" "$out/d" > "$out/d.log"
sig() { sed -n 's/^  ok flipsig == \([0-9]*\).*/\1/p' "$out/$1.log"; }
fail=0
check() { if eval "$2"; then echo "  ok   $1"; else echo "  FAIL $1"; fail=1; fi; }
check "one root twice: the same render" 'cmp -s "$out/a/play.wav" "$out/b/play.wav" && cmp -s "$out/a/flip.wav" "$out/b/flip.wav"'
check "one root twice: the same FLIP ($(sig a))" '[ -n "$(sig a)" ] && [ "$(sig a)" = "$(sig b)" ]'
check "two roots: two renders" '! cmp -s "$out/a/play.wav" "$out/c/play.wav"'
check "two roots: FLIP lands elsewhere ($(sig c))" '[ -n "$(sig c)" ] && [ "$(sig a)" != "$(sig c)" ]'
check "a later tap: the same render before it" 'cmp -s "$out/a/play.wav" "$out/d/play.wav"'
check "a later tap: FLIP lands elsewhere ($(sig d))" '[ -n "$(sig d)" ] && [ "$(sig a)" != "$(sig d)" ]'
exit $fail
