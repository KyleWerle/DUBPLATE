#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""DUBPLATE telemetry logger: reads the status frames the firmware sends over USB-MIDI (SysEx) and writes a CSV.

    python tools/fm1log.py --list                 the MIDI ports
    python tools/fm1log.py                        log to telemetry/fm1_<time>.csv until Ctrl-C (and a live line)
    python tools/fm1log.py --port FM-1 --out x.csv
    python tools/fm1log.py --bench                time float / int / table / flash-versus-RAM loops on the chip (once; a glitch in the music)
    python tools/fm1log.py --selftest             the decoder, without a device

Each row carries the power-on's root, its count, the neural core's digest, the streams' root (replay it on the host with the
scenario command "root 0x..."), and the playing piece's pressing; they print when the first root frame comes, and again after a
power-on; the pressing again when a piece is taken up or regrown. The screen never shows them.

The device sends nothing until this program asks (F0 7D 50 46 01 F7, repeated every 3 s as a keep-alive);
ten seconds without one and it stops. Needs: pip install mido python-rtmidi
"""
import argparse
import csv
import os
import struct
import sys
import time

from dk_styles import KNOB_ORDER, STYLE_NAMES

PREFIX = [0x7D, 0x50, 0x46]
FIELDS = ["seq", "ms", "cpu", "cpu1", "core2", "xruns", "late", "max_us", "last_us", "nested", "shed", "playing",
          "stores", "store_us", "crashes", "renders", "ui_frames", "budget_us", "gap_us", "ui_us", "genre", "piece",
          "p_clear", "p_bassacid", "p_pluck", "w_pad", "p_merge", "p_drums", "p_echo", "w_rev", "p_master", "chunks", "isr_in", "isr_out", "batt"]


def pack7(data):
    acc = nb = 0
    out = []
    for b in data:
        acc |= b << nb
        nb += 8
        while nb >= 7:
            out.append(acc & 0x7F)
            acc >>= 7
            nb -= 7
    if nb:
        out.append(acc & 0x7F)
    return out


def unpack7(data):
    acc = nb = 0
    out = []
    for b in data:
        acc |= (b & 0x7F) << nb
        nb += 7
        if nb >= 8:
            out.append(acc & 0xFF)
            acc >>= 8
            nb -= 8
    return out


def decode(msg):
    """msg: the SysEx data bytes without F0/F7. Returns a dict, or None if it is not a status frame."""
    msg = list(msg)
    if msg[:3] != PREFIX:
        return None
    raw = unpack7(msg[3:])
    n = len(FIELDS) * 4
    if len(raw) < n:
        return None
    d = dict(zip(FIELDS, struct.unpack("<%dI" % len(FIELDS), bytes(raw[:n]))))
    d["chorus"] = d["shed"] >> 8 & 1              # the pad's chorus on the first core (the firmware balances it)
    d["bass"] = d["shed"] >> 9 & 1                # the drone and the acid on the other core
    d["shed"] &= 0xFF
    d["dj"] = d["playing"] >> 1 & 1               # AUTO-DJ on
    d["playing"] &= 1
    return d


BENCH_NAMES = ["float mul-add x10 (flash code)", "float mul-add x10 (RAM code)", "float divide x4", "float<->int x4",
               "table lerp (flash table)", "table lerp (RAM table)", "rational soft clip (1 divide)", "integer chain x4", "RAM copy+sum (per word)"]


EXTRA = ["pk_clear", "pk_bassacid", "pk_pluck", "pk_w_pad", "pk_merge", "pk_drums", "pk_echo", "pk_w_rev", "pk_master", "pk_total", "pk_info",
         "h_lt5", "h_5", "h_6", "h_7", "h_8", "h_9", "h_10", "h_11", "h_ge12",
         "pkr_us", "pkr_stages", "pkr_chunks", "pkr_isr", "pkr_nested", "pkr_where", "pkr_waits",
         "sm_clear", "sm_bassacid", "sm_pluck", "sm_w_pad", "sm_merge", "sm_drums", "sm_echo", "sm_w_rev", "sm_master", "sm_n", "sm_frames"]


DIAG_PIECES = ["bass", "acid", "cm", "fm", "dj", "noise", "padmix", "side", "drums", "bassmix", "echoes", "fxm", "dyn", "clip"]
DIAG = ["d_" + p for p in DIAG_PIECES] + ["ds_" + p for p in DIAG_PIECES] + ["hc_lt64", "hc_lt128", "hc_lt256", "hc_256", "r_drain", "r_control", "r_pulse", "r_hits"]


def decode_diag(msg):
    """the third frame (0.14.3 on, F0 7D 50 5B): fourteen pieces inside the stages (us, all chunks: d_*, the chunks shorter than 256 frames again:
    ds_*), the chunk sizes (counts), and the work between chunks (us: drain, control, the clock pulse, the hits that waited)"""
    msg = list(msg)
    if msg[:3] != [0x7D, 0x50, 0x5B]:
        return None
    raw = unpack7(msg[3:])
    n = min(len(DIAG), len(raw) // 4)
    if n < 36:
        return None
    return dict(zip(DIAG, struct.unpack("<%dI" % n, bytes(raw[:4 * n]))))


def decode_entropy(msg):
    """the entropy frame (EN_ENTROPY=1 builds, F0 7D 50 5C): what power-on read, 32 words"""
    msg = list(msg)
    if msg[:3] != [0x7D, 0x50, 0x5C]:
        return None
    raw = unpack7(msg[3:])
    if len(raw) < 128:
        return None
    w = struct.unpack("<32I", bytes(raw[:128]))
    if w[0] != 0x31544E45:
        return None
    half = lambda ws: [x & 0xFFFF for v in ws for x in (v, v >> 16)]
    return {"jedec": "%06X" % w[1], "uid": "".join("%08X" % v for v in w[2:6]),
            "rand": " ".join("%08X%08X" % (w[7 + 2 * k], w[6 + 2 * k]) for k in range(8)),
            "carry": "%08X" % w[22], "seed": "%08X" % w[23],
            "adc": " ".join(str(v) for v in half(w[24:28])), "ticks": " ".join(str(v) for v in half(w[28:32]))}


ROOT = ["root", "boots", "core", "seed", "pressing"]


def decode_root(msg):
    """the root frame (F0 7D 50 5D), five 64-bit words: this power-on's root, the power-on count, the neural core's digest, the
    streams' root they give (a host replays the session with the scenario command "root 0x<seed>"), the playing piece's pressing
    (0: none). The words go to the CSV as hex, the count as a number."""
    msg = list(msg)
    if msg[:3] != [0x7D, 0x50, 0x5D]:
        return None
    raw = unpack7(msg[3:])
    if len(raw) < 40:
        return None
    w = struct.unpack("<5Q", bytes(raw[:40]))
    d = {k: "%016X" % v for k, v in zip(ROOT, w)}
    d["boots"] = w[1]
    return d


def entropy(fin, fout):
    """one boot's power-on readings onto telemetry/entropy.csv (run once after each power-on)"""
    import mido
    arm = mido.Message("sysex", data=PREFIX + [0x01])
    t_end, last = time.time() + 15, 0.0
    while time.time() < t_end:
        if time.time() - last > 3.0:
            fout.send(arm)
            last = time.time()
        for m in fin.iter_pending():
            e = decode_entropy(m.data) if m.type == "sysex" else None
            if e:
                path = os.path.join("telemetry", "entropy.csv")
                new = not os.path.exists(path)
                os.makedirs("telemetry", exist_ok=True)
                with open(path, "a", newline="") as f:
                    cw = csv.writer(f)
                    if new:
                        cw.writerow(["time"] + list(e))
                    cw.writerow([time.strftime("%Y-%m-%d %H:%M:%S")] + list(e.values()))
                for k, v in e.items():
                    print("%-6s %s" % (k, v))
                print("appended to", path)
                return
        time.sleep(0.02)
    sys.exit("no entropy frame (is it the EN_ENTROPY=1 build?)")


