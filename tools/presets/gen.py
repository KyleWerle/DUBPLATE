"""Write firmware/src/resources/dk_styles.h from presets/styles/*.toml (the styles, their pieces and every per-style table),
docs/PRESETS.md (every key's meaning) and the style names the tools read (tools/dk_styles.py, the BK_STYLES line of
web/fm1backup.js).

    py -3.11 tools/presets/gen.py            write them
    py -3.11 tools/presets/gen.py --check    fail when one does not match the TOML files

Every key is checked: an unknown key, a missing one, a name that is not the engine's or a value out of its shape stops the
run with the file and the key.
"""
import re
import sys
import textwrap
import tomllib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import schema as S                       # noqa: E402
from docs import DOCS                    # noqa: E402

OUT = S.RES / "dk_styles.h"
REF = S.ROOT / "docs" / "PRESETS.md"
NAMES_PY = S.ROOT / "tools" / "dk_styles.py"
NAMES_JS = S.ROOT / "web" / "fm1backup.js"
JS_LINE = re.compile(r"^const BK_STYLES = .*$", re.M)
NPIECE = 10
LANE_PARAM = {f"LV_{n.upper()}": f"LV({i})" for i, n in enumerate(S.LANES)} | \
    {f"DE_{n.upper()}": f"DE({i})" for i, n in enumerate(S.LANES)}


def fail(msg):
    raise S.PresetError(msg)


def get(doc, path):
    for k in path.split("."):
        if not isinstance(doc, dict) or k not in doc:
            return None
        doc = doc[k]
    return doc


def known_paths():
    """Every key a style's file may hold, as dotted paths (a group's own path included)."""
    paths = set(S.IDENTITY) | {"base", "piece"}
    for t in S.TABLES:
        if t.kind != "piece":
            parts = t.path.split(".")
            for i in range(1, len(parts) + 1):
                paths.add(".".join(parts[:i]))
    return paths


def check_keys(doc, where, known, prefix=""):
    for k, v in doc.items():
        path = prefix + k
        if path not in known:
            fail(f"{where}: unknown key {path}")
        if isinstance(v, dict) and path not in {t.path for t in S.TABLES} and path != "base":
            check_keys(v, where, known, path + ".")


def load():
    styles = []
    for p in sorted(S.STYLES.glob("*.toml")):
        try:
            doc = tomllib.loads(p.read_text(encoding="utf-8"))
        except tomllib.TOMLDecodeError as e:
            fail(f"{p.name}: {e}")
        doc["_file"] = p.name
        styles.append(doc)
    if not styles:
        fail(f"no style files in {S.STYLES}")
    for d in styles:
        for k in S.IDENTITY:
            if k not in d:
                fail(f"{d['_file']}: {k} missing")
        if d["_file"] != d["name"].lower() + ".toml":
            fail(f"{d['_file']}: the file of {d['name']} is {d['name'].lower()}.toml")
        if not re.fullmatch(r"[A-Z][A-Z0-9 ]{0,7}", d["name"]):
            fail(f"{d['_file']}: name: capitals, 8 at most")
    styles.sort(key=lambda d: d["index"])
    n = len(styles)
    for what, want in (("index", list(range(n))), ("knob", list(range(1, n + 1)))):
        got = sorted(d[what] for d in styles)
        if got != want:
            fail(f"the styles' {what} values are {got}: each of {want} once")
    for what in ("name", "letter"):
        vals = [d[what] for d in styles]
        if len(set(vals)) != n:
            fail(f"two styles share a {what}: {vals}")
    return styles


def params():
    text = (S.DSP / "amb.h").read_text(encoding="utf-8")
    return set(re.findall(r"\bP_([A-Z0-9_]+)\b", text))


