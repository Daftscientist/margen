#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Build and test each crate in $CRATES on its own: the one step both build backends of scripts/margen-build run, inside
# the toolchain image of .depot/cargo.Dockerfile. On Depot the Dockerfile's check stage runs it; on GitHub Actions the
# crates job of .github/workflows/remote-build.yml runs it in a container of that image. Keeping the commands here, once,
# is what makes the two backends give the same results.
#
# Input (environment):
#   CRATES   the Cargo packages, separated by spaces, built in that order
#   JOBS     parallel jobs for cargo (default: every core)
#   OUT      where the results go (default: /out)
#   The compiler cache is sccache; the caller configures where it stores objects through sccache's own variables
#   (SCCACHE_WEBDAV_* for Depot Cache, SCCACHE_GHA_ENABLED and the ACTIONS_* variables for the GitHub Actions cache).
# Output, in $OUT:
#   <crate>.build.log, <crate>.test.log   cargo's output (no test log when the build failed)
#   results.txt                           one line per crate: "<crate> build=OK|FAIL <s>s test=OK|FAIL|SKIP <s>s tests_passed=<n>"
#   sccache.txt                           the compiler cache statistics of the run
# Exit status: 0. A failing crate is recorded in results.txt, which the caller reads.
set -u
OUT=${OUT:-/out}
export RUSTC_WRAPPER=sccache CARGO_INCREMENTAL=0
mkdir -p "$OUT"
sccache --start-server > /dev/null
for c in $CRATES; do
  s=$(date +%s)
  if cargo build --release -j "${JOBS:-$(nproc)}" -p "$c" > "$OUT/$c.build.log" 2>&1; then b=OK; else b=FAIL; fi
  bt=$(( $(date +%s) - s ))
  t=SKIP; tt=0
  if [ $b = OK ]; then
    s=$(date +%s)
    if cargo test --release -j "${JOBS:-$(nproc)}" -p "$c" > "$OUT/$c.test.log" 2>&1; then t=OK; else t=FAIL; fi
    tt=$(( $(date +%s) - s ))
  fi
  n=$(grep -h "^test result" "$OUT/$c.test.log" 2>/dev/null | awk '{p+=$4} END{print p+0}')
  echo "$c build=$b ${bt}s test=$t ${tt}s tests_passed=$n" | tee -a "$OUT/results.txt"
done
sccache --show-stats > "$OUT/sccache.txt" 2>&1
exit 0
