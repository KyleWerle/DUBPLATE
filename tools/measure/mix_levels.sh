#!/usr/bin/env bash
# Render pieces whole and with the kick, the snare and the bass alone, then measure loudness and balance (tools/measure/mix_levels.py).
# Usage: tools/measure/mix_levels.sh OUTDIR [g:i ...]   (after `just emu`; no pieces: every style's ten)
set -euo pipefail
out=$1; shift
pieces=("$@")
if [ ${#pieces[@]} -eq 0 ]; then
    styles=$(sed -n 's/^#define EN_NGENRE \([0-9]*\).*/\1/p' firmware/src/dsp/amb.h)
    for ((g = 0; g < styles; g++)); do for i in 0 1 2 3 4 5 6 7 8 9; do pieces+=("$g:$i"); done; done
fi
rm -rf "$out"; mkdir -p "$out/mix" "$out/kick" "$out/snare" "$out/bass"
node tests/dark/render_wav.mjs build/emu/amb.wasm "$out/mix" 30 "${pieces[@]}" >/dev/null &
node tests/dark/render_wav.mjs build/emu/amb.wasm "$out/kick" 30 --solo=1 "${pieces[@]}" >/dev/null &
node tests/dark/render_wav.mjs build/emu/amb.wasm "$out/snare" 30 --solo=4 "${pieces[@]}" >/dev/null &
node tests/dark/render_wav.mjs build/emu/amb.wasm "$out/bass" 30 --solo=16 "${pieces[@]}" >/dev/null &
wait
py -3.11 tools/measure/mix_levels.py "$out"