def cvals(styles):
    """Each table's C values, a list a style (a list of ten for the piece tables; a style's column for the sound tables)."""
    S.style_list = lambda: [{k: d[k] for k in S.IDENTITY} for d in styles]
    known = known_paths()
    out = {t.macro: [] for t in S.TABLES}
    piece_keys = {"title", "note", "set"}
    for t in S.TABLES:
        if t.kind == "piece" and isinstance(t.node, S.Struct):
            piece_keys |= {m[0] for m in t.node.members}
    for d in styles:
        f = d["_file"]
        check_keys({k: v for k, v in d.items() if k != "_file"}, f, known)
        pieces = d.get("piece", [])
        if len(pieces) != NPIECE:
            fail(f"{f}: {len(pieces)} [[piece]] tables, {NPIECE} wanted")
        for i, p in enumerate(pieces):
            extra = set(p) - piece_keys
            if extra:
                fail(f"{f}: piece {i + 1}: unknown {', '.join(sorted(extra))}")
        for t in S.TABLES:
            if t.kind == "piece":
                row = []
                for i, p in enumerate(pieces):
                    where = f"{f}: piece {i + 1}"
                    if t.path:
                        if t.path not in p:
                            fail(f"{where}: {t.path} missing")
                        row.append(t.node.from_toml(p[t.path], f"{where}.{t.path}"))
                    else:
                        row.append(t.node.from_toml({k: v for k, v in p.items() if k in {m[0] for m in t.node.members}}, where))
                out[t.macro].append(row)
                continue
            v = get(d, t.path)
            if v is None and isinstance(t.node, S.Struct) and all(m[2] is not S.REQUIRED for m in t.node.members):
                v = {}                          # a table whose members all have defaults may stay out
            if v is None and t.default is not S.REQUIRED:
                out[t.macro].append(t.default)
            elif v is None:
                fail(f"{f}: {t.path} missing")
            else:
                out[t.macro].append(t.node.from_toml(v, f"{f}: {t.path}"))
    return out


RANGES = {}


def param_ranges():
    """Each parameter's lo and hi from amb.c's PARAMS, keyed as param_list names them (P_KEY, LV(l), DE(l)); a bound
    written as an enum's count reads as None and goes unchecked."""
    if not RANGES:
        amb_h = (S.DSP / "amb.h").read_text(encoding="utf-8")

        def bound(e):
            e = e.strip()
            if re.fullmatch(r"-?\d+", e):
                return int(e)
            m = re.fullmatch(r"(\w+) - (\d+)", e)
            d = m and re.search(rf"#define {m.group(1)} (\d+)\b", amb_h)
            return int(d.group(1)) - int(m.group(2)) if d else None
        lane = {"LANE_LVL": "LV", "LANE_DEC": "DE", "LANE_TUNE": "TU"}
        row = re.compile(r'\[P_(\w+?)(?:\((\d)\))?\] = \{"[^"]*", ([^,]+), ([^,]+),')
        for name, l, lo, hi in row.findall((S.DSP / "amb.c").read_text(encoding="utf-8")):
            RANGES[f"{lane.get(name, name)}({l})" if l else "P_" + name] = (bound(lo), bound(hi))
    return RANGES


def param_list(pairs, where, valid):
    """KEY = number pairs (base, a piece's set) as C tokens, "P_KEY, number" each, each inside its parameter's range."""
    toks = []
    for k, v in pairs.items():
        if k in LANE_PARAM:
            name = LANE_PARAM[k]
        elif k in valid:
            name = "P_" + k
        else:
            fail(f"{where}: {k} is not a parameter (amb.h P_*, or LV_/DE_ and a lane: {', '.join(LANE_PARAM)})")
        if isinstance(v, bool) or not isinstance(v, int):
            fail(f"{where}.{k}: a whole number wanted")
        lo, hi = param_ranges().get(name, (None, None))
        if (lo is not None and v < lo) or (hi is not None and v > hi):
            fail(f"{where}.{k} = {v}: outside its range {lo} .. {hi} (amb.c PARAMS)")
        toks.append(f"{name}, {v}")
    return toks


def base_list(d, valid):
    return param_list(d.get("base", {}), f"{d['_file']}: base", valid)


def piece_sets(styles, valid):
    """The pieces' own settings as one list, each piece's pairs ended by -1 (the list opens on a lone -1, where every
    piece without settings points), and each piece's place in it, a row a style."""
    toks, at = ["-1"], []
    for d in styles:
        row = []
        for i, p in enumerate(d["piece"]):
            where = f"{d['_file']}: piece {i + 1}: set"
            if not isinstance(p.get("set", {}), dict):
                fail(f"{where}: KEY = number pairs wanted")
            pairs = param_list(p.get("set", {}), where, valid)
            row.append(len(toks) if pairs else 0)
            toks += [x for pair in pairs for x in pair.split(", ")] + (["-1"] if pairs else [])
        at.append(row)
    return toks, at


