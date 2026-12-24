#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
#
# Every program of the documentation site against the real engine, on a GitHub-hosted runner: the "programs" job of
# .github/workflows/docs.yml. remote.sh does the same on Depot.
#
#   ci.sh          runs the steps below in a container of the bindings' toolchain image, prints the results and exits with 1
#                  unless every step passed. Needs WORK and IMAGE, which scripts/gha-build/runner.sh prepare and
#                  runner.sh image bindings export
#   ci.sh steps    the steps themselves, inside that image, from the root of the checkout:
#     build      libmargen and html-to-png
#     programs   runs every program and draws the pictures (run.sh)
#     recorded   what they printed and drew is what the site shows (check.py)
#
# Results: $WORK/out/summary.txt (one line per step), <step>.log, recorded/ and sccache.txt.
set -uo pipefail

step() {
  local name=$1 start result; shift
  start=$(date +%s)
  if "$@" > "/out/$name.log" 2>&1; then result=OK; else result=FAIL; fi
  echo "$name=$result $(( $(date +%s) - start ))s" | tee -a /out/summary.txt
}

steps() {
  export RUSTC_WRAPPER=sccache CARGO_INCREMENTAL=0
  mkdir -p /out/recorded
  sccache --start-server > /dev/null
  step build cargo build --release -p margen -p html-to-png
  step programs env MARGEN_DOCS_CARGO=--keep-going CC=clang-20 CXX=clang++-20 CARGO_TARGET_DIR=/src/target \
    sh docs/site/programs/run.sh target/release/libmargen.so target/release/html-to-png /out/recorded
  step recorded python3 docs/site/programs/check.py --against /out/recorded
  sccache --show-stats > /out/sccache.txt 2>&1
  return 0
}

on_runner() {
  local status=0 step toolchain
  mkdir -p "$WORK/out" "$WORK/cargo-registry" "$WORK/target"
  # The bindings workflow compiles the same library in the same image. This is the name runner.sh gives its compiler
  # cache, so what one of the two has compiled, the other fetches.
  toolchain=$(sha256sum .depot/bindings.Dockerfile | cut -c1-16)
  docker run --rm -v "$PWD:/src" -w /src -v "$WORK/target:/src/target" -v "$WORK/cargo-registry:/root/.cargo/registry" \
    -v "$WORK/out:/out" \
    -e SCCACHE_GHA_ENABLED=true -e SCCACHE_GHA_VERSION="margen-bindings-$toolchain-${CACHE_NAME:-shared}" \
    -e ACTIONS_RESULTS_URL -e ACTIONS_RUNTIME_TOKEN -e ACTIONS_CACHE_URL -e ACTIONS_CACHE_SERVICE_V2 \
    "$IMAGE" bash docs/site/programs/ci.sh steps
  for step in build programs recorded; do
    grep -q "^$step=OK" "$WORK/out/summary.txt" 2>/dev/null && continue
    status=1; echo "::error::$step did not pass"; tail -60 "$WORK/out/$step.log" 2>/dev/null
  done
  echo "--- compiler cache"; cat "$WORK/out/sccache.txt" 2>/dev/null
  return "$status"
}

case "${1:-}" in
  "") on_runner ;;
  steps) steps ;;
  *) sed -n '5,17p' "$0" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac
