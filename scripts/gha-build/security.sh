#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# The sanitizer runs of the crates' tests and the fuzzers (docs/FUZZING.md), for .github/workflows/security.yml.
#
#   security.sh sanitize [CRATE...]   on a GitHub-hosted runner: the tests of each crate with its C++ under AddressSanitizer and
#                                     UndefinedBehaviorSanitizer. No crate: every crate that has C++, and engine-tests
#   security.sh fuzz [TARGET...]      on a GitHub-hosted runner: the libFuzzer targets of fuzz/ (no target: every one), under the
#                                     sanitizer FUZZ_SANITIZER (address or undefined), FUZZ_SECONDS each
#       Both run the steps below in a container of the toolchain image, print the results with the first report of each
#       failure, and exit with 1 unless every crate or target ran and passed. They need WORK and IMAGE, which runner.sh prepare
#       and runner.sh image sanitize (or fuzz) export. Results: $WORK/out. The compiler cache is $WORK/cache, which the
#       workflow keeps between runs. With TIME_BUDGET (seconds) the steps stop in time for the workflow to save that cache, so
#       that a build from an empty cache that does not fit in one run goes on in the next; what was not run is a failure.
#
#   security.sh steps sanitize|fuzz   the steps themselves, inside the toolchain image, from the root of the checkout:
#     sanitize   CRATES, SANITIZERS (default address,undefined), HALT_ON_ERROR (default 1: the first undefined-behaviour
#                report stops the test; 0 lists every one). Writes <crate>.build.log, <crate>.test.log and, in results.txt,
#                "<crate> build=OK 95s test=OK 12s tests_passed=18 sanitizer_reports=0"
#     fuzz       TARGETS, SANITIZER, SECONDS_PER_TARGET (default 60), PROFILE (release, or debug for WebKit's assertions), MODE
#                (fuzz, or reproduce: run fuzz/.reproduce/<target>/ once). Writes build.log, logs/, corpus/, merged/,
#                artifacts/ and, in results.txt, "<target> exit=0 executions=1234567 coverage=8123 artifacts=0 seconds=62"
#     both       JOBS (default: every core), OUT (default: /out), TIME_BUDGET (default: none). The compiler cache is sccache; the
#                caller configures where it stores objects. Exit status 0: failures are in results.txt, which the caller reads
#
#   security.sh crates                prints the crates that "sanitize" runs when none is named
#   security.sh report sanitize|fuzz DIR NAME...   prints the results in DIR and checks that every NAME has a passing one
set -uo pipefail

# ---- the steps, inside the toolchain image ----------------------------------------------------------------------------

# Runs a command in what is left of the time budget. 124 when the time is up, before or during the command.
within_budget() {
  [ -n "${TIME_BUDGET:-}" ] || { "$@"; return; }
  local left=$(( started + TIME_BUDGET - $(date +%s) ))
  [ "$left" -gt 0 ] || return 124
  timeout --kill-after=30 "$left" "$@"
}

outcome() { case "$1" in 0) echo OK ;; 124|137) echo OUT-OF-TIME ;; *) echo FAIL ;; esac; }

sanitizer_options() {
  # A report stops the program, with a stack in function names and lines. Leaks are not looked for: the engine keeps its
  # singletons until the process ends. .depot/ubsan.supp lists the known, harmless undefined behaviour, each with its reason.
  export ASAN_OPTIONS=detect_leaks=0:abort_on_error=0:symbolize=1:allocator_may_return_null=0$1
  export UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=${HALT_ON_ERROR:-1}$2:suppressions=$PWD/.depot/ubsan.supp
  export ASAN_SYMBOLIZER_PATH=/usr/lib/llvm-20/bin/llvm-symbolizer
}

