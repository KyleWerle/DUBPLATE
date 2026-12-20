"""The presets' schema: every table a style sets, its C shape and how its values read in a style's TOML file.

A table's values travel as "C values": an int for a scalar, a str for a string, a list for an array or a struct (its members in
order). Each node turns a C value into the TOML value a person reads (to_toml) and back (from_toml), so the generator
(gen.py) and the readers (presets.py) agree on one description.
"""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DSP = ROOT / "firmware" / "src" / "dsp"
RES = ROOT / "firmware" / "src" / "resources"
STYLES = ROOT / "presets" / "styles"


class PresetError(Exception):
    pass


REQUIRED = object()                      # a struct member the TOML must give
RANGE = {"u8": (0, 255), "i8": (-128, 127), "u16": (0, 65535), "i16": (-32768, 32767), "u32": (0, 2**32 - 1), "u64": (0, 2**64 - 1)}


# ------------------------------------------------------------------------------------------------ the names ---
ENGINE_SOURCES = [DSP / "amb.c", *sorted(DSP.glob("*/*.inc"))]


def c_names(array):
    """The strings of a C array of names, in order (const char *[const] ARRAY[...] = {...};), from the engine's sources."""
    for path in ENGINE_SOURCES:
        m = re.search(r"\b" + array + r"\s*\[[^\]]*\]\s*=\s*\{(.*?)\};", path.read_text(encoding="utf-8"), re.S)
        if m:
            return re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(1))
    raise PresetError(f"no name array {array} in the engine's sources")


def roam_knobs():
    text = (DSP / "dark_presets.h").read_text(encoding="utf-8")
    m = re.search(r"#define DK_ROAM_KNOBS \{(.*?)\n\}", text, re.S)
    return [k[2:] for k in re.findall(r"\bP_\w+", re.sub(r"/\*.*?\*/", "", m.group(1), flags=re.S))]


def param_names():
    """amb.h's parameters in enum order, lower case without P_ (a run the enum skips over, as the lanes', named lane1, lane2 ..)."""
    text = re.sub(r"/\*.*?\*/", "", (DSP / "amb.h").read_text(encoding="utf-8"), flags=re.S)
    body = re.search(r"enum \{\s*(P_PAD,.*?)P_NPARAMS", text, re.S).group(1)
    nlane = int(re.search(r"#define EN_NDRUM (\d+)", text).group(1))
    out = []
    for item in [t.strip() for t in body.split(",") if t.strip()]:
        name, _, expr = (x.strip() for x in item.partition("="))
        if expr:
            m = re.fullmatch(r"P_(\w+) \+ (\d+) \* EN_NLANE", expr)
            if not m:
                raise PresetError(f"amb.h: {item}: an enum value this reader does not know")
            at, base = out.index(m.group(1).lower()) + int(m.group(2)) * nlane, out[-1]
            out += [f"{base}{k}" for k in range(1, at - len(out) + 1)]
        out.append(name[2:].lower())
    return out


class Names:
    """The engine's name lists, read once from its sources."""
    _cache = {}

    def __getattr__(self, key):
        if key not in self._cache:
            self._cache[key] = {
                "pad": lambda: c_names("EN_PAD_SOUND"),
                "bass": lambda: c_names("EN_DRONE_SOUND"),
                "lead": lambda: c_names("EN_ACID_SOUND"),
                "kit": lambda: c_names("EN_KIT_NAME"),
                "pluck": lambda: c_names("EN_CM_SOUND"),
                "mode": lambda: [n.lower() for n in c_names("EN_MODE_NAME")],
                "chord": lambda: [n.lower() for n in c_names("EN_CHORD_NAME")],
                "knob": roam_knobs,
                "param": param_names,
            }[key]()
        return self._cache[key]


NAMES = Names()
KEYS = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
BASS_LINES = ["hold", "root", "kick", "eighths", "off-beat", "walk", "riff"]
TRACKS = ["kick", "hats", "snare", "perc", "bass", "lead", "pad", "pluck"]   # EN_TR_* (DK_T_*)
LANES = ["kick", "snare", "clap", "hat", "open_hat", "perc"]                  # the drum lanes (LV(l))
PARTS = ["intro", "a", "b", "c", "outro"]
BUILDS = ["sub_out", "sweep", "riser", "stutter", "strip", "call", "close"]   # EN_BM_* (DK_B_*)
DROPS = ["slam", "dropout", "tapestop", "half", "bloom", "new_bass"]          # EN_DM_* (DK_D_*)
SLOW_LANES = ["bass", "wobble", "pluck"]                                      # SL_* (drums/sequencer.inc lane_at)
STEP_MODS = ["soft_offhat", "accent_backbeat", "accent_one", "late_snare", "hat_roll", "ghost_hats", "flam_perc",
             "accent_offhat", "drill_hats", "stutter", "late_kick", "soft_snare", "accent_three",
             "written_ghosts"]   # DKM_*
PLUCK_RATES = ["1/4", "3/16", "1/8", "1/16", "1/2"]                              # P_CM_RATE (EN_CM_RATE)
BEAT_RATES = ["knob", "1/4", "1/8", "1/8t", "1/16", "1/2"]                    # the bass motion's cycles (dk_bm_t beat)
BEAT_SHAPES = ["", "sine", "tri", "rise", "fall", "gate", "dip"]               # BM_SN .. BM_DP
SUB_MOVES = ["hold", "dive", "bend", "drop", "swell", "fade", "dip", "gate", "pulse"]     # the sub motion's moves (dk_sm_t beat, SM_*)
SUB_LENGTHS = ["1/16", "1/8", "1/4", "1/2", "bar"]                              # how long a move takes


# ------------------------------------------------------------------------------------------------ the nodes ---
class Scalar:
    """A number; mul scales it into its unit (tens of Hz shown as Hz: mul 10; tenths shown whole: mul 0.1)."""
    def __init__(self, ctype, mul=1, special=None):
        self.ctype, self.mul, self.special = ctype, mul, dict(special or {})

    def to_toml(self, v):
        if v in self.special:
            return self.special[v]
        if self.mul == 1:
            return v
        x = v * self.mul
        return int(x) if isinstance(self.mul, int) else round(x, 6)

    def from_toml(self, v, where):
        for c, word in self.special.items():
            if v == word:
                return c
        if isinstance(v, bool) or not isinstance(v, (int, float)):
            raise PresetError(f"{where}: {v!r} is not a number" + (f" or one of {list(self.special.values())}" if self.special else ""))
        c = round(v / self.mul)
        if abs(c * self.mul - v) > 1e-9:
            raise PresetError(f"{where}: {v} is not a whole step of {self.mul}")
        lo, hi = RANGE[self.ctype]
        if not lo <= c <= hi:
            raise PresetError(f"{where}: {v} is out of range ({lo * self.mul} .. {hi * self.mul})")
        return c

    def zero(self):
        return 0


class Text(Scalar):
    def __init__(self):
        super().__init__("str")

    def to_toml(self, v):
        return v

    def from_toml(self, v, where):
        if not isinstance(v, str):
            raise PresetError(f"{where}: {v!r} is not text")
        return v

    def zero(self):
        return ""


class Name(Scalar):
    """An index shown by name."""
    def __init__(self, ctype, names, special=None):
        super().__init__(ctype, special=special)
        self._names = names

    @property
    def names(self):
        return self._names() if callable(self._names) else self._names

    def to_toml(self, v):
        if v in self.special:
            return self.special[v]
        if not 0 <= v < len(self.names):
            raise PresetError(f"index {v} has no name ({len(self.names)} names)")
        return self.names[v]

    def from_toml(self, v, where):
        for c, word in self.special.items():
            if v == word:
                return c
        try:
            return self.names.index(v)
        except ValueError:
            raise PresetError(f"{where}: {v!r} is not one of {self.names}") from None


class Steps(Scalar):
    """A 16-step mask (bit s: step s) as "x... x... x... x..."."""
    def __init__(self, ctype="u16"):
        super().__init__(ctype)

    def to_toml(self, v):
        s = "".join("x" if v >> i & 1 else "." for i in range(16))
        return " ".join(s[i:i + 4] for i in range(0, 16, 4))

    def from_toml(self, v, where):
        s = v.replace(" ", "") if isinstance(v, str) else None
        if s is None or len(s) != 16 or set(s) - set("x."):
            raise PresetError(f"{where}: {v!r} is not sixteen steps of x and .")
        return sum(1 << i for i, ch in enumerate(s) if ch == "x")


