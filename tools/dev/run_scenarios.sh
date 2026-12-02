#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Run host scenarios in parallel, one per core, and print "  ok   scenario-NAME" or "  FAIL scenario-NAME" in name order
# (the lines run_tests.sh prints). Needs build/host/amb_host (host/build_host.sh). Exit 1 if any fails.
#   tools/dev/run_scenarios.sh            every tests/scenarios/*.amb
#   tools/dev/run_scenarios.sh rec hold   only those
cd "$(dirname "$0")/../.." || exit 1
OUT=build/host
mkdir -p "$OUT" build/scenarios
if [ $# -eq 0 ]; then
    set -- $(ls tests/scenarios/*.amb | sed 's|.*/||; s|\.amb$||')
fi
printf '%s\n' "$@" | xargs -P "$(nproc)" -I{} sh -c '
    mkdir -p "build/scenarios/{}"
    if build/host/amb_host "tests/scenarios/{}.amb" "build/scenarios/{}" > "build/host/scenario-{}.log" 2>&1; then
        echo ok > "build/host/scenario-{}.res"
    else
        echo FAIL > "build/host/scenario-{}.res"
    fi'
FAIL=0
NOK=0
NFAIL=0
for n in "$@"; do
    if [ "$(cat "$OUT/scenario-$n.res" 2>/dev/null)" = ok ]; then
        echo "  ok   scenario-$n"
        NOK=$((NOK + 1))
    else
        echo "  FAIL scenario-$n (see $OUT/scenario-$n.log)"
        tail -15 "$OUT/scenario-$n.log" | sed 's/^/       /'
        FAIL=1
        NFAIL=$((NFAIL + 1))
    fi
done
echo "scenarios: $NOK ok, $NFAIL FAIL"
exit $FAIL
