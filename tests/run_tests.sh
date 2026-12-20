#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# DUBPLATE host tests: the maths, the platform pieces kept from Felucca / X0X, the instrument, and the
# whole firmware app in the simulator (tests/scenarios/*.amb: UI, chords, rhythm, persistence), with
# screenshots and audio in build/scenarios/.
#   tests/run_tests.sh
set -u
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
FAIL=0
NOK=0
NFAIL=0
OUT=build/host
mkdir -p "$OUT" build/scenarios
run() {
    name="$1"; shift
    if "$@" > "$OUT/$name.log" 2>&1; then
        echo "  ok   $name"
        NOK=$((NOK + 1))
    else
        echo "  FAIL $name (see $OUT/$name.log)"
        tail -15 "$OUT/$name.log" | sed 's/^/       /'
        FAIL=1
        NFAIL=$((NFAIL + 1))
    fi
}
skip() { echo "  skip $1 ($2)"; }
HAVE_NODE=0
command -v node >/dev/null 2>&1 && HAVE_NODE=1
run fastmath sh -c "$CC -O2 -ffp-contract=off -Wall -Wextra -Werror -o $OUT/fastmath_test tests/host/fastmath_test.c -lm && $OUT/fastmath_test"
run encoder sh -c "$CC -O2 -w -Ifirmware/hal -o $OUT/encoder_test tests/host/encoder_test.c && $OUT/encoder_test"
run uac sh -c "$CC -O2 -w -Ifirmware/src -Ifirmware/hal -o $OUT/uac_test tests/host/uac_test.c -lm && $OUT/uac_test"
run trs sh -c "$CC -O2 -w -Ifirmware/src -Ifirmware/hal -o $OUT/trs_test tests/host/trs_test.c && $OUT/trs_test"
run usbmidi sh -c "$CC -O2 -w -Ifirmware/src -Ifirmware/hal -o $OUT/usb_midi_test tests/host/usb_midi_test.c && $OUT/usb_midi_test"
run amb sh -c "$CC -O2 -ffp-contract=off -std=c99 -Wall -Wextra -Wdouble-promotion -Werror -DEN_HOST -Ifirmware/src/dsp \
    -o $OUT/amb_test tests/host/amb_test.c firmware/src/dsp/amb.c -lm && $OUT/amb_test"
run copy sh -c "$CC -O2 -ffp-contract=off -std=c99 -Wall -Wextra -Werror -DEN_HOST -Ifirmware/src/dsp \
    -o $OUT/copy_test tests/host/copy_test.c firmware/src/dsp/amb.c -lm && $OUT/copy_test"
run sync sh -c "$CC -O2 -ffp-contract=off -std=c99 -Wall -Wextra -Wdouble-promotion -Werror -DEN_HOST -Ifirmware/src/dsp \
    -o $OUT/sync_test tests/host/sync_test.c -lm && $OUT/sync_test"
run core2 sh -c "$CC -O2 -ffp-contract=off -std=c11 -Wall -Wextra -DEN_HOST -Ifirmware/src/dsp -o $OUT/core2_test tests/host/core2_test.c firmware/src/dsp/amb.c -lm -pthread && \
    s=\$($OUT/core2_test 0) && d=\$($OUT/core2_test 1) && t=\$($OUT/core2_test 2) && m=\$($OUT/core2_test 3) && $OUT/core2_test 4 && $OUT/core2_test 5 && \
    [ \"\$($OUT/core2_test 0 - 1 | cut -d' ' -f2)\" = \"\$($OUT/core2_test 2 - 1 | cut -d' ' -f2)\" ] && \
    [ \"\$($OUT/core2_test 0 - 2 | cut -d' ' -f2)\" = \"\$($OUT/core2_test 2 - 2 | cut -d' ' -f2)\" ] && \
    [ \"\$($OUT/core2_test 0 | cut -d' ' -f2)\" = \"\$($OUT/core2_test 2 - 0 0 | cut -d' ' -f2)\" ] && \
    [ \"\$($OUT/core2_test 0 | cut -d' ' -f2)\" = \"\$($OUT/core2_test 3 - 0 0 | cut -d' ' -f2)\" ] && \
    [ \"\$($OUT/core2_test 0 | cut -d' ' -f2)\" = \"\$($OUT/core2_test 2 - 0 2 | cut -d' ' -f2)\" ] && \
    [ \"\$($OUT/core2_test 0 | cut -d' ' -f2)\" = \"\$($OUT/core2_test 3 - 0 2 | cut -d' ' -f2)\" ] && \
    [ \"\$($OUT/core2_test 0 | cut -d' ' -f2)\" = \"\$($OUT/core2_test 1 - 0 2 | cut -d' ' -f2)\" ] && \
    [ \"\$($OUT/core2_test 0 | cut -d' ' -f2)\" = \"\$($OUT/core2_test 0 - 0 -1 1 | cut -d' ' -f2)\" ] && \
    [ \"\$($OUT/core2_test 0 - 1 | cut -d' ' -f2)\" = \"\$($OUT/core2_test 0 - 1 -1 1 | cut -d' ' -f2)\" ] && \
    [ \"\${s#* }\" = \"\${d#* }\" ] && [ \"\${s#* }\" = \"\${t#* }\" ] && [ \"\${s#* }\" = \"\${m#* }\" ] && echo \$s \$d \$t \$m"
