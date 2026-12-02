#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Save a backup of what a DUBPLATE FM-1 has stored (the settings, the voices, the globals, each style's bank and
recordings) over USB-MIDI, as the installer page's Save a backup does: the same .p1bak file, which the page restores.

  fm1_backup.py OUT.p1bak [--port NAME]
  fm1_backup.py IN.p1bak --restore [--port NAME]     (every object checked first, then written; the FM-1 restarts)

The protocol is firmware/src/backup_proto.h; the objects and the file are web/fm1backup.js. Needs mido with
python-rtmidi. Exit codes: 0 saved, 1 the FM-1 went quiet or nothing is stored, 3 FM-1 not found."""
import argparse
import json
import sys
import time
import zlib
from datetime import datetime, timezone
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fm1_install as I  # noqa: E402
from dk_styles import STYLE_NAMES  # noqa: E402

OBJ_BANK, OBJ_RECS, FRAME, CHUNK = 5, 21, 64, 256
OBJECTS = [(2, "settings"), (3, "voices"), (4, "globals")] + \
          [(OBJ_BANK + i, n) for i, n in enumerate(STYLE_NAMES)] + [(OBJ_RECS + i, n + " recordings") for i, n in enumerate(STYLE_NAMES)]


def bk_sum(a):
    return (128 - (sum(a) & 0x7F)) & 0x7F


def parse_frame(d):
    """F0 7D 50 43 obj idx(2) len(2) n(2) [2n nibbles] chk F7 -> (obj, idx, len, bytes), or None when damaged"""
    if len(d) < 13 or d[:4] != b"\xF0\x7D\x50\x43" or d[-1] != 0xF7:
        return None
    n = d[9] << 7 | d[10]
    if len(d) != 13 + 2 * n or bk_sum(d[4:11 + 2 * n]) != d[11 + 2 * n]:
        return None
    nib = d[11:11 + 2 * n]
    if any(x > 15 for x in nib):
        return None
    return d[4], d[5] << 7 | d[6], d[7] << 7 | d[8], bytes(nib[2 * k] << 4 | nib[2 * k + 1] for k in range(n))


def read_object(link, obj):
    """the object's bytes (b"": none stored), or None when the FM-1 goes quiet"""
    link.drain()
    link.send(bytes([0xF0, 0x7D, 0x50, 0x42, 0x01, obj & 0x7F, 0xF7]))
    got, end = {}, time.time() + 3
    while time.time() < end:
        d = link.read(end - time.time())
        f = parse_frame(d) if d else None
        if not f or f[0] != obj:
            continue
        _, idx, length, data = f
        if length == 0:
            return b""
        got[idx] = data
        end = time.time() + 3
        if len(got) == -(-length // FRAME):
            out = b"".join(got.get(i, b"") for i in range(len(got)))
            return out if len(out) == length else None
    return None


def encode(objs, info):
    """the page's file (bkEncode): P1BK, version 1, the count, JSON, each object (id, length, bytes), CRC-32"""
    meta = json.dumps(info).encode()
    out = bytearray(b"P1BK" + bytes([1, len(objs), len(meta) & 255, len(meta) >> 8]) + meta)
    for oid, data in objs:
        out += bytes([oid, len(data) & 255, len(data) >> 8]) + data
    return bytes(out) + zlib.crc32(out).to_bytes(4, "little")


def decode(raw):
    """the page's file back (bkDecode) -> (info, [(id, bytes)])"""
    if raw[:4] != b"P1BK" or raw[4] != 1 or zlib.crc32(raw[:-4]) != int.from_bytes(raw[-4:], "little"):
        raise SystemExit("not a DUBPLATE backup, or a damaged one")
    count, ml = raw[5], raw[6] | raw[7] << 8
    info, q, objs = json.loads(raw[8:8 + ml] or b"{}"), 8 + ml, []
    for _ in range(count):
        oid, n = raw[q], raw[q + 1] | raw[q + 2] << 8
        objs.append((oid, raw[q + 3:q + 3 + n]))
        q += 3 + n
    return info, objs


def wait_ack(link, obj, ms):
    """the answer to a chunk or a check or write (F0 7D 50 44 obj idx status F7): its status, or None"""
    end = time.time() + ms / 1000
    while time.time() < end:
        d = link.read(end - time.time())
        if d and len(d) == 8 and d[:4] == b"\xF0\x7D\x50\x44" and d[4] == obj:
            return d[6]
    return None


def send_object(link, oid, data, last, wait_ms):
    """an object's chunks (42 03), then check (42 06) or write (42 04); False when the unit refuses or goes quiet"""
    n = len(data)
    for idx in range(-(-n // CHUNK)):
        part = data[idx * CHUNK:(idx + 1) * CHUNK]
        body = [oid, idx >> 7 & 0x7F, idx & 0x7F, n >> 7 & 0x7F, n & 0x7F, len(part) >> 7 & 0x7F, len(part) & 0x7F]
        for b in part:
            body += [b >> 4, b & 15]
        link.drain()
        link.send(bytes([0xF0, 0x7D, 0x50, 0x42, 0x03, *body, bk_sum(body), 0xF7]))
        if wait_ack(link, oid, 3000) != 0:
            return False
    link.drain()
    link.send(bytes([0xF0, 0x7D, 0x50, 0x42, last, oid, n >> 7 & 0x7F, n & 0x7F, 0xF7]))
    return wait_ack(link, oid, wait_ms) == 0


def restore(link, path, skip_refused=False):
    """every object checked first (one refused and nothing is written; skip_refused: it is left out and the rest go on),
    then each written, then the restart the unit needs"""
    info, objs = decode(path.read_bytes())
    if info.get("app") != "DUBPLATE":
        print("a backup from another firmware: not restored", file=sys.stderr)
        return 1
    names = dict(OBJECTS)
    keep = []
    for oid, data in objs:
        if send_object(link, oid, data, 0x06, 3000):
            keep.append((oid, data))
        elif skip_refused:
            print(f"  {names.get(oid, oid):22} {len(data):5} B  refused at the check (a form this firmware does not read): left out")
        else:
            print(f"{names.get(oid, oid)}: refused at the check; nothing written", file=sys.stderr)
            return 1
    objs = keep
    for oid, data in objs:
        ok = send_object(link, oid, data, 0x04, 10000)
        print(f"  {names.get(oid, oid):22} {len(data):5} B  {'written' if ok else 'NOT WRITTEN'}")
        if not ok:
            link.send(bytes([0xF0, 0x7D, 0x50, 0x42, 0x05, 0xF7]))
            return 1
    link.send(bytes([0xF0, 0x7D, 0x50, 0x42, 0x05, 0xF7]))   # (the unit locks its store after a restore until it restarts)
    print(f"restored {len(objs)} objects from {path}; the FM-1 restarts")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("out", type=Path)
    ap.add_argument("--port", default="FM-1")
    ap.add_argument("--restore", action="store_true", help="write the backup OUT back to the FM-1 instead")
    ap.add_argument("--skip-refused", action="store_true", help="with --restore: leave out the objects the FM-1 refuses at the check")
    a = ap.parse_args()
    backend = I.MidoBackend()
    ins = [n for n in backend.input_names() if a.port.lower() in n.lower()]
    if not ins:
        print(f"no MIDI input with {a.port!r} in its name", file=sys.stderr)
        return 3
    link = backend.open(ins[0], I.pair_output(ins[0], backend.output_names()))
    if a.restore:
        try:
            return restore(link, a.out, a.skip_refused)
        finally:
            link.close()
    try:
        objs = []
        for oid, name in OBJECTS:
            data = read_object(link, oid)
            if data is None:
                print(f"{name}: no answer", file=sys.stderr)
                return 1
            print(f"  {name:22} {len(data):5} B")
            if data:
                objs.append((oid, data))
    finally:
        link.close()
    if not objs:
        print("nothing stored", file=sys.stderr)
        return 1
    a.out.write_bytes(encode(objs, {"app": "DUBPLATE", "page": "fm1_backup.py",
                                    "created": datetime.now(timezone.utc).isoformat(timespec="seconds")}))
    print(f"backup {a.out}: {len(objs)} objects")
    return 0


if __name__ == "__main__":
    sys.exit(main())
