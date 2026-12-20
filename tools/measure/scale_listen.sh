#!/usr/bin/env bash
# The microtonal scales' listen set: pieces' progressions in their own mode and in Just maj, Septimal and Rast, and a style mix
# from a piece in Just min into the next style's twelve-tone piece; one WAV each in build/listen/scales/. Run from WSL in the
# repo root after host/build_host.sh.
#   tools/measure/scale_listen.sh [SECONDS] [G:I ...]   (default: 75 s of ATMOS A01, DAYBREAK Y01, ROOTS R01)
set -e
secs=${1:-75}
shift || true
pieces=${*:-6:0 8:0 9:0}
out=build/listen/scales
mkdir -p "$out"
last=24                                  # Pelog: the Scale knob stops there
scene() {                                # piece G I, the scale knob DOWN steps back from the last (none: its own mode), recording WAV
    local g=$1 i=$2 down=$3 wav=$4
    echo "seed 0"; echo "wait 3000"; echo "dj 0"; echo "pick $g $i"; echo "wait 500"; echo "expect playing 1"
    if [ -n "$down" ]; then
        echo "tap GLO"; echo "wait 100"; echo "spin K2 100"; echo "spin K2 -$down"; echo "expect par72 $((last - down))"; echo "tap HOME"
    fi
    echo "wait 1000"; echo "expect view 0"; echo "wav $wav"
}
for p in $pieces; do
    g=${p%:*}; i=${p#*:}
    for s in own:"" justmaj:6 septimal:4 rast:3; do
        name=${s%%:*}; down=${s#*:}
        sc="$out/p${g}_${i}_$name.amb"
        { scene "$g" "$i" "$down" "p${g}_${i}_$name.wav"; echo "wait $((secs * 1000))"; echo "wavstop"; } > "$sc"
        build/host/amb_host "$sc" "$out" > "${sc%.amb}.log" 2>&1 || echo "$sc failed: $(tail -1 "${sc%.amb}.log")"
    done
done
sc="$out/mix_justmin.amb"                # ATMOS A01 in Just min half a minute, then STYLE one click right and the mix through
{ scene 6 0 5 mix_justmin.wav; echo "wait 30000"; echo "spin K4 1"; echo "wait 2000"; echo "expect mixing >0"; echo "wait 118000"; echo "wavstop"; } > "$sc"
build/host/amb_host "$sc" "$out" > "${sc%.amb}.log" 2>&1 || echo "$sc failed: $(tail -1 "${sc%.amb}.log")"
ls "$out"/*.wav
