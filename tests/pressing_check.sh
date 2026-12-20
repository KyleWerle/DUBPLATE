#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The pressing (app/wander.c), on the host: tests/scenarios/pressing.amb run three ways.
#   twice on root 5: the same render after the power-on and the same FLIP
#   with root 6 from the last power-on (another day, another root): piece 1 loads with its own pressing, so the 64 bars after
#   the power-on are sample-identical to root 5's; FLIP climbs from the session's root, so it lands elsewhere
# It also says how far the two loads in one session play the same notes (tools/measure/midi_replay.py); that is not a check.
# Needs build/host/amb_host (host/build_host.sh).
set -e
cd "$(dirname "$0")/.."
out=build/pressing
sc=tests/scenarios/pressing.amb
rm -rf "$out"
mkdir -p "$out/a" "$out/b" "$out/c"
sed 's/^seed 3$/seed 3\nroot 6/' "$sc" > "$out/root6.amb"
build/host/amb_host "$sc" "$out/a" > "$out/a.log"
build/host/amb_host "$sc" "$out/b" > "$out/b.log"
build/host/amb_host "$out/root6.amb" "$out/c" > "$out/c.log"
sig() { sed -n 's/^  ok flipsig == \([0-9]*\).*/\1/p' "$out/$1.log" | tail -1; }
fail=0
check() { if eval "$2"; then echo "  ok   $1"; else echo "  FAIL $1"; fail=1; fi; }
check "the scenario's own expectations" '! grep -q FAIL "$out/a.log" && ! grep -q FAIL "$out/c.log"'
check "one root twice: the same render and FLIP ($(sig a))" 'cmp -s "$out/a/boot.wav" "$out/b/boot.wav" && [ -n "$(sig a)" ] && [ "$(sig a)" = "$(sig b)" ]'
check "another root: the saved piece plays the same 64 bars" 'cmp -s "$out/a/boot.wav" "$out/c/boot.wav"'
check "another root: FLIP lands elsewhere ($(sig c))" '[ -n "$(sig c)" ] && [ "$(sig a)" != "$(sig c)" ]'
echo "  (in one session, load one against load two: $(python3 tools/measure/midi_replay.py "$out/a/midi_out.txt" 1 2))"
exit $fail