class Bits(Scalar):
    """A set of flags (bit i: names[i]) as a list of names; numbered: the bit numbers themselves."""
    def __init__(self, ctype, names=None, numbered=False):
        super().__init__(ctype)
        self._names, self.numbered = names, numbered

    @property
    def names(self):
        return self._names() if callable(self._names) else self._names

    def to_toml(self, v):
        bits = [i for i in range(64) if v >> i & 1]
        if self.numbered:
            return bits
        for i in bits:
            if i >= len(self.names):
                raise PresetError(f"bit {i} has no name")
        return [self.names[i] for i in bits]

    def from_toml(self, v, where):
        if not isinstance(v, list):
            raise PresetError(f"{where}: {v!r} is not a list")
        c = 0
        for x in v:
            if self.numbered:
                i = x
            else:
                if x not in self.names:
                    raise PresetError(f"{where}: {x!r} is not one of {self.names}")
                i = self.names.index(x)
            c |= 1 << i
        return c


class Interval(Scalar):
    """A bass note: semitones from the chord's root, or "-" for a rest (DK_BL_OFF)."""
    def __init__(self):
        super().__init__("i8")

    def to_toml(self, v):
        return "-" if v == -128 else v

    def from_toml(self, v, where):
        if v == "-":
            return -128
        if isinstance(v, bool) or not isinstance(v, int) or not -127 <= v <= 127:
            raise PresetError(f"{where}: {v!r} is not semitones or -")
        return v


class Beat(Scalar):
    """A beat of the bass's motion: its shape and its cycle, "rise 1/8" (low nibble: cycle, high: shape)."""
    def __init__(self):
        super().__init__("u8")

    def to_toml(self, v):
        shape, rate = BEAT_SHAPES[v >> 4], BEAT_RATES[v & 15]
        return f"{shape} {rate}" if shape else rate

    def from_toml(self, v, where):
        words = v.split() if isinstance(v, str) else []
        if len(words) == 1:
            words = [""] + words
        if len(words) != 2 or words[0] not in BEAT_SHAPES or words[1] not in BEAT_RATES:
            raise PresetError(f"{where}: {v!r} is not a beat: [shape] cycle, shapes {BEAT_SHAPES[1:]}, cycles {BEAT_RATES}")
        return BEAT_SHAPES.index(words[0]) << 4 | BEAT_RATES.index(words[1])


class Array:
    """n elements; trim: the trailing elements equal to pad stay out of the TOML list."""
    def __init__(self, n, elem, trim=False, pad=None):
        self.n, self.elem, self.trim = n, elem, trim
        self.pad = elem.zero() if pad is None else pad

    def to_toml(self, v):
        v = list(v)
        if self.trim:
            while v and v[-1] == self.pad:
                v.pop()
        return [self.elem.to_toml(x) for x in v]

    def from_toml(self, v, where):
        if not isinstance(v, list):
            raise PresetError(f"{where}: {v!r} is not a list")
        if len(v) > self.n or (len(v) < self.n and not self.trim):
            raise PresetError(f"{where}: {len(v)} values, {'at most ' if self.trim else ''}{self.n} wanted")
        out = [self.elem.from_toml(x, f"{where}[{i}]") for i, x in enumerate(v)]
        return out + [self.pad] * (self.n - len(out))

    def zero(self):
        return [self.elem.zero() for _ in range(self.n)]


class Pool(Array):
    """A sound pool: names, a rare one marked "Name (rare)" (bit 7), padded with 255."""
    def __init__(self, n, names):
        super().__init__(n, Name("u8", names), trim=True, pad=255)

    def to_toml(self, v):
        out = []
        for x in v:
            if x == 255:
                break
            out.append(self.elem.to_toml(x & 127) + (" (rare)" if x & 128 else ""))
        return out

    def from_toml(self, v, where):
        if not isinstance(v, list) or len(v) > self.n:
            raise PresetError(f"{where}: a list of at most {self.n} names wanted")
        out = []
        for i, x in enumerate(v):
            rare = isinstance(x, str) and x.endswith(" (rare)")
            out.append(self.elem.from_toml(x[:-7] if rare else x, f"{where}[{i}]") | (128 if rare else 0))
        return out + [255] * (self.n - len(out))


