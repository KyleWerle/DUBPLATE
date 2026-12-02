"""Write a style's TOML file in one layout: the top-level keys, then a section a group, small groups inline, long lists one
item a line, and comments above the key or the section they belong to."""
import re
import textwrap

WIDTH = 120
BARE = re.compile(r"^[A-Za-z0-9_-]+$")


def key(k):
    return k if BARE.match(k) else '"' + k.replace("\\", "\\\\").replace('"', '\\"') + '"'


def scalar(v):
    if isinstance(v, bool):
        return "true" if v else "false"
    if isinstance(v, str):
        return '"' + v.replace("\\", "\\\\").replace('"', '\\"') + '"'
    if isinstance(v, float):
        return repr(v)
    return str(v)


def inline(v):
    if isinstance(v, dict):
        return "{ " + ", ".join(f"{key(k)} = {inline(x)}" for k, x in v.items()) + " }" if v else "{}"
    if isinstance(v, list):
        return "[" + ", ".join(inline(x) for x in v) + "]"
    return scalar(v)


def comment(lines, indent=""):
    out = []
    for c in lines:
        out += textwrap.wrap(c, WIDTH - len(indent) - 2, break_long_words=False, break_on_hyphens=False) or [""]
    return [f"{indent}# {x}" if x else f"{indent}#" for x in out]


def value_lines(k, v, indent=""):
    one = f"{indent}{key(k)} = {inline(v)}"
    if len(one) <= WIDTH or not isinstance(v, list):
        return [one]
    return [f"{indent}{key(k)} = ["] + [f"{indent}    {inline(x)}," for x in v] + [f"{indent}]"]


def fits_inline(v, k, indent=""):
    return isinstance(v, dict) and all(not isinstance(x, dict) for x in v.values()) and \
        len(f"{indent}{key(k)} = {inline(v)}") <= WIDTH


def table(path, d, com, out, top=False):
    simple_keys = [k for k, v in d.items() if not isinstance(v, dict) or (not top and fits_inline(v, k))]
    if path and simple_keys:
        out.append("")
        out += comment(com.get(path, []))
        out.append("[" + ".".join(key(p) for p in path) + "]")
    elif path and com.get(path):
        out.append("")
        out += comment(com[path])
    for k in simple_keys:
        if k == "piece" and top:
            continue
        out += comment(com.get(path + (k,), []))
        out += value_lines(k, d[k])
    for k, v in d.items():
        if k not in simple_keys:
            table(path + (k,), v, com, out)


def dumps(doc, com):
    out = comment(com.get((), []))
    table((), {k: v for k, v in doc.items() if k != "piece"}, com, out, top=True)
    for p in doc.get("piece", []):
        out += ["", "[[piece]]"]
        for k, v in p.items():
            out += value_lines(k, v)
    return "\n".join(out).lstrip("\n") + "\n"
