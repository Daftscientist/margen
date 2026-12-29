#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Builds, packs and tries everything a release publishes, and publishes nothing (docs/DISTRIBUTION.md).
#
#   release.sh TAG COMMIT   on a GitHub-hosted runner, for .github/workflows/release.yml: runs the steps below in a container of
#                           the release's toolchain image, then installs each package in a clean image of its own (the smoke
#                           stages of docker/release.Dockerfile) and checks the results. They are in build/.release. Exit
#                           status 0 only if every step passed. Needs WORK and IMAGE, which runner.sh prepare and
#                           runner.sh image release export
#   release.sh steps        the steps themselves, inside the toolchain image, from the root of the checkout: plan, build, notices,
#                           sdk, wheel, npm-native, npm, crates, sums, smoke-source. The first that fails is the last to run
#
# Input of the steps (environment): TAG (vX.Y.Z, or test-vX.Y.Z for a rehearsal), COMMIT (the 40-digit commit the release is
# made from), JOBS (default: every core), OUT (default: /out). The compiler cache is sccache; the caller configures where it
# stores objects, as for crates.sh.
# Output, in $OUT: release/ (every file a release publishes), crates/ (the two crates, as published), summary.txt (one line per
# step, "<step>=OK|FAIL <s>s"), <step>.log, release.txt (the list of files), sccache.txt. The steps always exit with 0: a
# failing one is recorded in summary.txt, which the caller reads.
set -uo pipefail

step() {
  local name=$1 s r; shift
  s=$(date +%s)
  if "$@" > "$OUT/$name.log" 2>&1; then r=OK; else r=FAIL; fi
  echo "$name=$r $(( $(date +%s) - s ))s" | tee -a "$OUT/summary.txt"
  [ $r = OK ]
}