class Struct:
    """Named members in C order; a member with a default may stay out of the TOML (equal to it, it is left out)."""
    def __init__(self, *members, tuple_form=False):
        self.members = [(m[0], m[1], m[2] if len(m) > 2 else REQUIRED) for m in members]
        self.tuple_form = tuple_form

    def to_toml(self, v):
        if self.tuple_form:
            return [node.to_toml(x) for (_, node, _), x in zip(self.members, v)]
        out = {}
        for (name, node, default), x in zip(self.members, v):
            if default is not REQUIRED and x == default:
                continue
            out[name] = node.to_toml(x)
        return out

    def from_toml(self, v, where):
        if self.tuple_form:
            if not isinstance(v, list) or len(v) != len(self.members):
                raise PresetError(f"{where}: [{', '.join(m[0] for m in self.members)}] wanted")
            return [node.from_toml(x, f"{where}.{name}") for (name, node, _), x in zip(self.members, v)]
        if not isinstance(v, dict):
            raise PresetError(f"{where}: a table wanted")
        known = {m[0] for m in self.members}
        extra = [k for k in v if k not in known]
        if extra:
            raise PresetError(f"{where}: unknown {', '.join(extra)} (known: {', '.join(m[0] for m in self.members)})")
        out = []
        for name, node, default in self.members:
            if name in v:
                out.append(node.from_toml(v[name], f"{where}.{name}"))
            elif default is not REQUIRED:
                out.append(default)
            else:
                raise PresetError(f"{where}: {name} missing")
        return out

    def zero(self):
        return [node.zero() for _, node, _ in self.members]


class Named(Struct):
    """An array whose elements have names (a table keyed by them)."""
    def __init__(self, names, elem):
        self._names, self.elem = names, elem
        self.tuple_form = False

    @property
    def members(self):
        names = self._names() if callable(self._names) else self._names
        return [(n, self.elem, REQUIRED) for n in names]


class Figure(Struct):
    """A bass figure: its steps and its notes, one a hit (a rest counts as a hit); the trailing zeros past the hits stay out."""
    def __init__(self, n):
        super().__init__(("steps", Steps()), ("notes", Array(n, Interval(), trim=True)))

    def to_toml(self, v):
        mask, iv = v
        keep = max(bin(mask).count("1"), max((i + 1 for i, x in enumerate(iv) if x), default=0))
        return {"steps": Steps().to_toml(mask), "notes": [Interval().to_toml(x) for x in iv[:keep]]}


class Groups:
    """An array split into named groups of fixed size (the bass's bank: home, answer, turn); a group's trailing empty
    elements stay out."""
    def __init__(self, elem, groups):
        self.elem, self.groups = elem, groups
        self.n = sum(n for _, n in groups)

    def to_toml(self, v):
        out, i = {}, 0
        for name, n in self.groups:
            part = list(v[i:i + n])
            i += n
            while part and part[-1] == self.elem.zero():
                part.pop()
            out[name] = [self.elem.to_toml(x) for x in part]
        return out

    def from_toml(self, v, where):
        if not isinstance(v, dict) or set(v) - {g for g, _ in self.groups}:
            raise PresetError(f"{where}: a table of {', '.join(g for g, _ in self.groups)} wanted")
        out = []
        for name, n in self.groups:
            part = v.get(name, [])
            if len(part) > n:
                raise PresetError(f"{where}.{name}: at most {n}")
            out += [self.elem.from_toml(x, f"{where}.{name}[{i}]") for i, x in enumerate(part)]
            out += [self.elem.zero()] * (n - len(part))
        return out

    def zero(self):
        return [self.elem.zero()] * self.n


class Motion:
    """The bass's motion (dk_bm_t): bars of four beats in three groups (their counts are the struct's nhome, nans, nturn)
    and the lift."""
    ROWS = 8
    LIFT = Struct(("end", Scalar("u8")), ("any", Scalar("u8")), ("oct", Scalar("u8")), ("res", Scalar("u8")),
                  ("code", Scalar("u8")))

    def to_toml(self, v):
        beat, (nh, na, nt), lift = v[0], v[1:4], v[4:]
        bar = Array(4, Beat())
        rows = [bar.to_toml(r) for r in beat]
        if any(any(r) for r in beat[nh + na + nt:]):
            raise PresetError("a motion bar past its groups' counts")
        return {"home": rows[:nh], "answer": rows[nh:nh + na], "turn": rows[nh + na:nh + na + nt],
                "lift": self.LIFT.to_toml(lift)}

    def from_toml(self, v, where):
        if not isinstance(v, dict) or set(v) - {"home", "answer", "turn", "lift"}:
            raise PresetError(f"{where}: home, answer, turn and lift wanted")
        bar = Array(4, Beat())
        rows = [bar.from_toml(r, f"{where}.{g}[{i}]") for g in ("home", "answer", "turn") for i, r in enumerate(v.get(g, []))]
        if len(rows) > self.ROWS:
            raise PresetError(f"{where}: at most {self.ROWS} bars")
        rows += [[0, 0, 0, 0]] * (self.ROWS - len(rows))
        return [rows, len(v.get("home", [])), len(v.get("answer", [])), len(v.get("turn", []))] + \
            self.LIFT.from_toml(v.get("lift"), f"{where}.lift")

    def zero(self):
        return [[[0] * 4] * self.ROWS, 0, 0, 0] + [0] * 5


