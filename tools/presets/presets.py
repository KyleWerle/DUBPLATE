"""Read and edit the styles' files (presets/styles/<style>.toml) from other tools.

    import presets
    styles = presets.load_all()                      # the styles' files as dicts, by index
    presets.piece("E03")                             # (style dict, piece index, piece dict)
    presets.edit("GRIME", {"bass.layers.top_lowcut_hz": 50, "piece.3.bass_sound": "Square"})
    presets.regenerate()                             # write dk_styles.h and docs/PRESETS.md again

An edit rewrites only the lines of the key it changes, in the file's own layout; the comments and the rest stay as they are.
A path is the key's place in the file, dotted; a piece is "piece.N" (N from 1, as the piece id E01 ..).
"""
import re
import sys
import tomllib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import schema as S                       # noqa: E402
import tomlfile                          # noqa: E402


def path_of(style):
    return S.STYLES / f"{style.lower()}.toml"


def load(style):
    p = path_of(style)
    if not p.exists():
        raise S.PresetError(f"no style {style}: no {p.relative_to(S.ROOT).as_posix()}")
    return tomllib.loads(p.read_text(encoding="utf-8"))


def load_all():
    return sorted((tomllib.loads(p.read_text(encoding="utf-8")) for p in S.STYLES.glob("*.toml")), key=lambda d: d["index"])


def piece(pid):
    """A piece by its id (E03): its style's dict, its index from 0 and its own dict."""
    for d in load_all():
        if pid[:1] == d["letter"] and pid[1:].isdigit() and 1 <= int(pid[1:]) <= len(d["piece"]):
            i = int(pid[1:]) - 1
            return d, i, d["piece"][i]
    raise S.PresetError(f"no piece {pid}")


def regenerate():
    import gen
    gen.main([])


# ------------------------------------------------------------------------------------------------- editing ---
def _sections(lines):
    """Where each section starts: {path tuple: header line}, the [[piece]] blocks as ("piece", n) from 1."""
    out, n = {}, 0
    for i, line in enumerate(lines):
        if line.startswith("[[piece]]"):
            n += 1
            out[("piece", n)] = i
        elif line.startswith("["):
            out[tuple(line.strip()[1:-1].split("."))] = i
    return out


def _key_span(lines, start, end, key):
    """The lines of a key's value in lines[start:end]: (first, last) or None."""
    pat = re.compile(r"^" + re.escape(tomlfile.key(key)) + r"\s*=")
    for i in range(start, end):
        if pat.match(lines[i]):
            j = i
            if lines[i].rstrip().endswith("["):
                while lines[j].strip() != "]":
                    j += 1
            return i, j
    return None


def edit(style, changes):
    """Set keys of one style's file: {path: value}. Each value takes the key's own form (a name, a number, a step string,
    a list); gen.py checks it."""
    p = path_of(style)
    text = p.read_text(encoding="utf-8")
    for path, value in changes.items():
        lines = text.split("\n")
        doc = tomllib.loads(text)
        keys = path.split(".")
        if keys[0] == "piece":
            n, keys = int(keys[1]), keys[2:]
            owner_path, inner = ("piece", n), keys
        else:
            secs = _sections(lines)
            k = len(keys) - 1
            while k > 0 and tuple(keys[:k]) not in secs:
                k -= 1
            owner_path, inner = tuple(keys[:k]), keys[k:]
        secs = _sections(lines)
        start = secs[owner_path] + 1 if owner_path else 0
        later = [i for i in secs.values() if i >= start]
        end = min(later) if later else len(lines)
        # the key written on its own line(s): the first of inner; deeper keys sit in its inline table
        top = inner[0]
        span = _key_span(lines, start, end, top)
        if span is None:
            raise S.PresetError(f"{p.name}: no key {path}")
        container = doc["piece"][n - 1] if owner_path and owner_path[0] == "piece" else doc
        if owner_path and owner_path[0] != "piece":
            for k in owner_path:
                container = container[k]
        value_now = container[top]
        if len(inner) == 1:
            value_now = value
        else:
            node = value_now
            for k in inner[1:-1]:
                node = node[k]
            node[inner[-1]] = value
        new = tomlfile.value_lines(top, value_now)
        lines[span[0]:span[1] + 1] = new
        text = "\n".join(lines)
    tomllib.loads(text)
    p.write_text(text, encoding="utf-8", newline="\n")
