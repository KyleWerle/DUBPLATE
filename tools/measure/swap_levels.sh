#!/usr/bin/env bash
# The bass level of a piece with other sounds swapped in, against its own, with one engine (tests/dark/render_swap.mjs).
# Usage: tools/measure/swap_levels.sh WASM OUTDIR g:i:sound[,sound...] ...
set -euo pipefail
wasm=$1; out=$2; shift 2
rm -rf "$out"; mkdir -p "$out"
for c in "$@"; do
    IFS=: read -r g i s <<< "$c"
    for v in none ${s//,/ }; do node tests/dark/render_swap.mjs "$wasm" "$out/$g-$i" "$g:$i" "$v" >/dev/null & done
    wait
done
for c in "$@"; do
    IFS=: read -r g i s <<< "$c"
    py -3.11 tools/measure/swap_level.py "$out/$g-$i"/*_home.wav $(ls "$out/$g-$i"/*_to*.wav)
done