def c(v):
    if isinstance(v, list):
        return "{" + ", ".join(c(x) for x in v) + "}"
    if isinstance(v, str):
        return '"' + v.replace("\\", "\\\\").replace('"', '\\"') + '"'
    return str(v)


def define(macro, rows, notes):
    lines = [f"#define {macro} {{ \\"]
    for i, (r, note) in enumerate(zip(rows, notes)):
        lines.append(f"    {r}{',' if i < len(rows) - 1 else ''}   /* {note} */ \\")
    return "\n".join(lines + ["}"])


def table_doc(t):
    if t.kind == "piece":
        if t.path:
            return DOCS["piece." + t.path]
        return "The pieces' " + ", ".join(m[0] for m in t.node.members) + " (each: DOCS piece.<key>)."
    return DOCS[t.path]


def check_docs():
    """Every key a file may hold has its doc."""
    missing = [k for k in S.IDENTITY + ["tempo", "base", "piece"] if k not in DOCS]
    for t in S.TABLES:
        if t.kind == "piece":
            keys = [t.path] if t.path else [m[0] for m in t.node.members]
            missing += [f"piece.{k}" for k in keys if f"piece.{k}" not in DOCS]
        elif t.path not in DOCS:
            missing.append(t.path)
    if "piece.note" not in DOCS:
        missing.append("piece.note")
    if missing:
        fail(f"tools/presets/docs.py has no doc for {', '.join(missing)}")


def c_comment(text):
    lines = textwrap.wrap(text.replace("*/", "* /").replace("/*", "/ *"), 114, break_long_words=False, break_on_hyphens=False)
    if len(lines) == 1:
        return [f"/* {lines[0]} */"]
    return [f"/* {lines[0]}"] + [f" * {x}" for x in lines[1:-1]] + [f" * {lines[-1]} */"]


def render(styles):
    check_docs()
    vals, valid = cvals(styles), params()
    names = [d["name"] for d in styles]
    ids = [f"DK_{re.sub(r'[^A-Z0-9]', '_', n)}" for n in names]
    out = ["/* SPDX-License-Identifier: GPL-3.0-only */",
           "/* GENERATED by tools/presets/gen.py from presets/styles/<style>.toml: edit those files, then run `just presets`.",
           " * Every key's meaning: docs/PRESETS.md. */",
           "#pragma once", "",
           "/* DK_GENRE(index, \"SCREEN NAME\", 'piece letter', \"what it is\") */",
           "#define DK_GENRES \\"]
    out += [f"    DK_GENRE({d['index']}, {c(d['name'])}, '{d['letter']}', {c(d['about'])})" + (" \\" if i < len(styles) - 1 else "")
            for i, d in enumerate(styles)]
    out += ["", f"#define DK_NGENRE {len(styles)}",
            "enum { " + ", ".join(ids) + ", DK_NSTYLE };",
            *c_comment(DOCS["knob"]),
            "#define DK_STYLE_ORDER_TABLE {" + ", ".join(ids[names.index(d["name"])] for d in sorted(styles, key=lambda d: d["knob"])) + "}",
            *c_comment(DOCS["drumless"]),
            "#define DK_DRUMLESS (" + (" | ".join(f"1u << {ids[i]}" for i, d in enumerate(styles) if d["drumless"]) or "0u") + ")", "",
            *c_comment(DOCS["base"])]
    for d, i in zip(styles, ids):
        toks = base_list(d, valid)
        out.append(f"#define DK_B_{i[3:]} \\")
        out += ["    " + ", ".join(toks[j:j + 8]) + ("," if j + 8 < len(toks) else "") + (" \\" if j + 8 < len(toks) else "")
                for j in range(0, len(toks), 8)]
    toks, at = piece_sets(styles, valid)
    out += [""] + c_comment(f"piece.set: {DOCS['piece.set']} DK_PIECE_SET_TABLE: each piece's first pair in DK_PIECE_SET_LIST.")
    out.append("#define DK_PIECE_SET_LIST { \\")
    out += ["    " + ", ".join(toks[j:j + 12]) + ("," if j + 12 < len(toks) else "") + " \\" for j in range(0, len(toks), 12)]
    out.append("}")
    out.append(define("DK_PIECE_SET_TABLE", [c(r) for r in at], names))
    for t in S.TABLES:
        v = vals[t.macro]
        out += [""] + c_comment(f"{t.path or 'piece'}: {table_doc(t)}")
        if t.kind == "piece":
            rows = ["{ \\\n        " + ", \\\n        ".join(c(x) for x in r) + " }" for r in v]
            out.append(define(t.macro, rows, names))
        elif t.kind == "sound":
            cols = list(zip(*v))
            out.append(define(t.macro, [c(list(r)) for r in cols], S.NAMES.bass))
        else:
            out.append(define(t.macro, [c(x) for x in v], names))
    return "\n".join(out) + "\n"


