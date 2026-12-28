#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Build and test each crate in $CRATES on its own: the one step both build backends of scripts/margen-build run, inside
# the toolchain image of .depot/cargo.Dockerfile. On Depot the Dockerfile's check stage runs it; on GitHub Actions the
# crates job of .github/workflows/remote-build.yml runs it in a container of that image. Keeping the commands here, once,
# is what makes the two backends give the same results. The macOS, Windows and no-OS builds of remote-build.yml run it too,
# on the runner itself (scripts/gha-build/system.sh).
#
# Input (environment):
#   CRATES   the Cargo packages, separated by spaces, built in that order
#   JOBS     parallel jobs for cargo (default: every core)
#   OUT      where the results go (default: /out)
#   TARGET   a Rust target with no operating system: build the crates for it, without the ready-made platform host, and run no
#            tests, since nothing there can run them (default: empty, the machine this runs on)
#   The compiler cache is sccache; the caller configures where it stores objects through sccache's own variables
#   (SCCACHE_WEBDAV_* for Depot Cache, SCCACHE_GHA_ENABLED and the ACTIONS_* variables for the GitHub Actions cache).
# Output, in $OUT:
#   <crate>.build.log, <crate>.test.log   cargo's output (no test log when the build failed)
#   results.txt                           one line per crate: "<crate> build=OK|FAIL <s>s test=OK|FAIL|SKIP|NONE <s>s tests_passed=<n>"
#                                         (SKIP: the build failed; NONE: a build for TARGET)
#   sizes.tsv                             each built crate's library (for html-to-png, the stripped program) and its size in bytes
#   sccache.txt                           the compiler cache statistics of the run
# Exit status: 0. A failing crate is recorded in results.txt, which the caller reads.
set -u
OUT=${OUT:-/out}
export RUSTC_WRAPPER=sccache CARGO_INCREMENTAL=0
mkdir -p "$OUT"
TARGET=${TARGET:-}

build() {
  if [ -z "$TARGET" ]; then cargo build --release -j "${JOBS:-$(nproc)}" -p "$1"; return; fi
  # Only the Rust library: a crate that is also a shared library (margen) needs a program's allocator and panic handler
  # to be linked as one.
  cargo rustc --release --target "$TARGET" --no-default-features -j "${JOBS:-$(nproc)}" -p "$1" --lib --crate-type rlib &&
    objects_are_for_target "target/$TARGET/release/lib${1//-/_}.rlib"
}

# Every object in the library, the C++ ones included, is code for $TARGET, not for the machine that built it.
objects_are_for_target() {
  local format found
  case "$TARGET" in thumb*) format=elf32-littlearm ;; wasm32*) format=WASM ;; *) echo "error: unknown target $TARGET"; return 1 ;; esac
  found=$("${READOBJ:-llvm-readobj-20}" --file-headers "$1" 2>/dev/null | sed -n 's/^Format: //p' | sort | uniq -c)
  echo "objects in $1 by format:"; echo "$found"
  [ -n "$found" ] && ! grep -qv " $format\$" <<< "$found" || { echo "error: $1 has objects that are not $format"; return 1; }
}

# The size of what the crate builds: its library. For html-to-png it is the stripped program, the one in the workspace that
# shows how much of the libraries ends up in an application (docs/SIZE.md). A package with neither has no size.
size() {
  local dir=target/${TARGET:+$TARGET/}release file
  if [ "$1" = html-to-png ]; then
    file=$OUT/.stripped
    strip -o "$file" "$dir/$1" || return 0
  else
    file=$dir/lib${1//-/_}.rlib
    [ -f "$file" ] || return 0
  fi
  printf '%s\t%s\n' "$1" "$(wc -c < "$file" | tr -d ' ')" >> "$OUT/sizes.tsv"
  rm -f "$OUT/.stripped"
}

sccache --start-server > /dev/null
for c in $CRATES; do
  s=$(date +%s)
  if build "$c" > "$OUT/$c.build.log" 2>&1; then b=OK; size "$c"; else b=FAIL; fi
  bt=$(( $(date +%s) - s ))
  t=SKIP; tt=0
  if [ $b = OK ] && [ -n "$TARGET" ]; then
    t=NONE
  elif [ $b = OK ]; then
    s=$(date +%s)
    if cargo test --release -j "${JOBS:-$(nproc)}" -p "$c" > "$OUT/$c.test.log" 2>&1; then t=OK; else t=FAIL; fi
    tt=$(( $(date +%s) - s ))
  fi
  n=$(grep -h "^test result" "$OUT/$c.test.log" 2>/dev/null | awk '{p+=$4} END{print p+0}')
  echo "$c build=$b ${bt}s test=$t ${tt}s tests_passed=$n" | tee -a "$OUT/results.txt"
done
sccache --show-stats > "$OUT/sccache.txt" 2>&1
exit 0
