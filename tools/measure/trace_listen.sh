#!/usr/bin/env bash
# TRACE's listen set, in the host: each piece SECONDS long with the auto-DJ on (Pieces off, so it stays on the piece; LENGTH 16
# bars, so its builds, drops and fills come), and two style mixes by the STYLE knob: GHOST G01 into TRACE T01, TRACE T03 into
# DAYBREAK, all at the master half up (1024, as tests/dark/render_wav.mjs renders), where the limiter leaves the peaks alone.
# build/listen/trace/. Run from WSL in the repo root after host/build_host.sh.
#   tools/measure/trace_listen.sh [SECONDS=150]
set -e
secs=${1:-150}
out=build/listen/trace
mkdir -p "$out"
for i in 0 1 2 3 4 5 6 7 8 9; do
    n=$(printf 'T%02d' $((i + 1)))
    cat > "$out/$n.amb" <<EOF
seed 0
master 1024
wait 3000
pick 11 $i
wait 300
setui 0 0
setui 1 1
dj 1
wait 3000
wav $n.wav
wait $((secs * 1000))
wavstop
EOF
    build/host/amb_host "$out/$n.amb" "$out" > "$out/$n.log" 2>&1 &
done
mix() {   # mix NAME FROM_STYLE FROM_PIECE KNOB_CLICKS TO_STYLE
    cat > "$out/$1.amb" <<EOF
seed 0
master 1024
wait 3000
dj 0
pick $2 $3
wait 3000
wav $1.wav
wait 60000
spin K4 $4
until genre $5 90000
wait 90000
wavstop
expect genre $5
EOF
    build/host/amb_host "$out/$1.amb" "$out" > "$out/$1.log" 2>&1 &
}
mix mix_ghost_into_trace 2 0 -2 11
mix mix_trace_into_daybreak 11 2 -1 8
wait
for f in "$out"/*.log; do grep -q FAIL "$f" && echo "$f: $(grep FAIL "$f" | head -1)"; done
ls "$out"/*.wav