def form(node):
    """What a value looks like in the file."""
    if isinstance(node, S.Pool):
        return "a list of names"
    if isinstance(node, S.Figure):
        return '{ steps = "x... ..x. ....", notes = [0, 5, "-"] }'
    if isinstance(node, S.Groups):
        return "home, answer, turn: lists of figures"
    if isinstance(node, S.SubMotion):
        return 'home, answer, turn: lists of bars ["dive 1/8", "hold", ...]; depths = { dive_st, bend_st, swell_db, .. }'
    if isinstance(node, S.Motion):
        return 'home, answer, turn: lists of bars ["rise 1/8", ...]; lift = { end, any, oct, res, code }'
    if isinstance(node, S.Steps):
        return '16 steps, "x... ..x. .... x..."'
    if isinstance(node, S.Bits):
        if node.numbered:
            return "a list of numbers"
        names = node.names
        return "a list from: " + ", ".join(names) if len(names) <= 14 else "a list of names"
    if isinstance(node, S.Name):
        names = node.names
        return "one of: " + ", ".join(names) if len(names) <= 14 else "a name"
    if isinstance(node, S.Text):
        return "text"
    if isinstance(node, S.Array):
        return f"a list of {form(node.elem)}"
    if isinstance(node, S.Struct):
        if node.tuple_form:
            return "[" + ", ".join(m[0] for m in node.members) + "]"
        return "{ " + ", ".join(m[0] for m in node.members[:10]) + (", .." if len(node.members) > 10 else "") + " }"
    out = "a number"
    if node.mul != 1:
        out += f" (steps of {node.mul})"
    if node.special:
        out += " or " + ", ".join(f'"{w}"' for w in node.special.values())
    return out


