#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
#
# The script tests on GitHub-hosted runners: the parts of the script-build, script-tests and script-results jobs of
# .github/workflows/engine.yml that are more than a line. Run from the root of the checkout, after
# `scripts/gha-build/runner.sh prepare` and `image cargo`, which export WORK (the work directory) and IMAGE (the toolchain
# image of docker/cargo.Dockerfile). Bun is not in that image: it is downloaded here. Needs no secret.
#
#   ci.sh key checkout  print the cache key of the web-platform-tests checkout, from what decides which tests are fetched
#   ci.sh build         fetch the checkout into $WORK/wpt, build libmargen.so and the replayers (job.sh: fetch, build,
#                       replayers) with sccache on the GitHub Actions cache, and pack them as $WORK/programs.tar.gz
#   ci.sh test I/N      unpack $WORK/programs.tar.gz and run the I-th of N parts of the pages and their replays
#   ci.sh summary DIR   a Markdown summary of the combined results in DIR (combine.py), for the job summary
# build and test leave job.sh's output in $WORK/out and exit with 1 when a step failed.
set -uo pipefail
here=scripts/verify/wpt-bun
# The version of Bun that the pages run under.
BUN_VERSION=1.1.38

# job.sh in a container of the toolchain image, the checkout at /src and Bun mounted at /root/.bun/bin, where wpt.py looks for it.
job() {
  local v zip=$WORK/bun.zip cache=()
  # The compiler cache the crates' builds use (runner.sh crates), so that a build here starts from what main compiled.
  # Only the build needs it, and only when the workflow handed over the cache service's variables.
  if [ -n "${ACTIONS_RUNTIME_TOKEN:-}" ]; then
    cache=(-e SCCACHE_GHA_ENABLED=true -e SCCACHE_GHA_VERSION="margen-cargo-$IMAGE_TAG-$CACHE_NAME")
    for v in ACTIONS_RESULTS_URL ACTIONS_RUNTIME_TOKEN ACTIONS_CACHE_URL ACTIONS_CACHE_SERVICE_V2; do
      [ -z "${!v:-}" ] || cache+=(-e "$v")
    done
  fi
  mkdir -p "$WORK/bun" "$WORK/out" "$WORK/wpt" "$WORK/target" "$WORK/cargo-registry"
  if [ ! -x "$WORK/bun/bun" ]; then
    curl -fsSL --retry 5 -o "$zip" "https://github.com/oven-sh/bun/releases/download/bun-v$BUN_VERSION/bun-linux-x64.zip" \
      && unzip -q -j "$zip" bun-linux-x64/bun -d "$WORK/bun" && rm "$zip" || { echo "::error::could not install Bun $BUN_VERSION"; exit 1; }
  fi
  docker run --rm --init -v "$PWD:/src" -w /src -v "$WORK/target:/src/target" -v "$WORK/cargo-registry:/root/.cargo/registry" \
    -v "$WORK/out:/out" -v "$WORK/wpt:/cache/wpt" -v "$WORK/bun:/root/.bun/bin:ro" \
    "${cache[@]}" -e RUSTC_WRAPPER=sccache -e CARGO_INCREMENTAL=0 \
    -e GIT_CONFIG_COUNT=1 -e GIT_CONFIG_KEY_0=safe.directory -e GIT_CONFIG_VALUE_0='*' \
    -e STEPS="$1" -e SHARD="${2:-}" "$IMAGE" bash $here/job.sh
  # The files are root's; the cache and artifact steps read them, and the tests read the checkout as this user.
  sudo chown -R "$(id -u):$(id -g)" "$WORK/out" "$WORK/wpt" "$WORK/cargo-registry" "$WORK/target"
  local step failed=0
  for step in ${1//,/ }; do
    grep -q "^$step=OK" "$WORK/out/summary.txt" && continue
    failed=1
    echo "::group::$step.log (end)"; tail -60 "$WORK/out/$step.log" 2>/dev/null; echo "::endgroup::"
    echo "::error::the step $step failed"
  done
  return $failed
}

key() {
  case "$1" in
    checkout) cat tests/reftests/WPT_REV scripts/fetch-wpt.sh scripts/verify/wpt-scope.py tests/wpt/scope.tsv | sha256sum | cut -c1-20 ;;
    *) echo "ci.sh key: checkout" >&2; exit 2 ;;
  esac
}

build() {
  job fetch,build,replayers || exit 1
  tail -14 "$WORK/out/build.log"
  # tar keeps the programs executable, which an artifact does not. The paths stay the same in the test jobs, so the
  # replayers find the library.
  tar -C "$WORK/target" -czf "$WORK/programs.tar.gz" release/libmargen.so wpt-bun-replayers/complete \
    wpt-bun-replayers/replay-rust wpt-bun-replayers/replay-c wpt-bun-replayers/replay-cpp || exit 1
  ls -la "$WORK/programs.tar.gz"
}

test_part() {
  mkdir -p "$WORK/target" && tar -C "$WORK/target" -xzf "$WORK/programs.tar.gz" || exit 1
  # fetch only checks the checkout out again when the cache had it.
  job fetch,bun,replay "$1"
  local rc=$?
  cat "$WORK/out/wpt/bun-summary.txt" 2>/dev/null
  tail -20 "$WORK/out/replay.log" 2>/dev/null
  return $rc
}

summary() {
  echo "## Script tests under Bun"; echo; echo '```'
  cat "$1/wpt/bun-summary.txt" 2>/dev/null; head -40 "$1/wpt/compare.txt" 2>/dev/null; tail -5 "$1/combine.txt" 2>/dev/null; echo '```'
  if [ -f "$1/replay/summary.json" ]; then
    echo; echo "### One test suite, five languages"; echo
    python3 $here/replay-readme.py --markdown "$1/replay/summary.json"
  fi
}

case "${1:-}" in
  key) key "${2:-}" ;;
  build) build ;;
  test) test_part "${2:?I/N}" ;;
  summary) summary "${2:?results directory}" ;;
  *) sed -n '5,16p' "$0" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac
