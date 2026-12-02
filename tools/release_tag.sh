#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Tag a release vVERSION, the last step of `just release VERSION`: only when its manifest (tools/release_manifest.py) says
# the package was built from a clean tree and tested, and HEAD is still the commit it was built from.
# GPL-3 section 6: each release names the exact source it was built from.
#   tools/release_tag.sh VERSION
set -eu
cd "$(dirname "$0")/.."
V="${1:?usage: tools/release_tag.sh VERSION}"
M="build/DUBPLATE-$V.json"
[ -f "$M" ] || { echo "not tagged: no $M (run tools/release.sh $V)"; exit 1; }
PY=python3
$PY -c "" >/dev/null 2>&1 || PY="py -3.11"            # (on Windows python3 can be the Store's stub)
field() { $PY -c "import json, sys; v = json.load(open(sys.argv[1]))[sys.argv[2]]; print(str(v).lower() if isinstance(v, bool) else v)" "$M" "$1"; }
[ "$(field clean)" = true ] || { echo "not tagged: built from a working tree with changes"; exit 1; }
[ "$(field tested)" = true ] || { echo "not tagged: built without the tests"; exit 1; }
[ "$(field commit)" = "$(git rev-parse HEAD)" ] || { echo "not tagged: HEAD moved since the build ($(field commit | cut -c1-7))"; exit 1; }
git tag -a "v$V" -m "DUBPLATE $V ($(field product), sha256 $(field sha256))"
echo "tagged v$V: push it with git push origin v$V"
echo "release notes: link the source, https://github.com/KyleWerle/DUBPLATE/tree/v$V"