run felt sh -c "$CC -O2 -ffp-contract=off -std=c99 -Wall -Wextra -Werror -DEN_HOST -Ifirmware/src/dsp -o $OUT/felt_test tests/host/felt_test.c -lm && $OUT/felt_test"
run storage sh -c "$CC -O2 -o $OUT/storage_test tests/storage_test.c && $OUT/storage_test"
if [ $HAVE_NODE = 1 ]; then
    run websyx node tests/web_syx_test.js
    run webbackup node tests/web_backup_test.js
    run webota node tests/web_ota_test.mjs
else
    skip "websyx webbackup webota" "no node in this shell: just test-web"
fi
run dxproto sh -c "$CC -O2 -Wall -Wextra -Werror -o $OUT/dxproto_test tests/host/dxproto_test.c && $OUT/dxproto_test"
run params sh -c "python3 tools/make_params.py"
if [ $HAVE_NODE = 0 ]; then
    skip webvoice "no node in this shell: just test-web"
else
    run webvoice sh -c "$CC -O1 -std=c99 -DEN_HOST -Ifirmware/src/dsp -o $OUT/gvoice tests/host/gvoice.c firmware/src/dsp/amb.c -lm && $OUT/gvoice > $OUT/voices.json && node tests/web_voice_test.js $OUT/voices.json"
fi
# the update path, against the firmware package (Felucca's tests; needs ./build.sh). tools/release.sh sets PKG to the release
# package and RELEASE_TESTS=1, which fails an update test that cannot run instead of skipping it.
PKG="${PKG:-build/amb.fwsc}"
need() {
    if [ "${RELEASE_TESTS:-0}" = 1 ]; then
        echo "  FAIL $1 ($2: a release runs every update test)"
        FAIL=1
        NFAIL=$((NFAIL + 1))
    else
        skip "$1" "$2"
    fi
}
if [ -f "$PKG" ]; then
    run ota-entry sh -c "$CC -o $OUT/ota_test tests/ota_test.c && $OUT/ota_test $PKG"
    if [ -z "${AC79_SDK:-}" ]; then
        need update-loader "needs AC79_SDK, as the build"
    else
    run update-loader sh -c "head -c 100000 build/amb.bin > $OUT/old_app.bin && \
        python3 tools/fm1pkg_make.py $OUT/old_app.bin build/loader/ota.bin $OUT/old.fwsc >/dev/null && \
        $CC -o $OUT/ldr_test tests/ldr_test.c && $OUT/ldr_test $OUT/old.fwsc $PKG"
    fi
    run installer env PKG="$PKG" python3 tests/install_test.py
else
    need update-path "no $PKG: run ./build.sh"
fi
run host-build sh host/build_host.sh
if [ $HAVE_NODE = 1 ] && command -v clang >/dev/null 2>&1; then
    run emu sh -c "sh web/emu/build_clang.sh >/dev/null && node tests/host/emu_test.mjs build/emu/amb.wasm"
else
    skip emu "needs node and wasi clang: just test-web"
fi
sh tools/dev/run_scenarios.sh || FAIL=1
run roots sh tests/root_check.sh
run pressings sh tests/pressing_check.sh
echo "steps: $NOK ok, $NFAIL FAIL (the scenarios have their own count above)"
[ $FAIL -eq 0 ] && echo "all tests passed" || echo "TESTS FAILED"
exit $FAIL
