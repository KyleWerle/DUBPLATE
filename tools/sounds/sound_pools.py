"""Give every factory piece a sound for one part from its style's pool (presets/styles/<style>.toml: pools.<part>).

    py -3.11 tools/sounds/sound_pools.py PART [--check] [--set "F01=DEAD KAL,M03=Glass"]

PART is pad, bass, lead (or acid), pluck, kick, snare, hat or perc: the piece's key it sets (pad_sound .. perc_kit). A piece
whose sound is in its pool keeps it, unless --set gives it one by ear. Any other takes the pool's least-used common sound, so
the style's pieces share the pool out evenly; a rare sound ("Name (rare)") starts one piece of a style at most. Prints every
change; --check changes nothing and fails if a piece is out of its pool.

For other tools: own_pools(part) and full_pools(part) give each style's pool as sound numbers (128 marks a rare one), in
style order; piece_sounds(part) each piece's id and sound number.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "presets"))
import presets                           # noqa: E402
import schema as S                       # noqa: E402

RARE = 128
PARTS = {   # PART: the piece's key, the pool's key, the sound names
    "pad": ("pad_sound", "pad", lambda: S.NAMES.pad), "bass": ("bass_sound", "bass", lambda: S.NAMES.bass),
    "lead": ("lead_sound", "lead", lambda: S.NAMES.lead), "pluck": ("pluck_sound", "pluck", lambda: S.NAMES.pluck),
    "kick": ("kick_kit", "kick", lambda: S.NAMES.kit), "snare": ("snare_kit", "snare", lambda: S.NAMES.kit),
    "hat": ("hat_kit", "hat", lambda: S.NAMES.kit), "perc": ("perc_kit", "perc", lambda: S.NAMES.kit)}
PARTS["acid"] = PARTS["lead"]


def number(part, name):
    rare = name.endswith(" (rare)")
    return PARTS[part][2]().index(name[:-7] if rare else name) | (RARE if rare else 0)


def own_pools(part):
    return [[number(part, n) for n in d["pools"][PARTS[part][1]]] for d in presets.load_all()]


def full_pools(part):
    """Each style's whole pool, as en_sound_pool gives it: its own picks, then its kin's (pools.kin) up to DK_NPOOL, each
    sound once, borrowed ones rare."""
    styles = presets.load_all()
    own = own_pools(part)
    index = {d["name"]: g for g, d in enumerate(styles)}
    full = []
    for g, d in enumerate(styles):
        pool, seen = list(own[g]), {v & ~RARE for v in own[g]}
        for kin in d["pools"]["kin"]:
            for v in own[index[kin]]:
                v &= ~RARE
                if v not in seen and len(pool) < 12:
                    seen.add(v)
                    pool.append(v | RARE)
        full.append(pool)
    return full


def piece_sounds(part):
    out = []
    for d in presets.load_all():
        for i, p in enumerate(d["piece"]):
            out.append((f"{d['letter']}{i + 1:02d}", number(part, p[PARTS[part][0]])))
    return out


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in PARTS:
        sys.exit(__doc__)
    part, check = sys.argv[1], "--check" in sys.argv
    key, _, names = PARTS[part]
    picks = {}                                  # --set F01=DEAD KAL: pieces given a sound by ear (it must be in the pool)
    if "--set" in sys.argv:
        for pair in sys.argv[sys.argv.index("--set") + 1].split(","):
            pid, name = pair.split("=")
            picks[pid.strip()] = number(part, name.strip())
    styles = presets.load_all()
    table = full_pools(part)
    changed, edits = [], {}
    for d, whole in zip(styles, table):
        L = d["letter"]
        pool = [v & ~RARE for v in whole]
        rare = {v & ~RARE for v in whole if v & RARE}
        for pid, v in picks.items():
            if pid[0] == L and v not in pool:
                sys.exit(f"{pid}: {names()[v]} is not in the {d['name']} pool")
        sounds = [picks.get(f"{L}{i + 1:02d}", number(part, p[key])) for i, p in enumerate(d["piece"])]
        count = {v: 0 for v in pool}            # the pieces on each pool sound: a moved piece takes the least used
        for v in sounds:
            if v in count:
                count[v] += 1
        rare_used = set()                       # the rare sounds the style's pieces already start on (one piece each)
        for i, p in enumerate(d["piece"]):
            pid, old = f"{L}{i + 1:02d}", number(part, p[key])
            if pid in picks:
                new = picks[pid]
                if new == old:
                    continue
            elif old in pool and not (old in rare and old in rare_used):
                if old in rare:
                    rare_used.add(old)
                continue
            else:
                common = [v for v in pool if v not in rare] or pool
                new = min(common, key=lambda v: count[v])   # (the first in the pool's order among the least used)
                count[new] += 1
                if old in count:
                    count[old] -= 1
            changed.append(f"{pid}: {names()[old]} -> {names()[new]}")
            edits.setdefault(d["name"], {})[f"piece.{i + 1}.{key}"] = names()[new]
    print("\n".join(changed) if changed else f"every piece's {part} is in its pool")
    if check:
        sys.exit(1 if changed else 0)
    for style, e in edits.items():
        presets.edit(style, e)
    if edits:
        presets.regenerate()


if __name__ == "__main__":
    main()
