#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
#
# The steps of the script tests, run from the root of a checkout: on Depot in wpt-bun.Dockerfile (margen-wpt-bun), on a
# GitHub-hosted runner in a container (ci.sh). Each step's output goes to
# /out/<step>.log and one line per step to /out/summary.txt (step=OK or FAIL, seconds). Settings, from the environment:
#   STEPS   which steps, comma-separated, in this order: fetch, build, replayers, bun, replay (default: all). build makes
#           libmargen.so and replayers the programs that replay the traces, both in target/; the last two use them
#   SHARD   I/N: run and replay only the I-th of N parts of the pages (default: all of them)
#   PAGES   the pages to run, comma-separated (default: every selected page)
#   UPDATE  if set, bring back the new expected results: /out/expected/script/ and script-causes.tsv, for tests/wpt/
#   KEEP    if set, also bring back libmargen.so and every trace, for replaying a page elsewhere
set -u
mkdir -p /out
: "${STEPS:=fetch,build,replayers,bun,replay}"
library=$PWD/target/release/libmargen.so
export REPLAYERS=$PWD/target/wpt-bun-replayers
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
  local rc=$?
  sccache --show-stats | head -12
  return $rc
}

replayers() { CC=clang-20 CXX=clang++-20 sh scripts/verify/wpt-bun/replay-all.sh --build "$library"; }

bun_pages() {
  local pages=()
  if [ -n "${PAGES:-}" ]; then
    tr ',' '\n' <<< "$PAGES" > /tmp/pages.txt
    pages=(--pages /tmp/pages.txt)
  elif [ -n "${SHARD:-}" ]; then
    pages=(--shard "$SHARD")
  fi
  MARGEN_LIBRARY=$library python3 scripts/verify/wpt.py --bun only --out /out/wpt \
    --traces /tmp/traces "${pages[@]}" ${UPDATE:+--update-baseline}
  local rc=$?
  [ -z "${UPDATE:-}" ] || { mkdir -p /out/expected && cp -r tests/wpt/script tests/wpt/script-causes.tsv /out/expected/; }
  return $rc
}

replay() {
  local pages=()
  [ -z "${PAGES:-}" ] || pages=(/tmp/pages.txt)
  CC=clang-20 CXX=clang++-20 sh scripts/verify/wpt-bun/replay-all.sh "$library" /tmp/traces /out/replay "${pages[@]}"
}

# The pinned checkout lives in the cache; third_party/wpt points at it.
mkdir -p third_party && rm -rf third_party/wpt && ln -s /cache/wpt third_party/wpt
step fetch fetch
step build build
step replayers replayers
step bun bun_pages
step replay replay
# Bring back a sample of the traces for inspection, or all of them on request (the whole set is large).
mkdir -p /out/traces && ls /tmp/traces 2>/dev/null | head -n "$([ -n "${KEEP:-}" ] && echo 1000000 || echo 20)" \
  | while read -r t; do cp "/tmp/traces/$t" /out/traces/; done
[ -z "${KEEP:-}" ] || cp "$library" /out/
exit 0