# What is instrumented is the C++, by clang; the Rust code is not (that needs the nightly compiler), and the sanitizer runtimes
# are linked into each test program by using clang as the linker.
#   -fno-sanitize=vptr  WebKit builds without the run-time type information that check needs
#   -O1 -g1             precise reports with file and line, and tests that are still fast enough
sanitize_steps() {
  local sanitizers=${SANITIZERS:-address,undefined} jobs=${JOBS:-$(nproc)} crate start build test build_time test_time passed reports r
  export CXXFLAGS="-fsanitize=$sanitizers -fno-sanitize=vptr -fno-omit-frame-pointer -O1 -g1"
  export CFLAGS=$CXXFLAGS
  export RUSTFLAGS="-C linker=clang-20 -C link-arg=-fuse-ld=lld -C link-arg=-fsanitize=$sanitizers -C link-arg=-Wl,--error-limit=0"
  export RUSTDOCFLAGS=$RUSTFLAGS
  sanitizer_options "" ""
  for crate in $CRATES; do
    start=$(date +%s)
    within_budget cargo test --release --no-run -j "$jobs" -p "$crate" > "$OUT/$crate.build.log" 2>&1; r=$?
    build=$(outcome $r); build_time=$(( $(date +%s) - start ))
    test=SKIP; test_time=0
    if [ "$build" = OK ]; then
      start=$(date +%s)
      within_budget cargo test --release -j "$jobs" -p "$crate" > "$OUT/$crate.test.log" 2>&1; r=$?
      test=$(outcome $r); test_time=$(( $(date +%s) - start ))
    fi
    passed=$(grep -h "^test result" "$OUT/$crate.test.log" 2>/dev/null | awk '{p+=$4} END{print p+0}')
    reports=$(grep -h -c -E "ERROR: AddressSanitizer|runtime error:|SUMMARY: .*Sanitizer" "$OUT/$crate.test.log" 2>/dev/null)
    echo "$crate build=$build ${build_time}s test=$test ${test_time}s tests_passed=$passed sanitizer_reports=${reports:-0}" | tee -a "$OUT/results.txt"
  done
}