def decode_extra(msg):
    """the second frame: the slowest chunk of the window (its stages in us, its total, its info: step 0-3, size 4-11, tick at start 12, the drone and
    acid on core 2 13, the chorus on core 1 14, shed 15-16, section 17-18), how many renders took <5, 5-6 ... 11-12, >=12 ms, and (0.14.1 on) the
    slowest half dissected: its us, the sum of its chunks' stages, its chunks, the timer interrupt's us inside it and those ticks, its step | the
    main loop's place << 8 (0 between, 1 the UI frame, 2 the USB services) | the half << 12, and its waits for the other core (us); and (0.14.3 on)
    the stages of the chunks shorter than 256 frames (us), how many there were and their frames, so that with the totals each stage's fixed
    cost a chunk can be solved (fm1sum.py). Older firmware sends 20 or 27 words: the rest read 0."""
    msg = list(msg)
    if msg[:3] != [0x7D, 0x50, 0x5A]:
        return None
    raw = unpack7(msg[3:])
    n = min(len(EXTRA), len(raw) // 4)
    if n < 20:
        return None
    d = dict(zip(EXTRA, struct.unpack("<%dI" % n, bytes(raw[:4 * n]))))
    for k in EXTRA[n:]:
        d[k] = 0
    return d


def decode_bench(msg):
    msg = list(msg)
    if msg[:3] != [0x7D, 0x50, 0x47]:
        return None
    raw = unpack7(msg[3:])
    if len(raw) < 64:
        return None
    return struct.unpack("<16I", bytes(raw[:64]))


def show_bench(w):
    bn, tpu = w[0], w[1]
    print("bench: %d turns each, %d ticks per us" % (bn, tpu))
    base = w[9] / bn
    for k, name in enumerate(BENCH_NAMES):
        n = bn if k < 8 else (bn // 64) * 256
        per = w[2 + k] / n
        print("  %-34s %8.2f ticks/turn = %7.1f ns  (%.2fx the int chain)" % (name, per, per / tpu * 1000, per / base))
    if w[3]:
        print("  RAM code runs the float loop in %.0f%% of flash code's time" % (100.0 * w[3] / w[2]))
    if w[7]:
        print("  RAM table is read in %.0f%% of the flash table's time" % (100.0 * w[7] / w[6]))
    print("  cache 0x1EEE008 %08X  0x1EEE00C %08X  0x1EEE010 %08X   PLL 0x16A00 %08X  0x10008 %08X" % tuple(w[11:16]))


def selftest():
    w = list(range(1, len(FIELDS) + 1))
    w[FIELDS.index("playing")] = 3                # playing, AUTO-DJ on
    msg = PREFIX + pack7(struct.pack("<%dI" % len(w), *w))
    d = decode(msg)
    assert d and d.pop("chorus") == 0 and d.pop("bass") == 0 and d.pop("dj") == 1, d
    w[FIELDS.index("playing")] = 1
    assert [d[k] for k in FIELDS] == w, d
    assert decode([0x00, 0x59, 0x11]) is None
    wb = [1500, 240] + [3000 + 100 * k for k in range(9)]
    wb = wb + [7] * 5
    assert decode_bench(PREFIX[:2] + [0x47] + pack7(struct.pack("<16I", *wb))) == tuple(wb)
    we = list(range(1, 21))                       # an older firmware's 20 words: the rest read 0
    ex = decode_extra(PREFIX[:2] + [0x5A] + pack7(struct.pack("<20I", *we)))
    assert ex and [ex[k] for k in EXTRA] == we + [0] * (len(EXTRA) - 20), ex
    we = list(range(1, len(EXTRA) + 1))
    ex = decode_extra(PREFIX[:2] + [0x5A] + pack7(struct.pack("<%dI" % len(we), *we)))
    assert ex and [ex[k] for k in EXTRA] == we, ex
    wd = list(range(1, len(DIAG) + 1))
    dg = decode_diag(PREFIX[:2] + [0x5B] + pack7(struct.pack("<%dI" % len(wd), *wd)))
    assert dg and [dg[k] for k in DIAG] == wd, dg
    wr = [0x0123456789ABCDEF, 42, 0xFEDCBA9876543210, 0x1111222233334444, 0]
    rt = decode_root(PREFIX[:2] + [0x5D] + pack7(struct.pack("<5Q", *wr)))
    assert rt == {"root": "0123456789ABCDEF", "boots": 42, "core": "FEDCBA9876543210", "seed": "1111222233334444",
                  "pressing": "0000000000000000"}, rt
    print("selftest ok:", len(msg) + 2, "bytes a frame")


PANEL = [0x7D, 0x50, 0x49]                      # F0 7D 50 49 r v F7: the panel from the computer (usb.c)
B_HOME, B_LFO, B_PLAY, EN_K3, EN_K4 = 6, 3, 10, 5, 6
SWEEP_PHASE_S = 10.0
SWEEP_DETENT_S = 0.015                           # a fast hand: about 65 detents a second on each knob
STYLE_TRY_S = 6.0                                # a STYLE turn takes 2 s of rest, then lands on the next even bar


def style_detents(order, now, want):
    """the STYLE knob's shortest turn from style now to style want (by index)"""
    n = len(order)
    d = (order.index(want) - order.index(now)) % n
    return d - n if d > n // 2 else d


class Sweep:
    """The unit alone, no hands: into the style asked (the Play screen's STYLE knob), playing, then the Bass page (LFO):
    still, its cutoff and resonance (knobs 3 and 4) swept as fast as hands turn them, still again. Each telemetry row gets its phase."""

    def __init__(self, fout, style):
        import mido
        self.mido, self.fout, self.style = mido, fout, style
        self.order = KNOB_ORDER
        self.phase, self.t_phase, self.t_detent, self.dir, self.travel, self.tries = "setup", 0.0, 0.0, 1, 0, 0

    def send(self, r, v=64):
        self.fout.send(self.mido.Message("sysex", data=PANEL + [r, v]))

    def tap(self, b):
        self.send(16 + b)

    def step(self, now, d):
        """Called with each telemetry frame; returns the phase, or None when the script is done."""
        if self.phase == "setup":
            if self.style is not None and d["genre"] != self.style and self.tries < 3:
                if not self.tries or now - self.t_phase > STYLE_TRY_S:   # on the Play screen (each run ends there): STYLE to the style asked
                    self.send(EN_K4, 64 + style_detents(self.order, d["genre"], self.style))
                    self.tries += 1
                    self.t_phase = now
                return "setup"
            if not d["playing"]:
                if now - self.t_phase > 1.0:
                    self.tap(B_PLAY)
                    self.t_phase = now
                return "setup"
            self.ready(now)
        elapsed = now - self.t_phase
        order = ["still", "swept", "after"]
        if elapsed > SWEEP_PHASE_S:
            k = order.index(self.phase) + 1
            if k == len(order):
                self.tap(B_HOME)
                return None
            self.phase, self.t_phase = order[k], now
        return self.phase

    def ready(self, now):
        """The style playing: open the Bass page and start."""
        self.tap(B_LFO)
        self.phase, self.t_phase = "still", now

    def turn(self, now):
        """Between frames: the knobs' detents while sweeping."""
        if self.phase != "swept" or now - self.t_detent < SWEEP_DETENT_S:
            return
        self.t_detent = now
        self.send(EN_K3, 64 + self.dir)
        self.send(EN_K4, 64 - self.dir)
        self.travel += 1
        if self.travel >= 60:                    # back and forth across most of the range
            self.travel, self.dir = 0, -self.dir


EN_K1 = 3
STAGES = ["p_clear", "p_bassacid", "p_pluck", "w_pad", "p_merge", "p_drums", "p_echo", "w_rev", "p_master"]


class DjRun(Sweep):
    """The unit alone, no hands: into the style asked, playing, AUTO-DJ on (PERFORM's first knob) for the minutes asked, then
    AUTO-DJ back as it was found and back to the Play screen. The load through the drops, fills and builds the DJ plays."""

    def __init__(self, fout, style, minutes, bass=False):
        super().__init__(fout, style)
        self.seconds = 60.0 * minutes
        self.dj_was = None
        self.bass = bass

    def ready(self, now):
        """The style playing, on the Play screen: on to PERFORM."""
        self.tap(B_HOME)
        self.phase, self.t_phase = "dj_on", now

    def step(self, now, d):
        if self.dj_was is None:
            self.dj_was = d["dj"]
        if self.phase == "setup":
            super().step(now, d)
            return "setup"
        if self.phase == "dj_on" and now - self.t_phase > 0.5:
            if not d["dj"]:
                self.send(EN_K1, 65)             # AUTO-DJ on
            if self.bass:
                self.tap(B_LFO)                  # the Bass page (Level), its motion picture drawn the whole run
            self.phase, self.t_phase = "dj", now
            return "dj"
        if self.phase == "dj":
            if now - self.t_phase > self.seconds:
                if self.bass:                    # the Bass page to the Play screen, then PERFORM
                    self.tap(B_HOME)
                    self.phase, self.t_phase = "leave", now
                    return "dj"
                if not self.dj_was:
                    self.send(EN_K1, 63)         # AUTO-DJ off, as it was found
                self.tap(B_HOME)
                return None
            return "dj"
        if self.phase == "leave":
            if now - self.t_phase > 0.5:
                self.tap(B_HOME)
                self.phase, self.t_phase = "leave2", now
            return "dj"
        if self.phase == "leave2":
            if now - self.t_phase > 0.5:
                if not self.dj_was:
                    self.send(EN_K1, 63)         # AUTO-DJ off, as it was found
                self.tap(B_HOME)
                return None
            return "dj"
        return "setup"

    def turn(self, now):
        pass


STYLEMIX_ALONE_S = 20.0                          # a style alone between mixes: its own load, to set the mix's against
STYLEMIX_MAX_S = 120.0                           # a mix not landed by then: the run moves on


class StyleMix(Sweep):
    """The unit alone, no hands: into the style asked, playing, then STYLE one click right, again and again round the knob. With
    the composer on each turn is a style mix; the run waits for its landing (the genre telemetry changes), lets the new style play
    alone a while, then turns again. Each row's phase is "mix A>B" from the turn to the landing, "alone B" after."""

    def __init__(self, fout, style, mixes):
        super().__init__(fout, style)
        self.mixes, self.done, self.cur = mixes, 0, None

    def ready(self, now):
        self.cur = None
        self.phase, self.t_phase = "alone", now

    def step(self, now, d):
        if self.phase == "setup":
            super().step(now, d)
            return "setup"
        if self.cur is None:
            self.cur = d["genre"]
        name = lambda g: STYLE_NAMES[g] if 0 <= g < len(STYLE_NAMES) else str(g)
        if self.phase == "alone":
            if now - self.t_phase > STYLEMIX_ALONE_S:
                if self.done >= self.mixes:
                    return None
                self.send(EN_K4, 65)
                self.phase, self.t_phase = "mix", now
            return "alone " + name(self.cur)
        if d["genre"] != self.cur or now - self.t_phase > STYLEMIX_MAX_S:   # landed (or given up on)
            was, self.cur = self.cur, d["genre"]
            self.done += 1
            self.phase, self.t_phase = "alone", now
            return "mix %s>%s" % (name(was), name(self.cur))
        return "mix %s>%s" % (name(self.cur), name(self.order[(self.order.index(self.cur) + 1) % len(self.order)]))

    def turn(self, now):
        pass


def stylemix_summary(rows):
    """rows: (phase, telemetry frame). The load of each style mix against the two styles alone."""
    print("\nphase                       frames  cpu mean  cpu max  render max ms  xruns  late")
    seen = []
    for p, _ in rows:
        if p != "setup" and p not in seen:
            seen.append(p)
    for ph in seen:
        mine = [d for p, d in rows if p == ph]
        print("%-27s %6d %9.1f %8d %14.1f %6d %5d" % (
            ph, len(mine), sum(d["cpu"] for d in mine) / len(mine), max(d["cpu"] for d in mine),
            max(d["max_us"] for d in mine) / 1000, mine[-1]["xruns"] - mine[0]["xruns"], mine[-1]["late"] - mine[0]["late"]))


def dj_summary(rows):
    """rows: (phase, telemetry frame). The load over the run, and the heaviest frames by stage (us)."""
    mine = [d for p, d in rows if p == "dj"]
    if not mine:
        return
    print("\nAUTO-DJ: %d frames, cpu mean %.1f max %d, slowest render %.1f ms of %.1f, xruns %d, late %d" % (
        len(mine), sum(d["cpu"] for d in mine) / len(mine), max(d["cpu"] for d in mine), max(d["max_us"] for d in mine) / 1000,
        mine[0]["budget_us"] / 1000, mine[-1]["xruns"] - mine[0]["xruns"], mine[-1]["late"] - mine[0]["late"]))
    print("pieces:", sorted({(d["genre"], d["piece"]) for d in mine}))
    print("the ten heaviest frames:")
    print("  cpu  max ms  " + " ".join("%10s" % s for s in STAGES))
    for d in sorted(mine, key=lambda d: -d["cpu"])[:10]:
        print("  %3d  %6.1f  " % (d["cpu"], d["max_us"] / 1000) + " ".join("%10d" % d[s] for s in STAGES))
    print("mean:          " + " ".join("%10d" % (sum(d[s] for d in mine) / len(mine)) for s in STAGES))


def sweep_summary(rows):
    """rows: (phase, telemetry frame). The audio core's load and the UI's frame by phase."""
    print("\nphase    frames  cpu mean  cpu max  render max ms  ui max ms  xruns")
    for ph in ("still", "swept", "after"):
        mine = [d for p, d in rows if p == ph]
        if mine:
            print("%-8s %6d %9.1f %8d %14.1f %10.1f %6d" % (
                ph, len(mine), sum(d["cpu"] for d in mine) / len(mine), max(d["cpu"] for d in mine),
                max(d["max_us"] for d in mine) / 1000, max(d["ui_us"] for d in mine) / 1000,
                mine[-1]["xruns"] - mine[0]["xruns"]))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--port", default="")
    ap.add_argument("--out", default="")
    ap.add_argument("--selftest", action="store_true")
    ap.add_argument("--bench", action="store_true")
    ap.add_argument("--entropy", action="store_true", help="an EN_ENTROPY=1 build: this boot's power-on readings onto telemetry/entropy.csv")
    ap.add_argument("--sweep", action="store_true", help="drive the panel: the Bass page's cutoff and resonance, still, swept fast, still; then stop")
    ap.add_argument("--dj", type=float, default=0, help="drive the panel: AUTO-DJ on for this many minutes, then back as it was")
    ap.add_argument("--bass", action="store_true", help="with --dj: the run on the Bass page (Level), its motion picture drawn")
    ap.add_argument("--stylemix", type=int, default=0, help="drive the panel: this many style mixes, STYLE one click right each (the composer on)")
    ap.add_argument("--style", type=int, default=None, help="with --sweep, --dj or --stylemix: the style to play first, by index: " +
                    ", ".join(f"{i} {n}" for i, n in enumerate(STYLE_NAMES)))
    a = ap.parse_args()
    if a.selftest:
        return selftest()
    import mido
    if a.list:
        print("in :", mido.get_input_names())
        print("out:", mido.get_output_names())
        return
    ins, outs = mido.get_input_names(), mido.get_output_names()
    key = a.port.lower()
    pick = lambda names: next((n for n in names if (key and key in n.lower()) or (not key and any(s in n.lower() for s in ("fm-1", "fm1", "perf", "m-vave", "mvave")))), None)
    pin, pout = pick(ins), pick(outs)
    if not pin or not pout:
        sys.exit("no FM-1 MIDI port found (ports: in %s, out %s). Use --port NAME." % (ins, outs))
    out = a.out or os.path.join("telemetry", time.strftime("fm1_%Y%m%d_%H%M%S.csv"))
    print("in:", pin, "| out:", pout, "| csv:", out)
    if a.entropy:
        return entropy(mido.open_input(pin), mido.open_output(pout))
    if a.bench:
        fin, fout = mido.open_input(pin), mido.open_output(pout)
        fout.send(mido.Message("sysex", data=PREFIX + [0x02]))
        t_end = time.time() + 5
        while time.time() < t_end:
            for m in fin.iter_pending():
                if m.type == "sysex":
                    w = decode_bench(m.data)
                    if w:
                        return show_bench(w)
            time.sleep(0.02)
        sys.exit("no answer (is it the build with the bench?)")
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    fin, fout = mido.open_input(pin), mido.open_output(pout)
    arm = mido.Message("sysex", data=PREFIX + [0x01])
    last_arm = 0.0
    prev = None
    extra = {}
    t0 = time.time()
    sweep = (DjRun(fout, a.style, a.dj, a.bass) if a.dj else StyleMix(fout, a.style, a.stylemix) if a.stylemix else
             Sweep(fout, a.style) if a.sweep else None)
    swept = []
    with open(out, "w", newline="") as f:
        cw = csv.writer(f)
        cw.writerow(["t"] + FIELDS + ["chorus", "bass"] + EXTRA + DIAG + ROOT + ["event"])
        diag = {}
        root = {}                                 # the last root frame: it holds until the unit powers on again
        try:
            while True:
                now = time.time()
                if sweep:
                    sweep.turn(now)
                if now - last_arm > 3.0:
                    fout.send(arm)
                    last_arm = now
                for m in fin.iter_pending():
                    if m.type != "sysex":
                        continue
                    d = decode(m.data)
                    if not d:
                        ex = decode_extra(m.data)
                        rt = None if ex else decode_root(m.data)
                        if ex:
                            extra = ex
                        elif rt:
                            if not root or rt["root"] != root["root"] or rt["boots"] != root["boots"]:
                                print("\npower-on %d: root %s, core %s, streams' root %s (replay on the host: root 0x%s), pressing %s" % (
                                    rt["boots"], rt["root"], rt["core"], rt["seed"], rt["seed"], rt["pressing"]))
                            elif rt["pressing"] != root["pressing"]:
                                print("\npressing %s (a piece taken up or regrown)" % rt["pressing"])
                            root = rt
                        else:
                            dg = decode_diag(m.data)
                            if dg:
                                diag = dg
                        continue
                    ev = []
                    if prev:
                        if d["xruns"] > prev["xruns"]:
                            ev.append("XRUN+%d" % (d["xruns"] - prev["xruns"]))      # a half that was never rendered: its buffer played again
                        if d["late"] > prev["late"]:
                            ev.append("LATE+%d" % (d["late"] - prev["late"]))        # a render that ran past its half (the next one started at once)
                        if d["stores"] > prev["stores"]:
                            ev.append("FLASH(%dus)" % d["store_us"])
                        if d["seq"] != prev["seq"] + 1:
                            ev.append("LOST%d" % (d["seq"] - prev["seq"] - 1))
                        if d["shed"] != prev["shed"]:
                            ev.append("SHED%d" % d["shed"])
                        if d["crashes"] != prev["crashes"]:
                            ev.append("CRASH")
                    if d["max_us"] > d["budget_us"]:
                        ev.append("OVER")
                    if d["gap_us"] > 20000:
                        ev.append("GAP%dms" % (d["gap_us"] // 1000))
                    if sweep:
                        ph = sweep.step(now, d)
                        if ph is None:
                            raise KeyboardInterrupt
                        swept.append((ph, d))
                        ev.append("PHASE:" + ph)
                    prev = d
                    cw.writerow(["%.2f" % (now - t0)] + [d[k] for k in FIELDS] + [d["chorus"], d["bass"]] + [extra.get(k, 0) for k in EXTRA] +
                                [diag.get(k, 0) for k in DIAG] + [root.get(k, "") for k in ROOT] + [" ".join(ev)])
                    extra = {}
                    diag = {}
                    f.flush()
                    print("\r%6.1fs cpu %3d%% c1 %3d%% xr %-4d max %5.1fms/%.1f gap %5.1fms ui %5.1fms shed %d %s        " % (
                        now - t0, d["cpu"], d["cpu1"], d["xruns"], d["max_us"] / 1000, d["budget_us"] / 1000,
                        d["gap_us"] / 1000, d["ui_us"] / 1000, d["shed"], " ".join(ev)), end="", flush=True)
                time.sleep(0.01)
        except KeyboardInterrupt:
            pass
        finally:
            try:
                fout.send(mido.Message("sysex", data=PREFIX + [0x00]))
            except Exception:
                pass
    if swept:
        (dj_summary if a.dj else stylemix_summary if a.stylemix else sweep_summary)(swept)
    print("\nwritten:", out)


if __name__ == "__main__":
    main()
    sys.stdout.flush()
    os._exit(0)                                  # (the MIDI input's callback thread can hold the interpreter open at exit on Windows)
