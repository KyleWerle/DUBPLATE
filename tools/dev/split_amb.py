"""Move amb.c's sections into firmware/src/dsp/engine/*.inc, each included in place.

Every line moves unchanged except a nested quoted #include, which gains "../" so it resolves from engine/.
A cut must start on a section banner or after a blank line. Run from the repo root, on an amb.c not yet split.
"""
import pathlib
import re
import sys

DSP = pathlib.Path("firmware/src/dsp")
HEADER = "/* SPDX-License-Identifier: GPL-3.0-only */\n/* Part of the unity build, included by amb.c. */\n\n"

# (first line, file under engine/; None keeps the range in amb.c). Each range runs to the next start.
CUTS = [
    (1, None),
    (713, "pure.inc"),
    (884, None),                 # commands and state stay
    (1113, "voices.inc"),        # slow random motion, the voice bank, links
    (1575, "pad.inc"),
    (1872, "drone.inc"),         # the bass voice and its families
    (1965, "acid_voice.inc"),
    (1985, "noise.inc"),
    (1999, "drum_voices.inc"),
    (2024, "space.inc"),
    (2046, "harmony.inc"),
    (2382, "acid_line.inc"),
    (2668, "sequencer.inc"),     # lanes, perc, hats, drum fire, the opening
    (3267, "pluck.inc"),
    (3734, "bass_line.inc"),
    (4171, "tick.inc"),          # the phrase chain, the answers, the step clock
    (4633, "reverb.inc"),
    (4890, "echo.inc"),
    (4980, "key_fx.inc"),
    (5095, "params.inc"),
    (5664, "transport.inc"),
    (5733, "perf_fx.inc"),
    (6641, "master.inc"),
    (7161, "seeds.inc"),
    (7217, "commands.inc"),      # drain: the commands run
    (7388, "render_pad.inc"),
    (7664, "render_bass.inc"),
    (7905, "render_tonal.inc"),  # DX, pluck, arp, acid
    (8243, "render_noise.inc"),
    (8323, "render_drums.inc"),
    (8636, "render_mix.inc"),    # mixer, buses, the chunk, control, en_render
]

INCLUDE = re.compile(r'^(\s*#include\s+")([^"]+)(".*)$')


def main():
    lines = (DSP / "amb.c").read_bytes().decode("utf-8").splitlines(keepends=True)
    if any("engine/" in l for l in lines):
        sys.exit("amb.c is already split")
    starts = [s for s, _ in CUTS] + [len(lines) + 1]
    for s, name in CUTS[1:]:
        prev, here = lines[s - 2], lines[s - 1]
        if prev.strip() and not prev.rstrip().endswith((";", "}")) and not here.startswith("/* ---"):
            sys.exit(f"cut at {s} ({name}) is not on a boundary: {prev!r}")
    out = []
    (DSP / "engine").mkdir(exist_ok=True)
    for i, (s, name) in enumerate(CUTS):
        chunk = lines[s - 1:starts[i + 1] - 1]
        if name is None:
            out.extend(chunk)
            continue
        moved = [INCLUDE.sub(r"\1../\2\3", l) if INCLUDE.match(l) else l for l in chunk]
        (DSP / "engine" / name).write_text(HEADER + "".join(moved), encoding="utf-8", newline="")
        out.append(f'#include "engine/{name}"\n')
    (DSP / "amb.c").write_text("".join(out), encoding="utf-8", newline="")
    print(f"{len(CUTS) - 2} files; amb.c {len(lines)} -> {len(out)} lines")


main()
