#!/bin/sh
# Build the browser emulator at another revision, for before/after renders: build/emu_at/REV/amb.wasm. Run in WSL:
#   sh tools/dev/emu_at.sh REV
set -e
export PATH="$HOME/wasi-sdk-25.0-x86_64-linux/bin:$PATH"
cd "$(dirname "$0")/../.."
REV="$1"
OUT="$(pwd)/build/emu_at/$REV"
TREE="$(mktemp -d)"
git worktree add -q --detach "$TREE" "$REV"
(cd "$TREE" && web/emu/build_clang.sh >/dev/null 2>&1)
mkdir -p "$OUT"
cp "$TREE/build/emu/amb.wasm" "$OUT/amb.wasm"
git worktree remove --force "$TREE"
echo "$OUT/amb.wasm"
