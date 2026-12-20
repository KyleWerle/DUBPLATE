# DUBPLATE builds run in WSL Ubuntu: the JieLi toolchain is Linux x86-64 only.
# The emulator uses wasi-sdk's clang (wasm32 target) from ~/wasi-sdk-25.0-x86_64-linux.
set shell := ["bash", "-c"]
set windows-shell := ["bash", "-c"]

wsl := "MSYS_NO_PATHCONV=1 wsl -d Ubuntu --"
# the repo as WSL sees it (E:/x/y is /mnt/e/x/y): the recipes work from any checkout or worktree
here := "/mnt/" + lowercase(replace_regex(justfile_directory(), '^([A-Za-z]):.*$', '$1')) + replace_regex(replace(justfile_directory(), '\', '/'), '^[A-Za-z]:', '')
env := "export JIELI_TOOLCHAIN=~/.jieli/toolchain AC79_SDK=~/fw-AC79_AIoT_SDK PATH=\\$HOME/wasi-sdk-25.0-x86_64-linux/bin:\\$PATH"

# Build the FM-1 package: build/amb.fwsc
build:
    {{wsl}} bash -c '{{env}} && cd {{here}} && ./build.sh 2>&1 | tail -6' | tr -d '\r'

# Build the FM-1 package with the power-on entropy readings (F0 7D 50 5C), a diagnostic for test units only
build-entropy:
    {{wsl}} bash -c '{{env}} && export EN_ENTROPY=1 && cd {{here}} && ./build.sh 2>&1 | tail -6' | tr -d '\r'

# On a unit running a build-entropy package: this boot's power-on readings onto telemetry/entropy.csv (run once after each power-on)
entropy:
    py -3.11 tools/fm1log.py --entropy --port FM-1

# Build the FM-1 package with the panel test hook (the computer turns knobs and taps buttons over USB): for unit tests only;
# install a plain `just build` again when the tests are done
build-test:
    {{wsl}} bash -c '{{env}} && export EN_PANEL_TEST=1 && cd {{here}} && ./build.sh 2>&1 | tail -6' | tr -d '\r'

# On a unit running a build-test package: the Bass page's cutoff and resonance still, swept fast, still; telemetry by phase (style 2: GHOST)
sweep style="2":
    py -3.11 tools/fm1log.py --port FM-1 --sweep --style {{style}}

# On a unit running a build-test package: AUTO-DJ on for MINUTES in a style, telemetry and the heaviest frames by stage
djrun style="2" minutes="4" page="":
    py -3.11 tools/fm1log.py --port FM-1 --dj {{minutes}} --style {{style}} {{ if page == "bass" { "--bass" } else { "" } }}

# On a unit running a build-test package, the composer on and the Play screen up: MIXES style mixes, STYLE one click right
# each, the load of each mix against the styles alone (hands off the pages: knob 4 is STYLE only on Play)
stylemix mixes="11":
    py -3.11 tools/fm1log.py --port FM-1 --stylemix {{mixes}}

# Build the firmware and print every compiler warning and error (the build's tail hides them)
build-warnings:
    {{wsl}} bash -c '{{env}} && cd {{here}} && (./build.sh 2>&1 | grep -iE "warning|error" || echo "no warnings")' | tr -d '\r'

# Build the browser emulator: build/emu/
emu:
    {{wsl}} bash -c '{{env}} && cd {{here}} && web/emu/build_clang.sh 2>&1 | tail -3' | tr -d '\r'

# Build the emulator and print its errors and warnings in full
emu-errors:
    {{wsl}} sh {{here}}/tools/dev/emu_errors.sh | tr -d '\r'

# Check presets/styles/*.toml and write firmware/src/resources/dk_styles.h and docs/PRESETS.md from them
presets:
    py -3.11 tools/presets/gen.py

# Set keys of the styles' files and regenerate: `just set E03:bass_sound=Square,bass_level=90 GRIME:bass.width_pct=40`
set +edits:
    py -3.11 tools/presets/set.py {{edits}}

# One style's every value with what it means (NAME: e.g. GRIME; --full: each meaning whole)
style name *flags:
    py -3.11 tools/presets/style.py {{name}} {{flags}}

# Build the host engine, the emulator and the FM-1 package into DIR, to compare two snapshots byte for byte
presets-snapshot dir:
    {{wsl}} bash -c '{{env}} && cd {{here}} && sh tools/presets/snapshot.sh {{dir}}' | tr -d ''

# Build the emulator from the working copy into OUT, off to the side: build/emu stays as it is (for A/B renders while another render runs)
emu-wt out:
    {{wsl}} sh {{here}}/tools/dev/emu_worktree.sh {{out}} | tr -d '\r'

# Build the emulator at a revision: build/emu_at/REV/amb.wasm
emu-at rev:
    {{wsl}} sh {{here}}/tools/dev/emu_at.sh {{rev}} | tr -d '\r'

# Host render time, a revision's engine against the working copy's, full mix (default: GHOST's first piece, 60 s, best of 3)
bench rev="HEAD" secs="60" runs="3" pieces="2:0":
    {{wsl}} bash -c '{{env}} && cd {{here}} && sh tools/measure/bench_render.sh {{rev}}' | tr -d '\r'
    node tools/measure/bench_render.mjs {{secs}} {{runs}} {{pieces}}

# Build one self-contained HTML page of the emulator: build/DUBPLATE.html
page: emu
    {{wsl}} bash -c '{{env}} && cd {{here}} && python3 tools/make_standalone.py build/emu build/DUBPLATE.html 2>&1 | tail -3' | tr -d '\r'

# Build the host simulator and run the unit tests and scenarios: the failing and skipped steps by name, then the counts (logs in build/host/)
test:
    py -3.11 tools/presets/gen.py --check
    {{wsl}} bash -c '{{env}} && cd {{here}} && tests/run_tests.sh 2>&1 | grep -E "^  (FAIL|skip)|^(steps|scenarios):|all tests passed|TESTS FAILED"' | tr -d '\r'

# The engine's unit tests alone (tests/host/amb_test.c), with the suite's flags: failures and the count
test-amb:
    {{wsl}} bash -c '{{env}} && cd {{here}} && mkdir -p build/host && cc -O2 -ffp-contract=off -std=c99 -Wall -Wextra -Wdouble-promotion -Werror -DEN_HOST -Ifirmware/src/dsp -o build/host/amb_test tests/host/amb_test.c firmware/src/dsp/amb.c -lm && build/host/amb_test 2>&1 | grep -E "FAIL|DRILL|passed|failed" | head -20' | tr -d '\r'

# The copy pad's tests alone (tests/host/copy_test.c): the levels, the floor, the pump, a piece with them on
test-copy:
    {{wsl}} bash -c '{{env}} && cd {{here}} && mkdir -p build/host && cc -O2 -ffp-contract=off -std=c99 -Wall -Wextra -Werror -DEN_HOST -Ifirmware/src/dsp -o build/host/copy_test tests/host/copy_test.c firmware/src/dsp/amb.c -lm && build/host/copy_test' | tr -d '\r'

# The outside clock's tests alone (tests/host/sync_test.c): a jittered master against the grid, starts, stops, the Sync setting
test-sync:
    {{wsl}} bash -c '{{env}} && cd {{here}} && mkdir -p build/host && cc -O2 -ffp-contract=off -std=c99 -Wall -Wextra -Wdouble-promotion -Werror -DEN_HOST -Ifirmware/src/dsp -o build/host/sync_test tests/host/sync_test.c -lm && build/host/sync_test' | tr -d '\r'

# A release: tools/release.sh in WSL (a clean tree, the package, the tests with the update path on that package, the emulator,
# the manifest), then the checks that need node on the same package and emulator, then the tag (tools/release_tag.sh).
# FLAGS: --no-tests, --dirty (a trial run; neither is tagged)
release VERSION *FLAGS:
    set -o pipefail; {{wsl}} bash -c '{{env}} && cd {{here}} && tools/release.sh {{VERSION}} {{FLAGS}}' | tr -d '\r'
    PKG=build/DUBPLATE-{{VERSION}}.fwsc REQUIRE_NODE=1 py -3.11 -I tests/install_test.py
    node tests/web_ota_test.mjs
    node tests/host/emu_test.mjs build/emu/amb.wasm
    sh tools/release_tag.sh {{VERSION}}

# The tests that need node, which runs on Windows only: the installer page's messages, the browser build, the web voices
test-web:
    node tests/web_syx_test.js | grep -E "FAIL|: ok"
    node tests/web_ota_test.mjs | grep -E "FAIL|passed"
    node tests/web_backup_test.js | grep -E "FAIL|: ok"
    {{wsl}} bash -c '{{env}} && cd {{here}} && sh web/emu/build_clang.sh >/dev/null && mkdir -p build/host && cc -O1 -std=c99 -DEN_HOST -Ifirmware/src/dsp -o build/host/gvoice tests/host/gvoice.c firmware/src/dsp/amb.c -lm && build/host/gvoice > build/host/voices.json' | tr -d '\r'
    node tests/host/emu_test.mjs build/emu/amb.wasm
    node tests/web_voice_test.js build/host/voices.json | tail -3
    mkdir -p build/dark && node tests/dark/render_all.mjs build/emu/amb.wasm build/dark/render_stats.json 6 | head -1
    py -3.11 -I tests/dark/test_audio.py build/dark/render_stats.json

# Build the host simulator and run only the named scenarios, in parallel (none named: every scenario, no unit tests)
scen *names:
    {{wsl}} bash -c '{{env}} && cd {{here}} && sh host/build_host.sh >/dev/null && sh tools/dev/run_scenarios.sh {{names}} 2>&1 | grep -v "^  ok" | tail -30; echo done' | tr -d '\r'

# Run the tests and write the failing ones' names to build/failing_NAME.txt, then compare it with another list
failing name="now" against="wob":
    {{wsl}} bash -c '{{env}} && cd {{here}} && tests/run_tests.sh 2>&1' | tr -d '\r' | sed -n 's/^  FAIL \([^ ]*\).*/\1/p' | sort > build/failing_{{name}}.txt
    @echo "$(wc -l < build/failing_{{name}}.txt) failing; new against {{against}}:"; comm -13 <(sort build/failing_{{against}}.txt) build/failing_{{name}}.txt; echo "fixed against {{against}}:"; comm -23 <(sort build/failing_{{against}}.txt) build/failing_{{name}}.txt

# Dump every factory recipe and check the styles against each other
recipes:
    {{wsl}} bash -c '{{env}} && cd {{here}} && tests/dark/run_dark_tests.sh --no-browser 2>&1 | tail -30' | tr -d '\r'

# Hunt for a silent engine: random play (style and piece changes, sections, fills, effect keys, SAVE, stop and start) on one
# seed per job, MINUTES each, all jobs at once; logs in build/fuzz/. Seed 16 for 60 min with --updraft is the filter-glide
# regression. Flags pass on (tests/dark/fuzz_silence.mjs: --updraft, --all, --hybrid, --trace S, --solo-at S MASK, --pars-at S)
fuzz minutes="30" seeds="1 2 3 4" *flags: emu
    mkdir -p build/fuzz
    for s in {{seeds}}; do node tests/dark/fuzz_silence.mjs build/emu/amb.wasm {{minutes}} $s {{flags}} > build/fuzz/seed$s.log 2>&1 & done; wait
    grep -hv "min clean" build/fuzz/seed*.log | grep -E "^seed" || true

# Render a 40 s demo of each style's first piece (and any g:i pieces named) to build/demos/
demos *pieces: emu
    node tests/dark/render_wav.mjs build/emu/amb.wasm build/demos 40 {{pieces}}

# FOG PIANO and the steady tone: their test's curves, and the listen renders in build/listen/piano/ (a velocity sweep, a sparse phrase with steady tones)
piano-listen:
    {{wsl}} bash -c 'cd {{here}} && mkdir -p build/host build/listen/piano && cc -O2 -ffp-contract=off -std=c99 -Wall -Wextra -DEN_HOST -Ifirmware/src/dsp -o build/host/felt_test tests/host/felt_test.c -lm && build/host/felt_test build/listen/piano' | tr -d '\r'

# How far under the mix each piece's pluck sits (style:piece ...): the RMS of the whole and of the pluck alone
pluck-mix *pieces: emu
    bash tools/measure/pluck_vs_mix.sh build/pluckmix {{pieces}}

# Each bass sound's loudness in every piece of every style, written into each style's bass.loudness_db (a long run: 100 pieces)
bass-loud: emu
    for g in 0 1 2 3 4 5 6 7 8 9; do for i in 0 1 2 3 4 5 6 7 8 9; do node tests/dark/render_bass_loud.mjs build/emu/amb.wasm build/bassloud/t_${g}_$i $g:$i >/dev/null & done; wait; done
    py -3.11 tools/measure/bass_loud.py --write build/bassloud/t_0 build/bassloud/t_1 build/bassloud/t_2 build/bassloud/t_3 build/bassloud/t_4 build/bassloud/t_5 build/bassloud/t_6 build/bassloud/t_7 build/bassloud/t_8 build/bassloud/t_9

# The bass level of a piece with other sounds swapped in, against its own (g:i:sound,sound ...): a swap should stay within 2 dB
swap-levels *cases: emu
    bash tools/measure/swap_levels.sh build/emu/amb.wasm build/swaplevels {{cases}}

# Render pieces from two engines and say which are sample-identical (default: every style's first piece, 40 s)
# Print a style's ten slots' core drums, the pattern each piece's index gives it (STYLE: 0 HEAVY .. 9 ROOTS)
slot-drums style:
    {{wsl}} bash -c '{{env}} && cd {{here}} && mkdir -p build/host && cc -O1 -std=c99 -DEN_HOST -Ifirmware/src/dsp -o build/host/slot_drums tools/dev/slot_drums.c firmware/src/dsp/amb.c -lm && build/host/slot_drums {{style}}' | tr -d '\r'

same before after *pieces:
    bash tools/measure/ab_identical.sh {{before}} {{after}} build/same 40 {{pieces}}

# Shoot the screens from two emulators (BEFORE.wasm AFTER.wasm) and say which frames differ (default pieces: 0:0 6:3)
same-screens before after *pieces:
    bash tools/measure/screens_identical.sh {{before}} {{after}} build/same-screens {{pieces}}

# Run one host-simulator scenario: tests/scenarios/<name>.amb, output in build/scenarios/<name>/
scenario name:
    {{wsl}} bash -c 'cd {{here}} && mkdir -p build/scenarios/{{name}} && host/build_host.sh >/dev/null 2>&1 && build/host/amb_host tests/scenarios/{{name}}.amb build/scenarios/{{name}} 2>&1 | tail -3' | tr -d '\r'

# The auto-DJ in the host, twenty minutes on a fresh unit and ten mixing piece to piece: each frame where the route moves a station other
# than a bar nearer on a bar line
routecheck:
    {{wsl}} bash -c 'cd {{here}} && mkdir -p build/scenarios/route_dj build/scenarios/route_mix && host/build_host.sh >/dev/null 2>&1 && build/host/amb_host tools/measure/route_dj.amb build/scenarios/route_dj 2>&1 | tail -1 && build/host/amb_host tools/measure/route_mix.amb build/scenarios/route_mix 2>&1 | tail -1' | tr -d '\r'
    py -3.11 tools/route_check.py build/route_dj.txt | tail -20
    py -3.11 tools/route_check.py build/route_mix.txt | tail -20

# TRACE's listen set in the host: each piece SECS long with the auto-DJ on, GHOST into TRACE and TRACE into DAYBREAK: build/listen/trace/.
# MAIN: a checkout to copy the WAVs to as well (its build/listen/trace/), as a worktree's set goes to the main one
trace-listen secs="150" main="":
    {{wsl}} bash -c 'cd {{here}} && host/build_host.sh >/dev/null 2>&1 && bash tools/measure/trace_listen.sh {{secs}}' | tr -d '\r'
    {{ if main != "" { "mkdir -p " + main + "/build/listen/trace && cp build/listen/trace/*.wav " + main + "/build/listen/trace/" } else { "true" } }}

# TRACE's ten pieces, 60 s each, each in its own engine: build/trace/T01.wav ..
trace-render secs="60": emu
    bash tools/measure/trace_render.sh {{secs}} build/trace

# The microtonal scales' listen set in the host: pieces in their own mode, Just maj, Septimal and Rast, and a mix out of Just min
# (G:I pieces, default ATMOS A01, DAYBREAK Y01, ROOTS R01): build/listen/scales/
scale-listen secs="75" *pieces:
    {{wsl}} bash -c 'cd {{here}} && host/build_host.sh >/dev/null 2>&1 && bash tools/measure/scale_listen.sh {{secs}} {{pieces}}' | tr -d '\r'

# How a scenario's break moves bar to bar (ghosts a bar, bars that differ, different bars in 32), after its run by `just scenario`
vary name bpm skip="0" bars="64":
    py -3.11 tools/measure/bar_variety.py build/scenarios/{{name}}/midi_out.txt {{bpm}} {{skip}} {{bars}}

# Screenshot the real UI of piece g:i (ATMOS's first by default), stopped then playing: build/shots/<g_i>/sheet.png
shots sel="6:0" n="8" every="500": emu
    node tests/dark/shot_screen.mjs build/emu/amb.wasm build/shots/{{replace(sel, ":", "_")}} {{sel}} {{n}} {{every}}
    py -3.11 tools/art/shot_sheet.py build/shots/{{replace(sel, ":", "_")}}/sheet.png 3 2 build/shots/{{replace(sel, ":", "_")}}/*.ppm

# Screenshot the manual's screens (HEAVY H01: Play, the cue and its mix, the style picker, the SAVE map, FLIP, a take, SETTINGS): build/docshots/*.png,
# to copy over docs/img/screen-*.png
docshots: emu
    node tests/dark/shot_docs.mjs build/emu/amb.wasm build/docshots
    py -3.11 tools/art/ppm_png.py build/docshots
# Make DUBPLATE's logo files from the drawings (assets/branding): web/img/ (the SVGs, the favicon), docs/card.png, the pages' inline logos
brand:
    py -3.11 tools/art/brand.py

# Write the boot card's picture (assets/startup: needle-plate.png, needle-NN.png) as firmware/src/resources/boot_data.h
bootart:
    py -3.11 tools/art/boot_art.py assets/startup firmware/src/resources/boot_data.h

# Screenshot the boot card across its time in each style's piece named: build/bootshots/sheet.png
bootshots *sels="0:0 5:0": emu
    rm -rf build/bootshots
    node tests/dark/shot_boot.mjs build/emu/amb.wasm build/bootshots {{sels}}
    py -3.11 tools/art/shot_sheet.py build/bootshots/sheet.png 6 2 build/bootshots/*.ppm

# Screenshot the main screens in a font set (dubplate, or one added to try): build/fontshots/<set>_<g_i>/; the emulator is rebuilt in the default set after
fontshots set="dubplate" sel="6:0":
    py -3.11 tools/art/dp_font.py
    rm -f build/gen/felucca_font.h
    {{wsl}} bash -c '{{env}} && cd {{here}} && mkdir -p build/gen && DP_FONTSET={{set}} python3 tools/gen_font.py build/gen/felucca_font.h | tail -1 && web/emu/build_clang.sh 2>&1 | tail -1' | tr -d '\r'
    node tests/dark/shot_tour.mjs build/emu/amb.wasm build/fontshots/{{set}}_{{replace(sel, ":", "_")}} {{sel}}
    rm -f build/gen/felucca_font.h
    just emu
    py -3.11 tools/art/shot_sheet.py build/fontshots/{{set}}_{{replace(sel, ":", "_")}}/sheet.png 3 3 build/fontshots/{{set}}_{{replace(sel, ":", "_")}}/*.ppm
