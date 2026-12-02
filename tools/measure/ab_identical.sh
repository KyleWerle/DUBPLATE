#!/usr/bin/env bash
# Render the same pieces from two engines and say which renders are sample-identical.
# Usage: tools/measure/ab_identical.sh BEFORE.wasm AFTER.wasm OUTDIR SECONDS [g:i ...]   (default: every style's first piece)
set -euo pipefail
a=$1; b=$2; out=$3; secs=$4; shift 4
rm -rf "$out"; mkdir -p "$out/a" "$out/b"
node tests/dark/render_wav.mjs "$a" "$out/a" "$secs" "$@" >/dev/null &
node tests/dark/render_wav.mjs "$b" "$out/b" "$secs" "$@" >/dev/null &
wait
for f in "$out"/a/*.wav; do
    n=$(basename "$f")
    if cmp -s "$f" "$out/b/$n"; then echo "same  $n"; else echo "DIFF  $n"; fi
done