pack_crates() {
  local version=$1 abi window
  # The declarations bindgen wrote for the two crates when the library was built.
  abi=$(find target/release/build -path '*/margen-abi/*/out/ffi.rs' | head -1)
  window=$(find target/release/build -path '*/margen/*/out/ffi.rs' | head -1)
  python3 distribution/package.py rust --tag "$TAG" --commit "$COMMIT" --version "$version" --archives "$OUT/release" \
    --ffi-abi "$abi" --ffi-window "$window" --output "$OUT/crates" &&
    cp "$OUT"/crates/target/package/*.crate "$OUT/release/" && rm -rf "$OUT/crates/target" "$OUT/crates/Cargo.lock"
}

steps() {
  local target=x86_64-unknown-linux-gnu version package=distribution/package.py
  OUT=${OUT:-/out}
  version=${TAG#test-}; version=${version#v}
  export RUSTC_WRAPPER=sccache CARGO_INCREMENTAL=0
  mkdir -p "$OUT/release" "$OUT/crates"
  sccache --start-server > /dev/null
  step plan python3 $package plan --tag "$TAG" &&
    step build cargo build --release -j "${JOBS:-$(nproc)}" -p margen &&
    step notices python3 distribution/notices.py --check &&
    step sdk python3 $package sdk --target $target --version "$version" --library target/release/libmargen.so --output "$OUT/release" &&
    step wheel python3 $package wheel --target $target --version "$version" --sdk-dir "$OUT/release/margen-$version-$target" --output "$OUT/release" &&
    step npm-native python3 $package npm-native --target $target --version "$version" \
      --wheel "$OUT/release/margen_engine-$version-py3-none-manylinux_2_38_x86_64.whl" --output "$OUT/release" &&
    step npm python3 $package npm --version "$version" --output "$OUT/release" &&
    step crates pack_crates "$version" &&
    step sums python3 $package sums --folder "$OUT/release" &&
    step smoke-source python3 distribution/smoke.py rust --scenario fallback --release "$OUT/release" --crates "$OUT/crates" --tag "$TAG" --source "$PWD"
  sccache --show-stats > "$OUT/sccache.txt" 2>&1
  ls -la "$OUT/release" > "$OUT/release.txt"
  return 0
}

# check DIR: prints the results in DIR, with the end of the log of each step that did not pass. Returns 0 only if every step
# passed, every file a release publishes is there and matches its checksum, and every library in it has its licence.
check() {
  local out=$1 status=0 step smoke
  [ -f "$out/summary.txt" ] || { echo "release.sh: $out has no results"; return 1; }
  cat "$out/summary.txt"
  cat "$out"/smoke-*.txt 2>/dev/null
  for step in plan build notices sdk wheel npm-native npm crates sums smoke-source; do
    grep -q "^$step=OK" "$out/summary.txt" || { status=1; echo "--- $step failed (end of $out/$step.log)"; tail -25 "$out/$step.log" 2>/dev/null; }
  done
  for smoke in smoke-python smoke-bun smoke-c smoke-rust-download smoke-rust-checksum; do
    grep -q "^$smoke=OK" "$out"/smoke-*.txt 2>/dev/null || { status=1; echo "--- $smoke failed (end of its log)"; tail -25 "$out/$smoke.log" 2>/dev/null; }
  done
  python3 distribution/package.py verify --folder "$out/release" || status=1
  # What is in the packages, read from the files that would be published.
  if [ $status = 0 ]; then python3 distribution/package.py contents --folder "$out/release" | tee "$out/contents.txt"; status=${PIPESTATUS[0]}; fi
  return $status
}

on_runner() {
  local tag=$1 commit=$2 out=build/.release bindings_image attempt
  rm -rf "$WORK/built" "$out"; mkdir -p "$WORK/built/out" "$WORK/cargo-registry" "$WORK/target" "$out"
  # The library is the one the bindings workflow's engine job compiles, with the same compiler, so both use one compiler
  # cache (runner.sh bindings gives it this name).
  bindings_image=$(sha256sum docker/bindings.Dockerfile | cut -c1-16)
  docker run --rm -v "$PWD:/src" -w /src -v "$WORK/target:/src/target" -v "$WORK/cargo-registry:/root/.cargo/registry" \
    -v "$WORK/built/out:/out" -e JOBS -e OUT=/out -e TAG="$tag" -e COMMIT="$commit" \
    -e SCCACHE_GHA_ENABLED=true -e SCCACHE_GHA_VERSION="margen-bindings-$bindings_image-${CACHE_NAME:-shared}" \
    -e ACTIONS_RESULTS_URL -e ACTIONS_RUNTIME_TOKEN -e ACTIONS_CACHE_URL -e ACTIONS_CACHE_SERVICE_V2 \
    "$IMAGE" bash scripts/gha-build/release.sh steps
  sudo chown -R "$(id -u):$(id -g)" "$WORK/built/out"
  # The clean images. They are stages of the release's Dockerfile, which copy the packages from its "build" stage; here that
  # stage is replaced by the directory the container above wrote, so the library is not built a second time. The last stage
  # exports what was built and the result of every clean image.
  if grep -q "^smoke-source=OK" "$WORK/built/out/summary.txt" 2>/dev/null; then
    # A package that fails its tests is recorded in its result file and does not stop this build; a download that fails (a
    # distribution package, Rust, Bun) does. So it is tried three times: what was finished is kept, and no failed test is run
    # again.
    for attempt in 1 2 3; do
      docker buildx build -f docker/release.Dockerfile --build-context "build=$WORK/built" --build-arg TAG="$tag" \
        --progress plain --output "type=local,dest=$out" . > "$WORK/clean-images.log" 2>&1 && break
      tail -40 "$WORK/clean-images.log"
      if [ "$attempt" = 3 ]; then echo "::error::trying the packages in clean images did not finish"
      else echo "::warning::the clean images were not built (attempt $attempt of 3)"; sleep 60; fi
    done
  fi
  # Without the clean images' export (a step failed), what there is, for the check below to report on.
  [ -f "$out/summary.txt" ] || cp -a "$WORK/built/out/." "$out/"
  cp "$WORK/clean-images.log" "$out/" 2>/dev/null
  echo "--- compiler cache"; cat "$out/sccache.txt" 2>/dev/null
  echo "--- results"; check "$out"
}

case "${1:-}" in
  steps) steps ;;
  test-v*|v*) on_runner "$1" "${2:?the commit}" ;;
  *) sed -n '4,20p' "$0" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac
