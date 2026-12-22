#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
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
if JOBS="${JOBS:-3}" scripts/build.sh margen_smoke margen_render margen_reftest margen_features margen_snapshot margen_drive margen_view >/tmp/check-d1.log 2>&1; then
  report D1 PASS "all Margen targets build in Release"
else
  report D1 FAIL "build failed, see /tmp/check-d1.log"
fi

# The feature tests run once, right after the build: D2 (F17 script inertness), D3 (their font config and strace run)
# and D5 all read build/features/results.tsv.
if scripts/run-features.sh >/tmp/check-d5.log 2>&1; then d5_run=ok; else d5_run=bad; fi

# D2 No JS: no JSC symbols in any binary or library, no JavaScriptCore in the build graph, no bindings/js, scripts inert (F17).
if scripts/check-removed.sh d2 >/tmp/check-d2.log 2>&1; then report D2 PASS "no JSC symbols, no JavaScriptCore target, no bindings/js, F17 passes"; else report D2 FAIL "see /tmp/check-d2.log"; fi
# D3 No network: no socket is created and nothing connects (strace), and no network library is linked.
if scripts/check-network.sh >/tmp/check-d3.log 2>&1; then d3_run=ok; else d3_run=bad; fi
linked=$(for b in margen_features margen_render margen_reftest; do ldd "build/htmlcss/bin/$b" 2>/dev/null; done | grep -E "libsoup|libcurl|libnghttp" | awk '{print $1}' | sort -u | tr '\n' ' ')
if [ "$d3_run" = ok ] && [ -z "$linked" ]; then
  report D3 PASS "no sockets created or connected; no network library linked"
else
  report D3 FAIL "syscall check: $d3_run; network libraries linked: ${linked:-none}"
fi
# D4 Dropped subsystems absent from the tree, build graph and binaries.
if scripts/check-removed.sh d4 >/tmp/check-d4.log 2>&1; then report D4 PASS "dropped subsystems are absent from tree, build graph and binaries"; else report D4 FAIL "see /tmp/check-d4.log"; fi
# D5 Kept features work: every golden feature test passes (the run happened right after D1).
passed=$(awk -F'\t' '$2=="PASS"' build/features/results.tsv 2>/dev/null | wc -l)
missing=""
for f in $(cat tests/golden/features-pass.txt); do grep -q "^$f	PASS" build/features/results.tsv 2>/dev/null || missing="$missing $f"; done
if [ "$d5_run" = ok ] && [ -z "$missing" ]; then
  report D5 PASS "all $(wc -l < tests/golden/features-pass.txt) golden feature tests pass ($passed passing)"
else
  report D5 FAIL "$passed pass; golden tests not passing or missing:${missing:- none}"
fi

# D6 Parity ratchet and D7 determinism: three full runs, identical results, golden still passing.
rm -rf build/reftests/runs/full-check-phase1* 2>/dev/null
if scripts/run-reftests.sh --tier full --workers "${REFTEST_WORKERS:-2}" --repeat 3 --name check-phase1 >/tmp/check-d6.log 2>&1; then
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

# D8 Memory safety: build the ASan+UBSan tree (scripts/configure.sh --sanitize), run the full tier there, zero reports.
if [ "${SKIP_SANITIZERS:-0}" = 1 ]; then
  report D8 FAIL "skipped (SKIP_SANITIZERS=1)"
else
  ( [ -f build/asan/build.ninja ] || scripts/configure.sh --sanitize ) >/tmp/check-d8.log 2>&1
  if BUILD_DIR=build/asan JOBS="${JOBS:-3}" scripts/build.sh margen_reftest margen_features >>/tmp/check-d8.log 2>&1 \
     && ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=print_stacktrace=1 BUILD_DIR=build/asan scripts/run-reftests.sh --tier full --workers "${REFTEST_WORKERS:-2}" --name check-asan >>/tmp/check-d8.log 2>&1 \
     && ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=print_stacktrace=1 BUILD_DIR=build/asan scripts/run-features.sh >>/tmp/check-d8.log 2>&1; then
    n=$(cat build/reftests/runs/full-check-asan/worker-stderr.log build/features/stderr.log 2>/dev/null | grep -cE "ERROR: AddressSanitizer|runtime error")
    if [ "$n" -eq 0 ]; then report D8 PASS "full tier and features under ASan+UBSan: zero reports"; else report D8 FAIL "$n sanitizer reports (see build/reftests/runs/full-check-asan/worker-stderr.log)"; fi
  else
    report D8 FAIL "sanitizer build or run failed, see /tmp/check-d8.log"
  fi
