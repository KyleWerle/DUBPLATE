# Building DUBPLATE

DUBPLATE builds on Linux x86-64, or on Windows through WSL: JieLi's toolchain is Linux x86-64 only. On Windows the
`justfile`'s recipes run each build in WSL Ubuntu for you. A build makes:

| File | What |
| --- | --- |
| `build/amb.bin` | the firmware app |
| `build/loader/ota.bin` | the update loader |
| `build/amb.fwsc` | the installable package of a development build (app and loader) |
| `build/DUBPLATE-X.Y.fwsc` | the installable package of a release build |
| `build/emu/` | the browser emulator (WebAssembly) |

## Prerequisites

- Python 3 with Pillow (`pip3 install Pillow`).
- **The JieLi Linux toolchain** (clang 4.0.1 for pi32v2, from JieLi's package server): `tools/get_toolchain.sh` installs it to `~/.jieli/toolchain` (`JIELI_TOOLCHAIN` overrides). With `JIELI_DOCKER=1` each tool runs in a `linux/amd64` `debian:bookworm-slim` container.
- **The JieLi AC79 SDK** (Apache-2.0). The package uses three of its files (`cpu/wl82/tools/uboot.boot`, `cfg_tool.bin`, `cfg/eq_cfg_hw.bin`); they are not part of this tree:

  ```
  git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
  ```

  (`AC79_SDK` overrides the location.)
- A clang with the `wasm32` target for the emulator. The `justfile` uses wasi-sdk's clang from `~/wasi-sdk-25.0-x86_64-linux`.
- Node.js for the web tests, and [just](https://github.com/casey/just) for the recipes.

## Build and test

```
just build                         # a development build: build/amb.fwsc
just emu                           # the browser emulator: build/emu/
just test                          # the unit tests and the scenarios, failures by name
just test-web                      # the tests that need Node (Node runs on Windows)
just scen NAME...                  # only the named scenarios
just shots 6:0                     # screenshots of a piece in the emulator: build/shots/
just release 1.0.0                 # a release: the package, its tests, the emulator, the manifest, the tag
just release 1.0.0 --dirty         # a trial release from a tree with changes (never tagged)
```

`just --list` shows every recipe, including the measuring and render tools. Without `just`, `./build.sh` makes a development build, `./build.sh --release X.Y` a release package, `web/emu/build_clang.sh` the emulator and `tests/run_tests.sh` the tests.

The tests run on the build machine: the maths library against libm, the instrument (`tests/host/amb_test.c`), flash storage, the SysEx protocol and the editor's parameter and DX7 voice code, Felucca's update path against the package, the dual-core job handoff, and the whole app in a simulator (`tests/scenarios/*.amb`), with screenshots and audio in `build/scenarios/`. `host/build_host.sh` builds the simulator alone; `build/host/amb_host SCRIPT OUTDIR` runs one script (the command list is at the top of `host/amb_host.c`), and `just scenario NAME` does both.

The build fails if a soft-double routine is linked (a `double` crept in), and it checks the image, RAM and pool sizes. Build options: `EN_CORE2=0` builds single-core (the reverb on the second core is the default), `EN_CDC=1` adds Felucca's USB serial function, `EN_DIAG=1` adds the status log's timers inside the render's stages. `just build-test` adds the panel test hook and `just build-entropy` the power-on entropy readings: both are for test units only.

## The styles

Each style lives in one file, `presets/styles/<style>.toml`: its name and place on the knob, its base parameters, sound pools, chords, drums, bass, lead, pluck, arrangement, space, FLIP's ranges and its ten pieces, every value under a named key. `docs/PRESETS.md` tells what each key means, and how to change or add a style.

```
just presets                       # check the style files and write firmware/src/resources/dk_styles.h and docs/PRESETS.md
just style GRIME                   # one style's every value with its meaning
just set E03:bass_sound=Square     # set keys (a piece's, or a style's: GRIME:bass.width_pct=40) and regenerate
```

`dk_styles.h` is generated and committed, so a build needs no Python; `just test` fails when it does not match the files.

A release is built from a clean, tagged commit. `just release X.Y` stops when the working tree has changes, builds the package, runs the tests with the update path on that package (a release fails a test that would skip), builds the emulator and writes `build/DUBPLATE-X.Y.json`: the package's identity, size and SHA-256, the source commit, and whether the tree was clean and the tests ran. It tags `vX.Y` only when the manifest says clean and tested and HEAD is still that commit, so each release names the exact source it was built from: <https://github.com/KyleWerle/DUBPLATE/tree/vX.Y>.

## The site

```
python3 tools/make_pages_site.py 1.0.0 build/site
```

This makes the landing page, the installer with the package in it, the emulator, the editor and the manual as a static folder with relative links, for <https://kylewerle.github.io/DUBPLATE/>. `sh tools/publish_pages.sh VERSION` publishes it to the `gh-pages` branch as one fresh commit (in the repository's Settings > Pages, deploy from that branch); any static host works too. It needs the release manifest (`build/DUBPLATE-X.Y.json`) and puts the package's size and SHA-256 into the installer, which checks the download against them before it sends anything to the FM-1. A trial release builds a site with a warning.

The printable quick manual (`docs/QUICK.md`, A4) is made by `python tools/make_quick_manual.py` on Windows, which prints its HTML to `build/quick-manual.pdf` with Microsoft Edge. The site build copies the PDF to the manual's folder when it is there.

## Install

From the [installer page](https://kylewerle.github.io/DUBPLATE/install/), or from the command line (needs `pip3 install mido python-rtmidi`):

```
python3 tools/fm1_install.py build/DUBPLATE-1.0.0.fwsc
python3 tools/fm1_install.py --info          # identity of the connected FM-1
```

Installing firmware is at your own risk. Hold OCT- and OCT+ for 5 seconds for the update mode. If the FM-1 no longer starts but reaches the chip's update mode (4C4A:8057 on USB), `tools/fm1_rescue.sh` puts stock firmware back from a Mac; otherwise recovery needs [FM-1-transporter](https://github.com/kurogedelic/FM-1-transporter).

## What protects an install, and what does not

The installer's checks (identity read from the package's own markers, the loader mark, the CRCs, the head-equal check, the identity read back after the reboot) and the firmware's safe mode (two failed boots, then USB-only, then UBOOT by SysEx or OCT- + OCT+ held for five seconds) cover a bad *app*. They do not cover a corrupt start-up sector, a bad SPL, or power lost partway through the write with no resume record. No hardware recovery (ISP pads, boot strapping, a key chord) has been demonstrated for this chip, and the interrupted-write safety is by design, not tested with a power cut. Keep a way to restore the stock firmware to hand, and do not use `--force` on a package that was not built by this tree.

## Where things are

The firmware is laid out the way Mutable Instruments lays out a module: the hardware in `drivers/`, the sound in `dsp/`
sorted by what each part does, the generated tables in `resources/`, and the UI in `app/` as small modules with a header
each. It builds as two units. `main.c` includes the drivers, then `app/ui.c`, which includes every app module in order.
`dsp/amb.c` includes every engine file in order. So a module's `static` functions are private to the firmware, not to the
file, and each module's `.h` lists what it offers.

- `firmware/src/drivers/` the hardware: the LCD, USB, MIDI on the TRS jack, the flash store (`storage.c`: the A/B sector
  objects and the flash map), the update path (`ota.c`), the panel map and `plat_fm1.c` (the platform `app/plat.h`
  describes), and `gfx.c`, the drawing under every screen.
- `firmware/src/resources/` the generated tables: the styles and pieces (`dk_styles.h`, from `presets/styles/` by
  `just presets`), the sine table, the FM tables and voices, the scenes, the boot card and the logo. Each says where it
  comes from in its first lines (the FM tables are Dexed's, made outside this repository).
- `firmware/src/dsp/` the engine. `amb.h` is its API, `amb.c` its state and the order of its parts, `dark_presets.h` the
  styles' types:
  - `core/` the parameters, commands, transport and seeds
  - `voices/` the voice bank, the pad, the drone (the bass's voice), the acid, the noise, the drum voices, the string, the
    FM6 engine
  - `lines/` what plays the notes: harmony, the bass line and its motion, the acid line, the expansion, the pluck
  - `drums/` the sequencer, the kick, the groove's variation, the fills
  - `song/` the phrase (`tick.inc`) and the arrangement
  - `fx/` space, reverb, echo, the black keys' effects, the performance effects, the master bus
  - `render/` the render stages, a chunk at a time
- `firmware/src/app/` the UI. `ui.c` includes the headers, then the modules, then holds `ui_init` and `ui_frame`.
  `state.c` holds `ui`, the theme and the message line. A behaviour has a file of its own: FLIP (`flip.c`), CHANGE
  (`change.c`), what both share (`wander.c`: the pressing and wander), the auto-DJ (`dj.c`) and its mixes (`mix.c`),
  the knobs' values (`knobs.c`), the keys (`jam.c`, `arp.c`, `keys.c`), recording (`takes.c`), what is stored
  (`settings.c`). The panel is
  `input.c`, `buttons.c`, `shift.c`, `help.c` and `remote.c`. The screen is `draw/` (the header, the pages, the scopes,
  the main area), `play.c` (the Play and PERFORM screens), `scene.c`, `rec.c`, `logo.c` and the boot card (`card.c`,
  `boot.c`). `project.c` stores the pieces; `main_fm1.c` is the main loop.
- `firmware/hal/` the hardware registers, `firmware/loader/` the update loader.
- `web/` the installer, emulator and editor; `tools/` build, package, install, telemetry (`fm1log.py`, `fm1sum.py`) and
  DUBPLATE's measuring, sound and art tools; `docs/MANUAL.md` the manual.

Where to start:
- **A sound:** its voice in `dsp/voices/`, its notes in `dsp/lines/` or `dsp/drums/`, its place in the mix in
  `dsp/render/render_mix.inc`. A style's settings are in `presets/styles/<style>.toml`.
- **A screen:** `app/draw/main.c` picks what the main area draws for each page; the Play screen is `app/play.c`.
- **A button or a key:** `app/input.c` reads the panel each frame and hands each press to `buttons.c`, `shift.c` or the
  keys' modules.
