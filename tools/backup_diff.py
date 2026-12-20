"""Compare two DUBPLATE backups object by object: which objects differ, and where the metadata does.

    py -3.11 tools/backup_diff.py BEFORE.p1bak AFTER.p1bak
"""
import argparse
from pathlib import Path

from fm1_backup import decode


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("before", type=Path)
    ap.add_argument("after", type=Path)
    args = ap.parse_args()
    info_a, objs_a = decode(args.before.read_bytes())
    info_b, objs_b = decode(args.after.read_bytes())
    for k in sorted(set(info_a) | set(info_b)):
        if info_a.get(k) != info_b.get(k):
            print(f"info {k}: {info_a.get(k)} -> {info_b.get(k)}")
    a, b = dict(objs_a), dict(objs_b)
    same = 0
    for oid in sorted(set(a) | set(b)):
        if a.get(oid) == b.get(oid):
            same += 1
            continue
        da, db = a.get(oid, b""), b.get(oid, b"")
        diff = sum(x != y for x, y in zip(da, db)) + abs(len(da) - len(db))
        print(f"object {oid}: {len(da)} -> {len(db)} bytes, {diff} differ")
    print(f"{same} of {len(set(a) | set(b))} objects identical")


if __name__ == "__main__":
    main()