fi
# D9 Fuzz smoke: both libFuzzer harnesses 20 minutes each, zero crashes/timeouts/OOM (FUZZ_SECONDS to shorten for dry runs only).
if [ "${SKIP_FUZZ:-0}" = 1 ]; then
  report D9 FAIL "skipped (SKIP_FUZZ=1)"
elif ( grep -q "MARGEN_FUZZ:BOOL=ON" build/asan/CMakeCache.txt 2>/dev/null || cmake -DMARGEN_FUZZ=ON build/asan ) >/tmp/check-d9.log 2>&1 \
     && BUILD_DIR=build/asan JOBS="${JOBS:-3}" scripts/build.sh margen_fuzz_html margen_fuzz_css >>/tmp/check-d9.log 2>&1 \
     && scripts/run-fuzz.sh "${FUZZ_SECONDS:-1200}" >>/tmp/check-d9.log 2>&1; then
  report D9 PASS "$(tr '\n' ';' < build/fuzz/summary.txt)"
else
  report D9 FAIL "$(tr '\n' ';' < build/fuzz/summary.txt 2>/dev/null) see /tmp/check-d9.log"
fi
# D10 Viewer: headless screenshots byte-identical across runs; scripted SDL window session (offscreen and X11 under Xvfb).
if scripts/check-viewer.sh >/tmp/check-d10.log 2>&1; then
  report D10 PASS "$(grep -E 'headless screenshots|scripted session' /tmp/check-d10.log | tr '\n' ';')"
else
  report D10 FAIL "viewer check failed, see /tmp/check-d10.log"
fi
# D13 Snapshot and profiles: generated header and schema document current, F24 to F28 pass, and the core and full
# profiles build and pass their suites (scripts/check-profiles.sh; sizes in build/profiles/sizes.txt).
d13_missing=""
scripts/gen-snapshot-schema.sh --check >/tmp/check-d13.log 2>&1 || d13_missing="$d13_missing generated-header"
if [ -f scripts/check-snapshot-doc.py ]; then
  python3 -I scripts/check-snapshot-doc.py >>/tmp/check-d13.log 2>&1 || d13_missing="$d13_missing snapshot-doc"
fi
for i in 24 25 26 27 28; do grep -q "^F$i	PASS" build/features/results.tsv 2>/dev/null || d13_missing="$d13_missing F$i"; done
if [ -n "$d13_missing" ]; then
  report D13 FAIL "not passing:$d13_missing"
elif [ ! -x scripts/check-profiles.sh ]; then
  report D13 FAIL "scripts/check-profiles.sh is missing or not executable"
elif scripts/check-profiles.sh >/tmp/check-d13p.log 2>&1; then
  report D13 PASS "snapshot checks pass; core and full profiles build and pass their suites (build/profiles/sizes.txt)"
else
  report D13 FAIL "profile check failed, see /tmp/check-d13p.log"
fi
# D11 Report: generated from this run's data; its Known issues section must say None.
if python3 -I scripts/gen-report.py --run build/reftests/runs/full-check-phase1-1 --asan build/reftests/runs/full-check-asan \
     --build-log /tmp/check-d1.log >/tmp/check-d11.log 2>&1 && sed -n '/^## Known issues/,$p' docs/PHASE1-REPORT.md | grep -qx "None."; then
  report D11 PASS "docs/PHASE1-REPORT.md generated; Known issues: None"
else
  report D11 FAIL "report has open known issues or failed: $(tail -1 /tmp/check-d11.log)"
fi
# D12 Hygiene: no uncommitted changes besides the generated report; every STUBS.md row is a "Phase 2 restores" row.
dirty=$(git status --porcelain | grep -v " docs/PHASE1-REPORT.md$" | wc -l)
bad_stubs=$(grep -E "^\| " docs/STUBS.md | grep -vE "^\| Stub \||^\|---" | grep -vc "Phase 2 restores")
if [ "$dirty" -eq 0 ] && [ "$bad_stubs" -eq 0 ]; then
  report D12 PASS "clean tree; STUBS.md has only Phase 2 restores rows"
else
  report D12 FAIL "uncommitted files: $dirty; STUBS.md rows that are not Phase 2 restores: $bad_stubs"
fi

echo
if [ "$failed" = 0 ]; then echo "PHASE 1 ACCEPTANCE: ALL PASS"; else echo "PHASE 1 ACCEPTANCE: NOT YET"; fi
exit "$failed"
