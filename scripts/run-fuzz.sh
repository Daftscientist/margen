#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# D9 fuzz smoke: run each libFuzzer harness for a fixed time, seeded from the reftest corpus.
# Usage: scripts/run-fuzz.sh [SECONDS=1200]     needs a tree configured with --sanitize --fuzz and built
#   env: BUILD_DIR  tree holding bin/margen_fuzz_* (default build/asan; use the coverage-instrumented
#                   build/fuzz tree on the build container, where OUT must then be set elsewhere)
#        OUT        output directory, relative to the repo (default build/fuzz)
#        HARNESSES  default "html css"
#        FUZZ_ARGS  extra libFuzzer flags, for triage only (e.g. "-fork=4 -ignore_timeouts=1");
#                   the D9 criterion run uses none
# Output: $OUT/<harness>.log, $OUT/summary.txt (zero crashes/timeouts/OOM required)
set -uo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
ROOT="$PWD"
SECS="${1:-1200}"
BUILD_DIR="${BUILD_DIR:-build/asan}"
case "$BUILD_DIR" in /*) BIN="${BUILD_DIR%/}/bin" ;; *) BIN="$ROOT/${BUILD_DIR%/}/bin" ;; esac
OUT="${OUT:-build/fuzz}"
OUT="${OUT#"$ROOT"/}"
[ "$(realpath -m "$OUT")" != "$(realpath -m "${BIN%/bin}")" ] || { echo "OUT must differ from BUILD_DIR" >&2; exit 2; }
mkdir -p "$OUT"
WPT=third_party/wpt

# Seed corpora from the reftest corpus (small files only; fuzzers do better with small seeds).
seed() { # name find-expression...
  local dir="$OUT/seed-$1"; shift
  rm -rf "$dir"; mkdir -p "$dir"
  find "$WPT/css" "$WPT/html" "$WPT/svg" -type f \( "$@" \) -size -12k 2>/dev/null | sort | head -3000 | while read -r f; do
    cp "$f" "$dir/$(echo "$f" | md5sum | cut -c1-16)"
  done
  echo "$dir"
}
html_seed=$(seed html -name '*.html' -o -name '*.xht' -o -name '*.svg')
css_seed=$(seed css -name '*.css')
# extract <style> blocks of the html tests as extra CSS seeds
python3 -I - "$WPT" "$css_seed" <<'EOF'
import os, re, sys, hashlib
root, dest = sys.argv[1:3]
n = 0
for d in ('css',):
    for dp, _, files in os.walk(os.path.join(root, d)):
        for f in files:
            if not f.endswith(('.html', '.xht')):
                continue
            try:
                t = open(os.path.join(dp, f), encoding='utf-8', errors='replace').read()
            except OSError:
                continue
            for m in re.finditer(r'<style[^>]*>(.*?)</style>', t, re.S):
                css = m.group(1).strip()
                if 0 < len(css) < 8000:
                    open(os.path.join(dest, hashlib.md5(css.encode()).hexdigest()[:16]), 'w').write(css)
                    n += 1
            if n > 4000:
                sys.exit(0)
EOF

: > "$OUT/summary.txt"
status=0
for h in ${HARNESSES:-html css}; do
  corpus="$OUT/corpus-$h"; mkdir -p "$corpus"
  seeds="$OUT/seed-$h"
  log="$OUT/$h.log"
  ( cd "$OUT" && ASAN_OPTIONS=detect_leaks=0:abort_on_error=0 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
      timeout $((SECS + 300)) "$BIN/margen_fuzz_$h" "corpus-$h" "seed-$h" -max_total_time="$SECS" -timeout=30 -rss_limit_mb=4096 \
      -artifact_prefix="$ROOT/$OUT/crash-$h-" -print_final_stats=1 -len_control=100 ${FUZZ_ARGS:-} > "$ROOT/$log" 2>&1 )
  rc=$?
  execs=$(grep -o "stat::number_of_executed_units: [0-9]*" "$log" | tail -1 | awk '{print $2}')
  crashes=$(ls "$OUT"/crash-$h-* 2>/dev/null | wc -l)
  echo "$h: exit=$rc executions=${execs:-?} artifacts=$crashes (log $log)" | tee -a "$OUT/summary.txt"
  [ "$rc" -eq 0 ] && [ "$crashes" -eq 0 ] || status=1
done
exit $status
