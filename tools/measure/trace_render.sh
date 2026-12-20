#!/usr/bin/env bash
# TRACE's ten pieces, each in its own engine and in parallel, the first 4 s cut (the style before's tails): build/trace/T01.wav ..
#   bash tools/measure/trace_render.sh [SECONDS] [OUT] [PIECE ...]   (pieces 1-10, default all; SECONDS kept)
secs=${1:-60}; out=${2:-build/trace}; shift 2 2>/dev/null
pieces=${*:-1 2 3 4 5 6 7 8 9 10}
mkdir -p "$out"
for p in $pieces; do
    ( d=$(mktemp -d); f="$out/T$(printf %02d "$p").wav"
      node tests/dark/render_wav.mjs build/emu/amb.wasm "$d" "$((secs + 4))" "11:$((p - 1))" >/dev/null &&
      py -3.11 -c "import sys,soundfile as sf; x,sr=sf.read(sys.argv[1]); sf.write(sys.argv[2], x[4*sr:], sr, subtype='PCM_16')" "$d"/*.wav "$f"
      rm -rf "$d" ) &
done
wait
