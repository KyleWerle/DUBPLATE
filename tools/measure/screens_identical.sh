#!/usr/bin/env bash
# Shoot the UI's screens from two emulators and say which frames are pixel-identical: the manual's screens, the tour
# of the main screens on each piece given, and the boot card on each piece given.
# Usage: tools/measure/screens_identical.sh BEFORE.wasm AFTER.wasm OUTDIR [g:i ...]   (default: 0:0 6:3)
set -euo pipefail
a=$1; b=$2; out=$3; shift 3
pieces=("$@")
[ ${#pieces[@]} -gt 0 ] || pieces=(0:0 6:3)
rm -rf "$out"; mkdir -p "$out/a" "$out/b"
for v in a b; do
    w=$a; [ $v = b ] && w=$b
    node tests/dark/shot_docs.mjs "$w" "$out/$v/docs" >/dev/null &
    for p in "${pieces[@]}"; do
        node tests/dark/shot_tour.mjs "$w" "$out/$v/tour_${p/:/_}" "$p" >/dev/null &
    done
    node tests/dark/shot_boot.mjs "$w" "$out/$v/boot" "${pieces[@]}" >/dev/null &
done
wait
same=0; diff=0
while IFS= read -r f; do
    r=${f#"$out"/a/}
    if cmp -s "$f" "$out/b/$r"; then same=$((same + 1)); else diff=$((diff + 1)); echo "DIFF  $r"; fi
done < <(find "$out/a" -name '*.ppm' | sort)
echo "screens: $same same, $diff differ"
[ "$diff" -eq 0 ]
