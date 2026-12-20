"""What FLIP brings in a style: tap FLIP many times on each piece in the host and list every sound it lands on, by name.
A sound outside the style's pools is marked OUT.

    py -3.11 tools/measure/flip_sounds.py STYLE [TAPS=24]     (STYLE: a name, TRACE; the host built: host/build_host.sh)

Writes build/flip/<style>.amb, runs it in WSL, reads each tap's sounds (the piece's own and FLIP's override, wovr0-7)."""
import re
import subprocess
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/presets"))
import schema as S  # noqa: E402

style = sys.argv[1].upper()
taps = int(sys.argv[2]) if len(sys.argv) > 2 else 24
info = next(s for s in S.style_list() if s["name"] == style)
pools = tomllib.loads(info["file"].read_text(encoding="utf-8"))["pools"]
P = S.NAMES.param
# wovr N: 0-3 the kits, 4 pad, 5 bass, 6 acid, 7 pluck (host/amb_host.c); the piece's own in the same order
SLOTS = [("kick", "kit", "kit_kick"), ("snare", "kit", "kit_snare"), ("hat", "kit", "kit_hat"), ("perc", "kit", "kit_perc"),
         ("pad", "pad", "padtone"), ("bass", "bass", "dr_inst"), ("lead", "lead", "ac_wave"), ("pluck", "pluck", "cm_snd")]

lines = ["seed 0", "wait 3000", "dj 0", "wait 200"]
for piece in range(10):
    lines += [f"pick {info['index']} {piece}", "wait 1500"]
    for _ in range(taps):
        lines += ["tapkey 25", "wait 2500"]
        lines += [f"expect wovr{k} >-2" for k in range(8)]
        lines += [f"expect par{P.index(p)} >-1" for _, _, p in SLOTS]
out = ROOT / "build/flip"
out.mkdir(parents=True, exist_ok=True)
(out / f"{style.lower()}.amb").write_text("\n".join(lines) + "\n", encoding="utf-8")
wsl_root = "/mnt/" + str(ROOT)[0].lower() + str(ROOT)[2:].replace("\\", "/")
run = subprocess.run(["wsl", "-d", "Ubuntu", "--", "bash", "-c",
                      f"cd {wsl_root} && sh host/build_host.sh >/dev/null 2>&1; build/host/amb_host build/flip/{style.lower()}.amb build/flip"],
                     capture_output=True, text=True, env={"MSYS_NO_PATHCONV": "1", **__import__("os").environ})
vals = [int(v) for v in re.findall(r"^  ok \w+ == (-?\d+)", run.stdout, re.M)]
if len(vals) != 10 * taps * 16:
    sys.exit(f"flip_sounds: read {len(vals)} values of {10 * taps * 16}\n{run.stdout[-2000:]}{run.stderr[-2000:]}")
flipped = {name: set() for name, _, _ in SLOTS}   # the sounds FLIP put on (its overrides)
own = {name: set() for name, _, _ in SLOTS}       # the sounds the pieces have as written, or as FLIP moved the piece's own
for t in range(10 * taps):
    row = vals[t * 16:(t + 1) * 16]
    for k, (name, kind, _) in enumerate(SLOTS):
        (flipped[name] if row[k] >= 0 else own[name]).add(getattr(S.NAMES, kind)[row[k] if row[k] >= 0 else row[8 + k]])
bad = 0
for name, _, _ in SLOTS:
    marks = []
    for n in sorted(flipped[name]):
        out_of_pool = n not in pools.get(name, [])
        bad += out_of_pool
        marks.append(n + (" OUT" if out_of_pool else ""))
    print(f"{name:6} FLIP: {', '.join(marks) or '-'}   own: {', '.join(sorted(own[name]))}")
print(f"{style}: {10 * taps} taps, {bad} sounds FLIP brought from outside the pools")