def reference():
    """docs/PRESETS.md: every key of a style's file, what it means and how it reads."""
    out = ["# DUBPLATE presets: one file per style", "",
           "GENERATED by `tools/presets/gen.py` from `tools/presets/docs.py` and `schema.py`: edit those, then run",
           "`just presets`.", "",
           "Each style lives in one file, `presets/styles/<style>.toml`. The file holds everything the style sets: its",
           "name and place on the knob, its base parameters, its sound pools, chords, drums, bass, lead, pluck,",
           "arrangement, space, the ranges FLIP may roam, and its ten pieces. `just presets` reads every style's file, checks",
           "every key and writes `firmware/src/resources/dk_styles.h`, which every build uses. `just test` fails when the",
           "header and the files differ.", "",
           "## Change a style", "",
           "1. Edit `presets/styles/<style>.toml`.",
           "2. Run `just presets`. It stops on an unknown key, a missing key, a name the engine does not have or a",
           "   value out of shape, and names the file and the key.",
           "3. Run `just style <STYLE>` to read the style's every value with its meaning.",
           "4. Build and listen as usual (`just emu`, `just build`).", "",
           "## Add a style", "",
           "1. Copy the nearest style's file to `presets/styles/<newname>.toml`.",
           "2. Set `name`, `letter` and `index` (the next free number), and give `knob` a place (move the others).",
           "3. Change what makes it the new style, then run `just presets` and `just test`.",
           "4. The engine still has per-style code outside the presets (the screen's colour and scene in `app/`,",
           "   `tools/art/scene_c.py`, the web page's backup list): `just test` and `just test-web` point to them.", "",
           "## Every key", "",
           "| key | value | what it means |", "|---|---|---|"]

    def row(path, node, doc):
        out.append(f"| `{path}` | {form(node).replace('|', '/')} | {doc.replace('|', '/')} |")

    for k in S.IDENTITY:
        node = {"name": S.Text(), "about": S.Text(), "letter": S.Text()}.get(k, S.Scalar("u8"))
        out.append(f"| `{k}` | {'true or false' if k == 'drumless' else form(node)} | {DOCS[k]} |")
    out.append(f"| `base` | `KEY = number` lines | {DOCS['base']} |")
    for t in S.TABLES:
        if t.kind == "piece":
            continue
        row(t.path, t.node.elem if t.kind == "sound" else t.node, DOCS[t.path] +
            (" One line a bass sound." if t.kind == "sound" else ""))
        if isinstance(t.node, S.Struct) and not isinstance(t.node, (S.Named, S.Figure)) and not t.node.tuple_form:
            for m, node, _ in t.node.members:
                if f"{t.path}.{m}" in DOCS:
                    row(f"{t.path}.{m}", node, DOCS[f"{t.path}.{m}"])
    out.append(f"| `[[piece]]` | ten tables | {DOCS['piece']} |")
    out.append(f"| `piece.note` | text | {DOCS['piece.note']} |")
    out.append(f"| `piece.set` | `KEY = number` pairs | {DOCS['piece.set']} |")
    for t in S.TABLES:
        if t.kind != "piece":
            continue
        members = [(t.path, t.node, S.REQUIRED)] if t.path else t.node.members
        for m, node, default in members:
            row(f"piece.{m}", node, DOCS[f"piece.{m}"] + ("" if default is S.REQUIRED else f" May stay out ({default})."))
    return "\n".join(out) + "\n"


def names_py(styles):
    """tools/dk_styles.py: the names by index (the flash objects' order) and the STYLE knob's order"""
    names = [d["name"] for d in styles]
    order = [names.index(d["name"]) for d in sorted(styles, key=lambda d: d["knob"])]
    return "\n".join([
        "# SPDX-License-Identifier: GPL-3.0-only",
        "# GENERATED by tools/presets/gen.py from presets/styles/<style>.toml: edit those files, then run `just presets`.",
        "# STYLE_NAMES: by index, the order of the flash objects. KNOB_ORDER: the indexes in the STYLE knob's order (it wraps).",
        "STYLE_NAMES = [" + ", ".join(f'"{n}"' for n in names) + "]",
        "KNOB_ORDER = [" + ", ".join(map(str, order)) + "]", ""])


def names_js(styles):
    """web/fm1backup.js with its BK_STYLES line written from the styles (the installer page and its test read the file
    as text, so the names go into the file, not an import)"""
    text = NAMES_JS.read_text(encoding="utf-8")
    line = "const BK_STYLES = [" + ", ".join(f'"{d["name"]}"' for d in styles) + "]; // GENERATED by `just presets`"
    if len(JS_LINE.findall(text)) != 1:
        fail(f"{NAMES_JS.name}: no single `const BK_STYLES = ` line to write")
    return JS_LINE.sub(lambda _: line, text)


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    try:
        styles = load()
        files = {OUT: render(styles), REF: reference(), NAMES_PY: names_py(styles), NAMES_JS: names_js(styles)}
    except S.PresetError as e:
        sys.exit(f"presets: {e}")
    if "--check" in argv:
        stale = [p.relative_to(S.ROOT).as_posix() for p, text in files.items()
                 if not p.exists() or p.read_text(encoding="utf-8") != text]
        if stale:
            sys.exit(f"presets: {', '.join(stale)} do not match presets/styles (run `just presets`)")
        print("presets: dk_styles.h, docs/PRESETS.md and the style names match presets/styles")
        return
    for p, text in files.items():
        p.write_text(text, encoding="utf-8", newline="\n")
        print(f"presets: wrote {p.relative_to(S.ROOT).as_posix()}")


if __name__ == "__main__":
    main()
