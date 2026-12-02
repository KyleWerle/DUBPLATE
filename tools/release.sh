#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# A release build of DUBPLATE, the build machine's half of `just release VERSION`: the editor's parameter data, the manual's page,
# the firmware package, the tests with the update path run on that package, the browser emulator and the release manifest.
#   tools/release.sh VERSION [--no-tests] [--dirty]      e.g. tools/release.sh 1.0.0
#   --no-tests  skip the tests (the manifest says so, and tools/release_tag.sh will not tag it)
#   --dirty     build from a working tree with changes, for a trial run (never tagged)
# Then on Windows: the browser-side checks and the tag (`just release` runs them), and
#   python3 tools/make_pages_site.py VERSION build/site   (the installer, emulator, editor and manual as a static site)
# See BUILDING.md for the toolchain (JIELI_TOOLCHAIN, AC79_SDK), clang with the wasm target and node.
set -eu
cd "$(dirname "$0")/.."
V="${1:?usage: tools/release.sh VERSION [--no-tests] [--dirty]}"
shift
TESTS=1
DIRTY=0
for a in "$@"; do
    case "$a" in
        --no-tests) TESTS=0 ;;
        --dirty) DIRTY=1 ;;
        *) echo "release: unknown option $a"; exit 2 ;;
    esac
done
tree_clean() { [ -z "$(git status --porcelain --untracked-files=no)" ]; }
need_clean() {
    tree_clean || [ $DIRTY = 1 ] || { echo "release: $1 (--dirty builds it anyway, never tagged)"; git status --short --untracked-files=no; exit 1; }
}

need_clean "the working tree has changes: a release is built from a committed source"
python3 tools/make_params.py
python3 tools/manual_html.py
need_clean "the parameter data or the manual's page changed: commit them first"
./build.sh --release "$V"
PKG="build/DUBPLATE-$V.fwsc"
if [ $TESTS = 1 ]; then
    PKG="$PKG" RELEASE_TESTS=1 tests/run_tests.sh || { echo "release: the tests failed"; exit 1; }
fi
EN_VERSION="$V" web/emu/build_clang.sh > build/emu_release.log 2>&1 || {
    tail -20 build/emu_release.log
    echo "release: the emulator build failed (build/emu_release.log)"
    exit 1
}
tail -1 build/emu_release.log
python3 tools/release_manifest.py "$V" "$PKG" --tested $TESTS
