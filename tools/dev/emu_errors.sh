#!/bin/sh
# Build the emulator and print its errors and warnings in full (WSL, from the repo root):
#   wsl -d Ubuntu -- sh tools/dev/emu_errors.sh
export PATH="$HOME/wasi-sdk-25.0-x86_64-linux/bin:$PATH"
cd "$(dirname "$0")/../.." && web/emu/build_clang.sh 2>&1 | grep -E "error|warning" | head -40
