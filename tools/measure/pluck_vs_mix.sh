#!/usr/bin/env bash
# Render pieces whole and with the pluck alone, and print the RMS of each: how far under the mix the pluck sits.
# Usage: tools/measure/pluck_vs_mix.sh OUTDIR g:i [g:i ...]   (after `just emu`)
set -euo pipefail
out=$1; shift
for piece in "$@"; do
    dir="$out/${piece/:/_}"; rm -rf "$dir"; mkdir -p "$dir/mix" "$dir/pluck"
    node tests/dark/render_wav.mjs build/emu/amb.wasm "$dir/mix" 30 "$piece" >/dev/null
    node tests/dark/render_wav.mjs build/emu/amb.wasm "$dir/pluck" 30 --solo=128 "$piece" >/dev/null
    mix=$(py -3.11 tools/measure/loudness.py "$dir"/mix/*.wav | tail -1 | awk '{print $(NF-2)}')
    pl=$(py -3.11 tools/measure/loudness.py "$dir"/pluck/*.wav | tail -1 | awk '{print $(NF-2)}')
    echo "$piece  mix $mix  pluck $pl"
done
