"""Set keys of the styles' files and write dk_styles.h again.

    py -3.11 tools/presets/set.py E03:bass_sound=Square,bass_level=90 GRIME:bass.layers.top_lowcut_hz=50 ...

A target is a piece id (E03: the piece's keys) or a style's name (GRIME: any key, dotted). A value is written as in the file:
a number, a name, a step string, a list ([0, 5, "-"]). Each change is printed as old -> new.
"""
import sys
import tomllib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import presets                           # noqa: E402
import schema as S                       # noqa: E402


def split_top(text):
    """Split at commas outside brackets and quotes."""
    out, depth, quote, cur = [], 0, False, ""
    for ch in text:
        if ch == '"':
            quote = not quote
        elif not quote and ch in "[{":
            depth += 1
        elif not quote and ch in "]}":
            depth -= 1
        if ch == "," and depth == 0 and not quote:
            out.append(cur)
            cur = ""
            continue
        cur += ch
    return out + [cur]


def value(text):
    try:
        return tomllib.loads(f"v = {text}")["v"]
    except tomllib.TOMLDecodeError:
        return text.strip()


def old_value(doc, path):
    for k in path.split("."):
        doc = doc[int(k) - 1] if isinstance(doc, list) else doc.get(k)
        if doc is None:
            return None
    return doc


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    edits = {}
    for arg in sys.argv[1:]:
        target, _, sets = arg.partition(":")
        if target[:1].isalpha() and target[1:].isdigit():
            d, i, _ = presets.piece(target)
            style, prefix = d["name"], f"piece.{i + 1}."
        else:
            style, prefix = target.upper(), ""
        for pair in split_top(sets):
            key, _, v = pair.partition("=")
            edits.setdefault(style, {})[prefix + key.strip()] = value(v)
    for style, changes in edits.items():
        doc = presets.load(style)
        for path, v in changes.items():
            print(f"{style} {path}: {old_value(doc, path)!r} -> {v!r}")
        presets.edit(style, changes)
    presets.regenerate()


if __name__ == "__main__":
    try:
        main()
    except S.PresetError as e:
        sys.exit(f"presets: {e}")
