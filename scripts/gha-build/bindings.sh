#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# The language bindings against the real engine. The engine job of .github/workflows/bindings.yml runs these steps in a container
# of the toolchain image of docker/bindings.Dockerfile (scripts/gha-build/runner.sh bindings).
#
#   build       libmargen, from the margen crate
#   libraries   the system libraries it needs are the ones distribution/release.json lists, with their licences, for a release
#   rust        the margen crate's tests (the Window, the library's exports, the threads and semantics tests, Rust's
#               conformance runner); then, with the C++ under AddressSanitizer, all of them but the exports, and margen-abi's
#               hand-over tests
#   languages   the shared conformance suite in C, C++, Python and Bun against the library, Node's thread tests and the
#               suite, and all of the Go, C# and Swift tests (bindings/conformance/run-engine.sh)
#   check       every supported language ran every case (bindings/conformance/check.py --engine)
#
# Input (environment):
#   JOBS     parallel jobs for cargo (default: every core)
#   OUT      where the results go (default: /out)
#   The compiler cache is sccache; the caller configures where it stores objects, as for crates.sh.
# Output, in $OUT: summary.txt (one line per step, "<step>=OK|FAIL <s>s"), <step>.log, reports/<language>.txt, sccache.txt.
# Exit status: 0. A failing step is recorded in summary.txt, which the caller reads.
set -u
OUT=${OUT:-/out}
jobs=${JOBS:-$(nproc)}
export RUSTC_WRAPPER=sccache CARGO_INCREMENTAL=0
mkdir -p "$OUT/reports"
sccache --start-server > /dev/null

step() {
  local name=$1 s r; shift
  s=$(date +%s)
  if "$@" > "$OUT/$name.log" 2>&1; then r=OK; else r=FAIL; fi
  echo "$name=$r $(( $(date +%s) - s ))s" | tee -a "$OUT/summary.txt"
}

under_asan() {
  env CARGO_TARGET_DIR=target/asan ASAN_OPTIONS=detect_leaks=0 ASAN_SYMBOLIZER_PATH=/usr/lib/llvm-20/bin/llvm-symbolizer \
    CFLAGS="-fsanitize=address -fno-omit-frame-pointer -O1 -g1" CXXFLAGS="-fsanitize=address -fno-omit-frame-pointer -O1 -g1" \
    RUSTFLAGS="-C linker=clang-20 -C link-arg=-fuse-ld=lld -C link-arg=-fsanitize=address" \
    cargo test --release -j "$jobs" "$@"
}

rust_tests() {
  MARGEN_CONFORMANCE_REPORT="$OUT/reports/rust.txt" cargo test --release -j "$jobs" -p margen \
    && echo "== again, the C++ under AddressSanitizer" \
    && under_asan -p margen --test semantics --test threads --test conformance --test window --test geometry --test layout_updates --test animations --test web_animations --test loading --test loading_frees \
    && under_asan -p margen-abi --test hand_over
}

step build cargo build --release -j "$jobs" -p margen
step libraries python3 distribution/libraries.py check --library target/release/libmargen.so
step rust rust_tests
step languages sh bindings/conformance/run-engine.sh target/release/libmargen.so "$OUT/reports"
step check python3 bindings/conformance/check.py --engine "$OUT/reports"
sccache --show-stats > "$OUT/sccache.txt" 2>&1
exit 0