class SubBeat(Scalar):
    """A beat of the sub motion: its move and how long it takes, "dive 1/8" (high nibble: move, low: length); "hold" alone."""
    def __init__(self):
        super().__init__("u8")

    def to_toml(self, v):
        move, length = SUB_MOVES[v >> 4], SUB_LENGTHS[v & 15]
        return move if move == "hold" else f"{move} {length}"

    def from_toml(self, v, where):
        words = v.split() if isinstance(v, str) else []
        if words == ["hold"]:
            return 0
        if len(words) != 2 or words[0] not in SUB_MOVES or words[1] not in SUB_LENGTHS:
            raise PresetError(f"{where}: {v!r} is not a sub move: hold, or a move and a length, moves {SUB_MOVES[1:]}, lengths {SUB_LENGTHS}")
        return SUB_MOVES.index(words[0]) << 4 | SUB_LENGTHS.index(words[1])


class SubMotion(Motion):
    """The sub motion (dk_sm_t): bars of four beats in three groups, as the bass's motion, and the style's depths."""
    DEPTHS = Struct(("dive_st", Scalar("u8", mul=0.1), 0), ("bend_st", Scalar("u8", mul=0.1), 0), ("swell_db", Scalar("u8"), 0),
                    ("fade_db", Scalar("u8"), 0), ("dip_db", Scalar("u8"), 0), ("gate_db", Scalar("u8"), 0), ("pulse_db", Scalar("u8"), 0),
                    ("close_oct", Scalar("u8", mul=0.1), 0), ("close_ms", Scalar("u8", mul=10), 0))

    def to_toml(self, v):
        beat, (nh, na, nt), depths = v[0], v[1:4], v[4:]
        bar = Array(4, SubBeat())
        rows = [bar.to_toml(r) for r in beat]
        return {"home": rows[:nh], "answer": rows[nh:nh + na], "turn": rows[nh + na:nh + na + nt],
                "depths": self.DEPTHS.to_toml(depths)}

    def from_toml(self, v, where):
        if not isinstance(v, dict) or set(v) - {"home", "answer", "turn", "depths"}:
            raise PresetError(f"{where}: home, answer, turn and depths wanted")
        bar = Array(4, SubBeat())
        rows = [bar.from_toml(r, f"{where}.{g}[{i}]") for g in ("home", "answer", "turn") for i, r in enumerate(v.get(g, []))]
        if len(rows) > self.ROWS:
            raise PresetError(f"{where}: at most {self.ROWS} bars")
        rows += [[0, 0, 0, 0]] * (self.ROWS - len(rows))
        return [rows, len(v.get("home", [])), len(v.get("answer", [])), len(v.get("turn", []))] + \
            self.DEPTHS.from_toml(v.get("depths", {}), f"{where}.depths")

    def zero(self):
        return [[[0] * 4] * self.ROWS, 0, 0, 0] + [0] * 9


U8, I8, U16, I16 = (lambda **k: Scalar("u8", **k)), (lambda **k: Scalar("i8", **k)), (lambda **k: Scalar("u16", **k)), \
    (lambda **k: Scalar("i16", **k))


def ints(ctype, *names):
    return Struct(*[(n, Scalar(ctype)) for n in names])


# ----------------------------------------------------------------------------------------------- the tables ---
class Table:
    """A per-style table: MACRO, where its values sit in a style's file (dotted path), its node, and its kind:
    "style" (one element a style), "piece" (ten a style, in the piece list), "sound" (a row a bass sound, a column a style).
    A style table with a default may stay out of a style's file."""
    def __init__(self, macro, path, node, kind="style", default=REQUIRED):
        self.macro, self.path, self.node, self.kind, self.default = macro, path, node, kind, default


POOL = lambda names: Pool(12, names)
STYLE_NAMES = lambda: [s["name"] for s in style_list()]

