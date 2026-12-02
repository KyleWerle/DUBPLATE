#!/bin/sh
# Build the emulator from the working copy's changes without touching build/emu (another render may be using it):
# a temporary worktree at HEAD, the working copy's diff applied, built, copied to OUT. Run in WSL:
#   sh tools/dev/emu_worktree.sh OUT.wasm
set -e
export PATH="$HOME/wasi-sdk-25.0-x86_64-linux/bin:$PATH"
cd "$(dirname "$0")/../.."
OUT="$(realpath -m "$1")"
TREE="$(mktemp -d)"
git worktree add -q --detach "$TREE" HEAD
git diff HEAD | (cd "$TREE" && git apply --allow-empty)
(cd "$TREE" && web/emu/build_clang.sh >/dev/null 2>&1)
mkdir -p "$(dirname "$OUT")"
cp "$TREE/build/emu/amb.wasm" "$OUT"
git worktree remove --force "$TREE"
echo "$OUT"
