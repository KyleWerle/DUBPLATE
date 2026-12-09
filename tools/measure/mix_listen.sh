#!/usr/bin/env bash
# The mixing listen set: the auto-DJ's set in a few styles (LENGTH 16 BARS, Pieces MID), long enough for two mixes or more each,
# one WAV a style in build/listen/mix/, then styles.wav, six style mixes by hand (mix_styles.amb). Run from WSL in the repo root after host/build_host.sh.
#   tools/measure/mix_listen.sh [SECONDS] [STYLE ...]   (styles by index: 0 HEAVY, 2 GHOST, 8 DAYBREAK, 10 UPDRAFT by default)
set -e
secs=${1:-420}
shift || true
styles=${*:-0 2 8 10}
out=build/listen/mix
mkdir -p "$out"
for g in $styles; do
    sc="$out/set_$g.amb"
    cat > "$sc" <<EOF
seed 0
wait 3000
adv 1
pick $g 0
wait 500
tap HOME
wait 900
spin K2 -4
spin K2 1
press HOME
wait 900
release HOME
wait 100
turn SELECT -1
wait 100
spin K1 2
tap HOME
wait 300
dj 1
wav set_$g.wav
$(for i in $(seq 1 $((secs / 30))); do printf 'wait 30000\nexpect piece >-1\n'; done)
wavstop
EOF
    build/host/amb_host "$sc" "$out" > "$out/set_$g.log" 2>&1 || true
    echo "$out/set_$g.wav: the piece every 30 s: $(sed -n 's/^  ok piece == \([0-9]*\).*/\1/p' "$out/set_$g.log" | tr '\n' ' ')"
done
build/host/amb_host tools/measure/mix_styles.amb "$out" > "$out/styles.log" 2>&1 || true
echo "$out/styles.wav: the styles landed: $(sed -n 's/^  ok genre == \([0-9]*\).*/\1/p' "$out/styles.log" | tr '\n' ' ')"
