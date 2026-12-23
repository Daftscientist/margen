#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Every example, in Rust, C, C++, Python and Bun, against the real engine (examples/README.md).
#
#   examples.sh          on a GitHub-hosted runner, for .github/workflows/examples.yml: runs the steps below in a container of
#                        the bindings' toolchain image, prints the results and exits with 1 unless every step passed. Needs
#                        WORK and IMAGE, which runner.sh prepare and runner.sh image bindings export
#   examples.sh steps    the steps themselves, inside that image, from the root of the checkout:
#     build      libmargen (the margen crate) and the Rust examples
#     examples   builds and runs every example in every language (examples/run.sh)
#     docs       the outputs shown in docs/EXAMPLES.md and examples/README.md are what the examples print
#
# Input of the steps (environment): JOBS, parallel jobs for cargo (default: every core), and OUT, where the results go
# (default: /out). The compiler cache is sccache; the caller configures where it stores objects, as for crates.sh.
# Output, in $OUT: summary.txt (one line per step, "<step>=OK|FAIL <s>s"), <step>.log, reports/<language>/<example>.txt,
# sccache.txt. The steps always exit with 0: a failing one is recorded in summary.txt, which the caller reads.
set -uo pipefail

step() {
  local name=$1 s r; shift
  s=$(date +%s)
  if "$@" > "$OUT/$name.log" 2>&1; then r=OK; else r=FAIL; fi
  echo "$name=$r $(( $(date +%s) - s ))s" | tee -a "$OUT/summary.txt"
}

steps() {
  OUT=${OUT:-/out}
  export RUSTC_WRAPPER=sccache CARGO_INCREMENTAL=0
  mkdir -p "$OUT/reports"
  sccache --start-server > /dev/null
  step build cargo build --release -j "${JOBS:-$(nproc)}" -p margen -p margen-examples
  step examples sh examples/run.sh target/release/libmargen.so "$OUT/reports"
  step docs python3 examples/check-docs.py "$OUT/reports" docs/EXAMPLES.md examples/README.md
  sccache --show-stats > "$OUT/sccache.txt" 2>&1
  return 0
}

on_runner() {
  local status=0 step bindings_image
  mkdir -p "$WORK/out" "$WORK/cargo-registry" "$WORK/target"
  # The bindings workflow's engine job compiles the same library in the same image, so both use one compiler cache: what
  # one has compiled, the other fetches. runner.sh bindings gives it this name.
  bindings_image=$(sha256sum .depot/bindings.Dockerfile | cut -c1-16)
  docker run --rm -v "$PWD:/src" -w /src -v "$WORK/target:/src/target" -v "$WORK/cargo-registry:/root/.cargo/registry" \
    -v "$WORK/out:/out" -e JOBS -e OUT=/out \
    -e SCCACHE_GHA_ENABLED=true -e SCCACHE_GHA_VERSION="margen-bindings-$bindings_image-${CACHE_NAME:-shared}" \
    -e ACTIONS_RESULTS_URL -e ACTIONS_RUNTIME_TOKEN -e ACTIONS_CACHE_URL -e ACTIONS_CACHE_SERVICE_V2 \
    "$IMAGE" bash scripts/gha-build/examples.sh steps
  for step in build examples docs; do
    grep -q "^$step=OK" "$WORK/out/summary.txt" 2>/dev/null && continue
    status=1; echo "::error::$step did not pass"; tail -40 "$WORK/out/$step.log" 2>/dev/null
  done
  echo "--- examples"; grep -hE "^[a-z]+/[a-z_]+: " "$WORK/out/examples.log" 2>/dev/null
  echo "--- compiler cache"; cat "$WORK/out/sccache.txt" 2>/dev/null
  return "$status"
}

case "${1:-}" in
  "") on_runner ;;
  steps) steps ;;
  *) sed -n '4,17p' "$0" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac
