#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The release manifest: what a release package is and the source it came from, written next to it.

  python3 tools/release_manifest.py VERSION PACKAGE --tested 0|1     (tools/release.sh runs it)

build/DUBPLATE-VERSION.json holds the version, the package's identity, size and SHA-256, the source commit, whether the
working tree was clean and whether the tests ran on this package. The site's installer checks the download against the
size and SHA-256; tools/release_tag.sh tags only a clean, tested release."""
import argparse
import hashlib
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "web"))
from make_site import product_of  # noqa: E402


def git(*args):
    return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True, check=True).stdout.strip()


ap = argparse.ArgumentParser()
ap.add_argument("version")
ap.add_argument("package", type=Path)
ap.add_argument("--tested", type=int, choices=(0, 1), required=True)
a = ap.parse_args()
raw = a.package.read_bytes()
manifest = {
    "version": a.version,
    "product": product_of(raw),
    "package": a.package.name,
    "size": len(raw),
    "sha256": hashlib.sha256(raw).hexdigest(),
    "commit": git("rev-parse", "HEAD"),
    "clean": git("status", "--porcelain", "--untracked-files=no") == "",
    "tested": bool(a.tested),
}
out = a.package.with_suffix(".json")
out.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8", newline="\n")
print(f"manifest {out}: {manifest['product']}, {manifest['size']} B, sha256 {manifest['sha256'][:16]}..., "
      f"{manifest['commit'][:7]}{'' if manifest['clean'] else ' (changes in the tree)'}, "
      f"{'tested' if manifest['tested'] else 'NOT tested'}")
