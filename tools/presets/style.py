"""Print one style's every value with what it means, from presets/styles/<style>.toml and tools/presets/docs.py.

    py -3.11 tools/presets/style.py GRIME [--full]
"""
import re
import sys
import textwrap
import tomllib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import schema as S                       # noqa: E402
from docs import DOCS                    # noqa: E402


def first_sentence(text):
    m = re.search(r"(?<!\.)\. (?=[A-Z])", text)
    return text if not m else text[:m.start() + 1]


def show(path, value, full, indent=""):
    doc = DOCS.get(path, "")
    doc = doc if full else first_sentence(doc)
    if isinstance(value, bool):
        value = str(value).lower()
    v = value if not isinstance(value, (list, dict)) else (
        "[" + ", ".join(map(str, value)) + "]" if isinstance(value, list) and all(not isinstance(x, (list, dict)) for x in value)
        else None)
    head = f"{indent}{path.split('.')[-1] if indent else path}"
    if v is not None:
        line = f"{head} = {v}"
        print(line)
    else:
        print(head)
    if doc:
        for d in textwrap.wrap(doc, 100):
            print(f"{indent}    | {d}")


def walk(path, value, full, depth=0):
    show(path, value, full, "  " * depth)
    if isinstance(value, dict) and path not in ("base",):
        for k, v in value.items():
            walk(f"{path}.{k}", v, full, depth + 1)
    elif isinstance(value, list) and value and isinstance(value[0], (list, dict)):
        for x in value:
            print("  " * (depth + 1) + str(x))


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(args) != 1:
        sys.exit(__doc__)
    p = S.STYLES / f"{args[0].lower()}.toml"
    if not p.exists():
        sys.exit(f"no {p.relative_to(S.ROOT)}: the styles are {', '.join(q.stem.upper() for q in sorted(S.STYLES.glob('*.toml')))}")
    full = "--full" in sys.argv
    doc = tomllib.loads(p.read_text(encoding="utf-8"))
    for k, v in doc.items():
        if k == "piece":
            continue
        if k == "base":
            show(k, None, full)
            print("  " + ", ".join(f"{a} {b}" for a, b in v.items()))
            continue
        walk(k, v, full)
    for i, piece in enumerate(doc.get("piece", [])):
        print(f"\npiece {doc['letter']}{i + 1:02d}: {piece.get('title', '')}")
        for k, v in piece.items():
            if k != "title":
                show(f"piece.{k}", v, full, "  ")


if __name__ == "__main__":
    main()