ROW = Struct(
    ("tempo", U8()), ("key", Name("u8", KEYS)), ("mode", Name("u8", lambda: NAMES.mode)), ("chord", Name("u8", lambda: NAMES.chord)),
    ("pad_sound", Name("u8", lambda: NAMES.pad)), ("bass_sound", Name("u8", lambda: NAMES.bass)),
    ("lead_sound", Name("u8", lambda: NAMES.lead)), ("pluck_sound", Name("u8", lambda: NAMES.pluck)),
    ("kick_kit", Name("u8", lambda: NAMES.kit)), ("snare_kit", Name("u8", lambda: NAMES.kit)),
    ("hat_kit", Name("u8", lambda: NAMES.kit)), ("perc_kit", Name("u8", lambda: NAMES.kit)),
    ("bass_line", Name("u8", BASS_LINES)),
    ("pad_level", U8()), ("lead_level", U8()), ("bass_level", U8()),
    ("drive", U8()), ("reverb", U8()), ("echo", U8()),
    ("lead_density", U8()), ("pluck_density", U8()), ("evolve", U8()))

TABLES = [
    Table("DK_PIECE_TITLE_TABLE", "title", Text(), "piece"),
    Table("DK_ROWS_TABLE", "", ROW, "piece"),
    Table("DK_PIECE_HARM_TABLE", "", Struct(("drift", U8(), 0), ("octave", I8(), 0), ("wobble", U8(), 0),
                                            ("pluck_rate", Name("u8", ["style"] + PLUCK_RATES), 0)), "piece"),

    Table("DK_PLUCK_POOL_TABLE", "pools.pluck", POOL(lambda: NAMES.pluck)),
    Table("DK_PAD_POOL_TABLE", "pools.pad", POOL(lambda: NAMES.pad)),
    Table("DK_BASS_POOL_TABLE", "pools.bass", POOL(lambda: NAMES.bass)),
    Table("DK_BASS_NEVER_TABLE", "pools.bass_never", Bits("u64", lambda: NAMES.bass)),
    Table("DK_ACID_POOL_TABLE", "pools.lead", POOL(lambda: NAMES.lead)),
    Table("DK_KICK_POOL_TABLE", "pools.kick", POOL(lambda: NAMES.kit)),
    Table("DK_SNARE_POOL_TABLE", "pools.snare", POOL(lambda: NAMES.kit)),
    Table("DK_HAT_POOL_TABLE", "pools.hat", POOL(lambda: NAMES.kit)),
    Table("DK_PERC_POOL_TABLE", "pools.perc", POOL(lambda: NAMES.kit)),
    Table("DK_POOL_KIN_TABLE", "pools.kin", Pool(9, STYLE_NAMES)),

    Table("DK_CHT_TABLE", "chords", Struct(
        ("tonic", U8()), ("cadence_every", U8()), ("cadence_to", U8()), ("back", U8()), ("bars", U8()), ("raised_dominant", U8()),
        ("moves", Array(8, Struct(("from", U8()), ("to", U8()), ("weight", U8()), tuple_form=True), trim=True)),
        ("stay_pct", U8()))),

    Table("DK_PAT_TABLE", "drums.patterns", Struct(
        ("kick", Array(8, Steps())), ("snare", Array(4, Steps())), ("clap", Array(4, Steps())),
        ("hat", Array(8, Steps())), ("open_hat", Array(4, Steps())), ("perc", Array(8, Steps())))),
    Table("DK_GHOST_SN_TABLE", "drums.ghost_snare", Steps()),
    Table("DK_GHOST_KK_TABLE", "drums.ghost_kick", Steps()),
    Table("DK_MOD_TABLE", "drums.step_mods", Bits("u16", STEP_MODS)),
    Table("DK_VAR_TABLE", "drums.variation", Struct(
        ("perc_ghost_steps", Steps()), ("hat_ghost_steps", Steps()), ("ghost_pct", U8()), ("drop_pct", U8()),
        ("fill_end_pct", U8()), ("fill_any_pct", U8()), ("sibling_pct", U8()), ("new_main_pct", U8()),
        ("pair_kick_out", Steps()), ("kick_out_fill_pct", U8()), ("figure_pct", U8(), 0))),
    Table("DK_KICK_ACCENT_TABLE", "drums.kick_accent", Struct(
        ("phrase_pct", U8(special={255: "kit"})), ("arrive", U8()), ("pair_pct", U8()), ("loose_ms", U8()), ("intro_pct", U8()))),
    Table("DK_DUCK_TABLE", "drums.duck", Struct(("depth_pct", I16()), ("release_ms", I16()))),
    Table("DK_DBUS_TABLE", "drums.bus", Struct(
        ("punch_db", I8(), 0), ("body_db", I8(), 0), ("clip_db", U8(), 0), ("hard_pct", U8(), 0), ("out_db", I8(), 0))),
    Table("DK_PERC_PLACE_TABLE", "drums.perc_bars", Struct(
        ("all", U8()), ("all_but_2nd", U8()), ("1st_3rd", U8()), ("2nd_4th", U8()), ("4th", U8()), ("ghost_pct", U8()))),
    Table("DK_LANE_ROAM", "drums.roam_lanes", Bits("u8", LANES)),
    Table("DK_MIX_DRUMS_TABLE", "drums.mix_fader", Bits("u8", TRACKS)),
    Table("DK_LATE_TABLE", "drums.late_ms", Struct(
        ("kick", U8()), ("snare", U8()), ("hat", U8()), ("perc", U8()), ("ghost", U8(), 0))),
    Table("DK_RIDE_TABLE", "drums.ride", Struct(("tail_pct", U8(), 0), ("noise_pct", U8(), 100))),
    Table("DK_AUX_PAN_TABLE", "space.pan_pct", Struct(("hat", I8(), 0), ("perc", I8(), 0), ("pad", U8(), 0))),

    Table("DK_BL_ROOT_TABLE", "bass.root_steps", Steps()),
    Table("DK_BL_RIFF_TABLE", "bass.riff", Figure(4)),
    Table("DK_BL_BANK_TABLE", "bass.bank", Groups(Figure(8), [("home", 4), ("answer", 4), ("turn", 4)])),
    Table("DK_BL_SNAP_TABLE", "bass.bank_snap", Name("u8", ["off", "scale"])),
    Table("DK_BL_OP_TABLE", "bass.changes", ints("u8", "thin", "hold", "lift", "pickup", "shift", "rest")),
    Table("DK_BL_FALL_TABLE", "bass.fall_s", U8(mul=0.1)),
    Table("DK_BL_DRONE_TABLE", "bass.drone", ints("u8", "chance_pct", "most_bars")),
    Table("DK_BASS_LAYERS_TABLE", "bass.layers", Struct(
        ("sub_db", I8()), ("top_db", I8()), ("sine_drive", I8(mul=0.1)), ("sine_h2_pct", I8()), ("top_lowcut_hz", I8(mul=10)))),
    Table("DK_DRONE_LOUD_TABLE", "bass.loudness_db", Named(lambda: NAMES.bass, I8()), "sound"),
    Table("DK_BL_ROLES_TABLE", "bass.roles", Struct(
        ("ghosts", I8()), ("restrikes", I8()), ("level_spread_db", I8()), ("cutoff_spread_oct", I8(mul=0.1)), ("sub_under_db", U8(), 0))),
    Table("DK_BL_END_TABLE", "bass.phrase_end", ints("i8", "up", "dive", "sub_out", "chance_pct")),
    Table("DK_BASS_ARR_TABLE", "bass.arrangement", Struct(
        ("lead_parts", Bits("u8", PARTS)), ("lead_pct", U8()), ("strike_parts", Bits("u8", PARTS)), ("strike_pct", U8()))),
    Table("DK_BASS_WIDTH_TABLE", "bass.width_pct", U8()),
    Table("DK_BBUS_TABLE", "bass.bus", Struct(("clip_db", U8(), 0), ("hard_pct", U8(), 0), ("out_db", I8(), 0))),
    Table("DK_BM_TABLE", "bass.motion", Motion()),
    Table("DK_SM_TABLE", "bass.sub_motion", SubMotion()),

    Table("DK_AC_EXP_TABLE", "lead.expansion", Struct(
        ("mode", Name("i8", ["free", "lock", "answer", "over"])), ("follow_pct", I8()), ("res_pct", I8()), ("lock_pct", I8()))),
    Table("DK_AC_ANS_TABLE", "lead.answers", ints("u8", "octave", "fifth", "third", "mirror", "reverse", "rotate", "sparse", "accents")),
    Table("DK_AC_LEN_TABLE", "lead.lengths", Bits("u32", numbered=True)),

    Table("DK_PLUCK_RATE_TABLE", "pluck.rate", Name("u8", PLUCK_RATES)),
    Table("DK_PLUCK_WIDTH_TABLE", "pluck.width_pct", U8()),
    Table("DK_PLUCK_DYN_TABLE", "pluck.dynamics", Struct(
        *[(n, I8()) for n in ("phrase", "head", "half", "beat", "eighth", "sixteenth", "ghost")], ("ghost_pct", U8()))),
    Table("DK_PLUCK_ART_TABLE", "pluck.articulation", ints("u8", "open", "mute", "twice")),
    Table("DK_PLUCK_SPARSE_TABLE", "pluck.sparse", Struct(
        ("soft_db", U8(), 0), ("loud_pct", U8(), 0), ("tone_pct", U8(), 0), ("tone_bars", U8(), 0), ("tone_db", U8(), 0))),
    Table("DK_COMP_TABLE", "pad.stab_steps", Steps()),

    Table("DK_SECT_TABLE", "arrangement.breakdown", Struct(
        *[(n, U8()) for n in ("kick", "hat", "build_bars", "pad_rise", "dub")], ("bass", Name("u8", ["held", "falls", "out"]), 0))),
    Table("DK_OPEN_TABLE", "arrangement.open", Struct(("bars", U8(), 0), ("entry", Name("u8", ["slam", "roll", "either"]), 0))),
    Table("DK_IN_AT_TABLE", "arrangement.intro_order", Named(TRACKS, U8()), default=[40, 6, 52, 20, 62, 82, 0, 72]),
    Table("DK_MOVE_TABLE", "arrangement.moves", Struct(("builds", Bits("u8", BUILDS)), ("drops", Bits("u8", DROPS)))),
    Table("DK_PART_TABLE", "arrangement.parts", Named(PARTS, Struct(
        ("out", Bits("u8", TRACKS)), ("pattern", U8(special={255: "keep"}))))),

    Table("DK_FX_TABLE", "space.fx", Named(
        ["wow", "flutter", "tape_drive", "dull", "vinyl", "crackle", "hiss", "tone", "pump_depth", "pump_release", "pump_every",
         "pump_target"], U8(special={255: "default"}))),
    Table("DK_FX_LOCK_TABLE", "space.latched", Bits("u8", ["vinyl", "tape", "pump", "phaser"])),
    Table("DK_ETIME_TABLE", "space.echo_times", Bits("u8", ["1/8", "3/16", "1/4", "3/8", "1/2", "bar"])),
    Table("DK_RV_TYPE_TABLE", "space.reverb_types", Bits("u8", ["plate", "shimmer", "gated"])),

    Table("DK_COPY_TABLE", "copy", Struct(
        ("levels", U8(), 0), ("pump_pct", U8(), 0), ("reverb", Name("u8", ["all", "pad"]), 0), ("floor", Name("u8", ["off", "on"]), 0),
        ("mood", Name("u8", lambda: NAMES.param, special={255: "none"}), 255), ("mood_swing", I8(), 0))),

    Table("DK_TEMPO_TABLE", "tempo", Struct(("lo", U8()), ("hi", U8()), tuple_form=True)),
    Table("DK_SLOW_TABLE", "slow", Bits("u8", SLOW_LANES), default=0),
    Table("DK_ROAM_TABLE", "roam", Named(lambda: NAMES.knob, Struct(("lo", U8()), ("hi", U8()), tuple_form=True))),

    Table("DK_SIG_TABLE", "signals", Struct(
        ("width_pct", U8(), 0), ("kick", Name("u8", ["kit", "sine"]), 0), ("pulse_pct", U8(), 0),
        ("hats", Name("u8", ["kit", "clicks"]), 0), ("click_lo_hz", U16(), 2700), ("click_hi_hz", U16(), 7000),
        ("ratchet_steps", Steps(), 0),
        ("snare", Name("u8", ["kit", "bursts"]), 0), ("burst_lo_hz", U16(), 600), ("burst_hi_hz", U16(), 4000),
        ("perc", Name("u8", ["kit", "data"]), 0), ("fsk", U8(), 1), ("morse", U8(), 1), ("data", U8(), 1), ("dial", U8(), 1),
        ("lead", Name("u8", ["synth", "bleeps"]), 0), ("bleep_high_pct", U8(), 30), ("bleep_flip_pct", U8(), 20),
        ("high_line_bars", U8(), 0), ("loose_pct", U8(), 0))),
]
TABLE = {t.macro: t for t in TABLES}

# the identity: what DK_GENRES, the style enum, the knob order and DK_DRUMLESS are made of
IDENTITY = ["name", "index", "letter", "knob", "drumless", "about"]


def style_list():
    """The styles' identities from presets/styles, by index (gen.py checks them)."""
    import tomllib
    out = []
    for p in sorted(STYLES.glob("*.toml")):
        d = tomllib.loads(p.read_text(encoding="utf-8"))
        out.append({k: d.get(k) for k in IDENTITY} | {"file": p})
    return sorted(out, key=lambda s: s["index"] if isinstance(s["index"], int) else 999)
