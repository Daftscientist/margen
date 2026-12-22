#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
#
# The steps of the wpt-bun job (wpt-bun.Dockerfile), run from the root of a checkout. Each step's output goes to
# /out/<step>.log and one line per step to /out/summary.txt (step=OK or FAIL, seconds). Settings, from the environment:
#   STEPS   which steps, comma-separated, in this order: fetch, build, bun, replay (default: all)
#   PAGES   the pages to run, comma-separated (default: every selected page)
#   UPDATE  if set, write the new rows of tests/wpt/baseline.tsv into /out/baseline.tsv (additions only)
#   KEEP    if set, also bring back libmargen.so and every trace, for replaying a page elsewhere
set -u
mkdir -p /out
: "${STEPS:=fetch,build,bun,replay}"
step() {
  local name=$1; shift
  case ",$STEPS," in *",$name,"*) ;; *) return 0;; esac
  local s; s=$(date +%s)
  if "$@" > "/out/$name.log" 2>&1; then r=OK; else r=FAIL; fi
  echo "$name=$r $(( $(date +%s) - s ))s" | tee -a /out/summary.txt
}

fetch() {
  if [ ! -d /cache/wpt/.git ]; then rm -rf /cache/wpt/* 2>/dev/null; fi
  scripts/fetch-wpt.sh && du -sh --exclude=.git /cache/wpt/
}

build() {
  sccache --start-server >/dev/null 2>&1
  cargo build --release -j "$(nproc)" -p margen && ls -la target/release/libmargen.so
  sccache --show-stats | head -12
}

bun_pages() {
  local pages=()
  if [ -n "${PAGES:-}" ]; then
    tr ',' '\n' <<< "$PAGES" > /tmp/pages.txt
    pages=(--pages /tmp/pages.txt)
  fi
  MARGEN_LIBRARY=$PWD/target/release/libmargen.so python3 scripts/verify/wpt.py --bun only --out /out/wpt \
    --traces /tmp/traces "${pages[@]}" ${UPDATE:+--update-baseline}
  local rc=$?
  [ -z "${UPDATE:-}" ] || cp tests/wpt/baseline.tsv /out/baseline.tsv
  return $rc
}

replay() {
  local pages=()
  [ -z "${PAGES:-}" ] || pages=(/tmp/pages.txt)
  CC=clang-20 CXX=clang++-20 sh scripts/verify/wpt-bun/replay-all.sh "$PWD/target/release/libmargen.so" /tmp/traces \
    /out/replay "${pages[@]}"
}

# The pinned checkout lives in the cache; third_party/wpt points at it.
mkdir -p third_party && rm -rf third_party/wpt && ln -s /cache/wpt third_party/wpt
step fetch fetch
step build build
step bun bun_pages
step replay replay
# Bring back a sample of the traces for inspection, or all of them on request (the whole set is large).
mkdir -p /out/traces && ls /tmp/traces 2>/dev/null | head -n "$([ -n "${KEEP:-}" ] && echo 1000000 || echo 20)" \
  | while read -r t; do cp "/tmp/traces/$t" /out/traces/; done
[ -z "${KEEP:-}" ] || cp target/release/libmargen.so /out/
exit 0