# cargo-fuzz links libFuzzer and AddressSanitizer itself; for UndefinedBehaviorSanitizer it has no option, so the flags say it.
fuzz_steps() {
  local common="-fno-sanitize=vptr -fno-omit-frame-pointer -O1 -g1" cargo_fuzz=() target file
  case "${SANITIZER:-address}" in
    address)
      export CXXFLAGS="-fsanitize=address,fuzzer-no-link $common"; cargo_fuzz=(--sanitizer address)
      export RUSTFLAGS="-C linker=clang-20 -C link-arg=-fuse-ld=lld" ;;
    undefined)
      export CXXFLAGS="-fsanitize=undefined,fuzzer-no-link $common"; cargo_fuzz=(--sanitizer none)
      export RUSTFLAGS="-C linker=clang-20 -C link-arg=-fuse-ld=lld -C link-arg=-fsanitize=undefined" ;;
    *) echo "SANITIZER must be address or undefined" >&2; exit 2 ;;
  esac
  export CFLAGS=$CXXFLAGS
  [ "${PROFILE:-release}" = release ] && cargo_fuzz+=(-O)
  mkdir -p "$OUT/corpus" "$OUT/merged" "$OUT/artifacts" "$OUT/logs" /fuzzers
  (cd fuzz && within_budget cargo fuzz build "${cargo_fuzz[@]}") > "$OUT/build.log" 2>&1 || { tail -60 "$OUT/build.log"; return; }
  for file in fuzz/target/x86_64-unknown-linux-gnu/*/*; do
    [ -f "$file" ] && [ -x "$file" ] && cp "$file" /fuzzers/
  done
  sanitizer_options :handle_abort=1 :abort_on_error=1
  cd fuzz || return
  : > "$OUT/results.txt"
  for target in $TARGETS; do fuzz_one "$target" & done
  wait
  sort -o "$OUT/results.txt" "$OUT/results.txt"
}

# One target: replays the committed corpus and the inputs of past bugs, which must pass; fuzzes from there; and merges what it
# found, so that merged/ holds the smallest set of old and new inputs with all of their coverage.
fuzz_one() {
  local target=$1 seconds=${SECONDS_PER_TARGET:-60} dictionary=dictionaries/css.dict replay=() start r executions coverage
  local limits=(-timeout=30 -rss_limit_mb=4096 -max_len=65536)
  case $target in html_*|xml_*) dictionary=dictionaries/html.dict ;; esac
  mkdir -p "$OUT/corpus/$target"
  [ -d "corpus/$target" ] && replay+=("corpus/$target")
  [ -d "regressions/$target" ] && replay+=("regressions/$target")
  start=$(date +%s)
  if [ "${MODE:-fuzz}" = reproduce ]; then
    "/fuzzers/$target" -runs=0 "${limits[@]}" -artifact_prefix="$OUT/artifacts/$target-" ".reproduce/$target" > "$OUT/logs/$target.log" 2>&1; r=$?
    echo "$target exit=$r executions=1 coverage=0 artifacts=0 seconds=$(( $(date +%s) - start ))" >> "$OUT/results.txt"
    return
  fi
  "/fuzzers/$target" -runs=0 "${limits[@]}" "${replay[@]}" > "$OUT/logs/$target.replay.log" 2>&1; r=$?
  if [ $r -eq 0 ]; then
    timeout $(( seconds + 300 )) "/fuzzers/$target" -max_total_time="$seconds" "${limits[@]}" -dict="$dictionary" \
      -artifact_prefix="$OUT/artifacts/$target-" -print_final_stats=1 "$OUT/corpus/$target" "${replay[@]}" > "$OUT/logs/$target.log" 2>&1; r=$?
  else
    cp "$OUT/logs/$target.replay.log" "$OUT/logs/$target.log"
  fi
  if [ $r -eq 0 ]; then
    mkdir -p "$OUT/merged/$target"
    "/fuzzers/$target" -merge=1 "${limits[@]}" "$OUT/merged/$target" "${replay[@]}" "$OUT/corpus/$target" > "$OUT/logs/$target.merge.log" 2>&1
  fi
  executions=$(grep -o "stat::number_of_executed_units: [0-9]*" "$OUT/logs/$target.log" | tail -1 | awk '{print $2}')
  coverage=$(grep -o "cov: [0-9]*" "$OUT/logs/$target.log" | tail -1 | awk '{print $2}')
  echo "$target exit=$r executions=${executions:-0} coverage=${coverage:-0} artifacts=$(find "$OUT/artifacts" -name "$target-*" | wc -l) seconds=$(( $(date +%s) - start ))" >> "$OUT/results.txt"
}

steps() {
  started=$(date +%s)
  OUT=${OUT:-/out}
  export RUSTC_WRAPPER=sccache CARGO_INCREMENTAL=0
  mkdir -p "$OUT"
  sccache --start-server > /dev/null
  "$1_steps"
  sccache --show-stats > "$OUT/sccache.txt" 2>&1
  # The server writes the last objects before it stops, so the cache directory is whole when the container ends.
  sccache --stop-server > /dev/null 2>&1
  return 0
}

# ---- the results --------------------------------------------------------------------------------------------------------

report_sanitize() {
  local out=$1 status=0 crate line; shift
  cat "$out/results.txt" 2>/dev/null
  for crate in "$@"; do
    line=$(grep -m1 "^$crate " "$out/results.txt" 2>/dev/null)
    case "$line" in
      "") status=1; echo "::error::$crate has no result" ;;
      *" test=OK "*" tests_passed=0 "*) status=1; echo "::error::$crate ran no test" ;;
      *" build=OK "*" test=OK "*" sanitizer_reports=0") ;;
      *OUT-OF-TIME*) status=1; echo "::error::$crate was not finished in the time of this run; what was compiled is cached, so run the job again" ;;
      *" build=FAIL "*)
        status=1; echo "::error::$crate did not build"
        grep -E "error:|undefined (symbol|reference)" "$out/$crate.build.log" | head -30; tail -5 "$out/$crate.build.log" ;;
      *)
        status=1; echo "::error::$crate: a test failed or a sanitizer reported"
        grep -m1 -A40 -E "ERROR: AddressSanitizer|runtime error:" "$out/$crate.test.log" ||
          grep -E "error|FAILED|panicked" "$out/$crate.test.log" | head -30 ;;
    esac
  done
  return $status
}

report_fuzz() {
  local out=$1 status=0 target line; shift
  if [ ! -s "$out/results.txt" ]; then
    echo "::error::the fuzz targets were not built and run (a build that ran out of time is cached: run the job again)"
    tail -40 "$out/build.log" 2>/dev/null; return 1
  fi
  cat "$out/results.txt"
  for target in "$@"; do
    line=$(grep -m1 "^$target " "$out/results.txt")
    case "$line" in
      "") status=1; echo "::error::$target has no result" ;;
      *" exit=0 executions=0 "*) status=1; echo "::error::$target ran no input"; tail -15 "$out/logs/$target.log" ;;
      *" exit=0 "*" artifacts=0 "*) ;;
      *)
        status=1; echo "::error::$target failed (inputs in artifacts/)"
        grep -m1 -B2 -A25 -E "ERROR: |runtime error:|SUMMARY|deadly signal|timeout|panicked" "$out/logs/$target.log" || tail -15 "$out/logs/$target.log" ;;
    esac
  done
  return $status
}

# ---- on the runner -----------------------------------------------------------------------------------------------------

all_crates() {
  local dir
  for dir in crates/*/native crates/*/*/native; do [ -d "$dir" ] && basename "$(dirname "$dir")"; done | sort -u
  echo engine-tests
}

