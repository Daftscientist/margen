#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# Phase 1 acceptance (docs/PHASE1-GOAL.md "Done means"). Prints PASS, FAIL or TODO per criterion and
# exits 0 only when every criterion passes. TODO means the check is not written yet and counts as failure.
# Each milestone replaces the matching TODO with a real check.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

failed=0
report() { # name status detail
  printf '%-4s %-5s %s\n' "$1" "$2" "$3"
  [ "$2" = PASS ] || failed=1
}
todo() { report "$1" TODO "$2 (check not implemented yet)"; }

# D1 Build: Release build of every Margen target; our own code builds with -Wall -Wextra -Werror (set in CMake).
if JOBS="${JOBS:-3}" scripts/build.sh margen_smoke margen_render margen_reftest >/tmp/check-d1.log 2>&1; then
  report D1 PASS "all Margen targets build in Release"
else
  report D1 FAIL "build failed, see /tmp/check-d1.log"
fi

todo D2 "no JavaScriptCore symbols, no bindings/js, script inert"
todo D3 "no network libraries or syscalls"
todo D4 "dropped subsystems absent (scripts/check-removed.sh)"
todo D5 "feature tests F01 to F28"

# D6 Parity ratchet and D7 determinism: three full runs, identical results, golden still passing.
rm -rf build/reftests/runs/full-check-phase1* 2>/dev/null
if scripts/run-reftests.sh --tier full --workers 2 --repeat 3 --name check-phase1 >/tmp/check-d6.log 2>&1; then
  if grep -q "differing between runs: 0" /tmp/check-d6.log; then
    report D7 PASS "three full runs give identical results"
  else
    report D7 FAIL "results differ between runs: $(grep determinism /tmp/check-d6.log)"
  fi
  if python3 -I scripts/ratchet.py check tests/golden/reftest-pass.txt build/reftests/runs/full-check-phase1-1/pass.txt >/tmp/check-d6r.log 2>&1; then
    report D6 PASS "$(tail -2 /tmp/check-d6r.log | head -1)"
  else
    report D6 FAIL "$(head -3 /tmp/check-d6r.log | tr '\n' ' ')"
  fi
else
  report D6 FAIL "reftest run failed, see /tmp/check-d6.log"
  report D7 FAIL "reftest run failed"
fi

todo D8 "full tier under ASan and UBSan"
todo D9 "fuzz smoke"
todo D10 "viewer and headless screenshots"
todo D11 "docs/PHASE1-REPORT.md with an empty known-issues section"
todo D12 "hygiene: clean tree, STUBS.md only Phase 2 entries"
todo D13 "snapshot schema, F24 to F28, core and full profiles"

echo
if [ "$failed" = 0 ]; then echo "PHASE 1 ACCEPTANCE: ALL PASS"; else echo "PHASE 1 ACCEPTANCE: NOT YET"; fi
exit "$failed"
