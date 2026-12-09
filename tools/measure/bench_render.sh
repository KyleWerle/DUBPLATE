#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Builds a git revision's engine and the working copy's as the emulator is built, for tools/measure/bench_render.mjs to time
# (just bench REV). A change's cost on the unit follows the host time only roughly; telemetry is the real measure.
#   tools/measure/bench_render.sh [REV=HEAD]     (in WSL)  ->  build/bench/old.wasm (REV), build/bench/new.wasm (working copy)
set -e
cd "$(dirname "$0")/../.."
REV=${1:-HEAD}
mkdir -p build/bench build/gen
[ -f build/gen/felucca_font.h ] || python3 tools/gen_font.py build/gen/felucca_font.h >/dev/null
rm -rf build/bench/old && mkdir -p build/bench/old
git archive "$REV" firmware/src/dsp | tar -x -C build/bench/old   # the whole engine: amb.c and every file it includes
for v in old new; do
    dsp=firmware/src/dsp
    [ $v = old ] && dsp=build/bench/old/firmware/src/dsp
    clang --target=wasm32 -O2 -ffp-contract=off -std=gnu99 -nostdlib -ffreestanding -w \
        -DEN_HOST -DEN_WEB "-DEN_VERSION=\"DEV\"" \
        -Iweb/emu/shim -I$dsp -Ifirmware/src -Ibuild/gen \
        -Wl,--no-entry -Wl,--export-dynamic -Wl,--initial-memory=33554432 -Wl,-z,stack-size=1048576 \
        -o build/bench/$v.wasm web/emu/amb_web.c $dsp/amb.c web/emu/shim/libc.c
done
echo "bench: build/bench/old.wasm ($REV), build/bench/new.wasm (working copy)"