on_runner() {
  local kind=$1 target_dir=target names status; shift
  names=("$@")
  if [ "$kind" = fuzz ]; then
    target_dir=fuzz/target
    [ ${#names[@]} -gt 0 ] || mapfile -t names < <(scripts/margen-fuzz --list)
  else
    [ ${#names[@]} -gt 0 ] || mapfile -t names < <(all_crates)
  fi
  [ ${#names[@]} -gt 0 ] || { echo "::error::nothing to run"; return 1; }
  rm -rf "$WORK/out"; mkdir -p "$WORK/out" "$WORK/target" "$WORK/cache/sccache" "$WORK/cache/cargo-registry"
  docker run --rm -v "$PWD:/src" -w /src -v "$WORK/target:/src/$target_dir" -v "$WORK/out:/out" \
    -v "$WORK/cache/sccache:/sccache" -v "$WORK/cache/cargo-registry:/root/.cargo/registry" \
    -e SCCACHE_DIR=/sccache -e SCCACHE_CACHE_SIZE -e JOBS -e TIME_BUDGET -e OUT=/out \
    -e CRATES="${names[*]}" -e TARGETS="${names[*]}" -e SANITIZERS -e HALT_ON_ERROR \
    -e SANITIZER="${FUZZ_SANITIZER:-address}" -e SECONDS_PER_TARGET="${FUZZ_SECONDS:-60}" \
    "$IMAGE" bash scripts/gha-build/security.sh steps "$kind"
  # The files are root's (written in the container); let the cache and artifact steps read and later remove them.
  sudo chown -R "$(id -u):$(id -g)" "$WORK/out" "$WORK/cache"
  echo "--- results"
  "report_$kind" "$WORK/out" "${names[@]}" | tee "$WORK/out/report.txt"; status=${PIPESTATUS[0]}
  echo "--- compiler cache"; cat "$WORK/out/sccache.txt" 2>/dev/null; du -sh "$WORK/cache"/*
  df -h "$WORK" | tail -1
  return "$status"
}

case "${1:-} ${2:-}" in
  "steps sanitize"|"steps fuzz") steps "$2" ;;
  "report sanitize"|"report fuzz") kind=$2; shift 2; "report_$kind" "${1:?results directory}" "${@:2}" ;;
  "sanitize "*|"fuzz "*) kind=$1; shift; on_runner "$kind" "$@" ;;
  "crates ") all_crates ;;
  *) sed -n '4,31p' "$0" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac
