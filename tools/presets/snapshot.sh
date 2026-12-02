#!/bin/sh
# Build the three outputs a preset change reaches and copy them into DIR (run in WSL from the repo root):
# the host engine object, the emulator's WebAssembly module and the FM-1 package. Two snapshots compared
# byte for byte prove that a change to how the presets are written left every value as it was.
set -e
dir=$1
mkdir -p "$dir"
cc -O2 -ffp-contract=off -std=c99 -DEN_HOST -Ifirmware/src/dsp -c firmware/src/dsp/amb.c -o "$dir/amb.o"
web/emu/build_clang.sh > /dev/null 2>&1
cp build/emu/amb.wasm "$dir/"
./build.sh > /dev/null 2>&1
cp build/amb.fwsc "$dir/"
ls -l "$dir" | tail -n +2
