#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# The runner side of the GitHub Actions build backend: the steps of .github/workflows/remote-build.yml, and of the engine
# job of bindings.yml, that are more than a line. Run from the root of the checkout, on a GitHub-hosted Ubuntu runner.
#
#   runner.sh prepare GB     make sure a disk has GB gigabytes free, removing preinstalled toolchains the builds do not use
#                            if needed, and choose the work directory on the disk with the most room (exported as WORK);
#                            also checks $CACHE_NAME, the name of the set of caches the run uses
#   runner.sh image KIND     the toolchain image of .depot/KIND.Dockerfile (cargo, engine or bindings), exported as IMAGE: pulled
#                            from ghcr.io when this version of the Dockerfile was built before, else built here and pushed
#   runner.sh crates         build and test $CRATES (scripts/gha-build/crates.sh) in the cargo image; results in $WORK/out
#   runner.sh bindings       the language bindings against the real engine (scripts/gha-build/bindings.sh) in the bindings
#                            image; results in $WORK/out. Fails when a step failed
#   runner.sh engine         the engine stage of scripts/margen-engine in the engine image; results in $WORK/out. Exports
#                            SUITES_OK=1 when the test-suite checkouts are complete, and so fit to be cached
#   runner.sh summary DIR    a Markdown summary of the engine results in DIR, for the job summary
#
# The images are tagged with a hash of their Dockerfile, so a change to the Dockerfile builds a new one, as Depot's layer
# cache does. Containers get no GitHub token, only the cache service's variables that sccache needs.
set -uo pipefail

export_env() { echo "$1=$2" >> "${GITHUB_ENV:-/dev/null}"; export "$1=$2"; }

# Free gigabytes on the file system holding $1.
free_gb() { df -BG --output=avail "$1" 2>/dev/null | tail -1 | tr -dc 0-9; }

prepare() {
  local need=$1 best=/ dir
  # The cache set's name goes into cache keys and sccache's cache version.
  [[ "${CACHE_NAME:-}" =~ ^[A-Za-z0-9._-]+$ ]] || { echo "::error::bad cache name '${CACHE_NAME:-}'"; exit 1; }
  df -h / /mnt 2>/dev/null
  if [ "$(free_gb /)" -lt "$need" ] && { [ ! -d /mnt ] || [ "$(free_gb /mnt)" -lt "$need" ]; }; then
    # The usual removal of preinstalled toolchains nothing here uses: .NET, Android, Haskell, CodeQL, Swift, browsers.
    echo "freeing space on /"
    sudo rm -rf /usr/share/dotnet /usr/local/lib/android /opt/ghc /usr/local/.ghcup /opt/hostedtoolcache/CodeQL \
      /usr/share/swift /usr/local/share/chromium /usr/local/share/powershell /opt/microsoft /opt/google || true
    sudo docker image prune -af > /dev/null 2>&1 || true
    df -h /
  fi
  [ -d /mnt ] && [ "$(free_gb /mnt)" -gt "$(free_gb /)" ] && best=/mnt
  dir=$best/margen-work
  [ "$best" = / ] && dir=$HOME/margen-work
  sudo mkdir -p "$dir" && sudo chown "$(id -u):$(id -g)" "$dir"
  [ "$(free_gb "$dir")" -ge "$need" ] || echo "::warning::only $(free_gb "$dir") GB free for the build ($need GB wanted)"
  echo "work directory: $dir ($(free_gb "$dir") GB free)"
  export_env WORK "$dir"
}

image() {
  local kind=$1 dockerfile=.depot/$1.Dockerfile tag name empty
  tag=$(sha256sum "$dockerfile" | cut -c1-16)
  name="ghcr.io/${GITHUB_REPOSITORY,,}-$kind-toolchain:$tag"
  if [ -n "${GITHUB_TOKEN:-}" ]; then
    echo "$GITHUB_TOKEN" | docker login ghcr.io -u "$GITHUB_ACTOR" --password-stdin > /dev/null 2>&1 || true
  fi
  local t=$SECONDS
  if docker pull -q "$name" > /dev/null 2>&1; then
    echo "pulled $name ($((SECONDS - t)) s)"
  else
    # Only the toolchain stage: it reads nothing from the build context, so the context is an empty directory.
    empty=$(mktemp -d)
    docker build -q --target toolchain -f "$dockerfile" -t "$name" \
      --label "org.opencontainers.image.source=https://github.com/$GITHUB_REPOSITORY" "$empty" || { echo "::error::building $dockerfile failed"; exit 1; }
    echo "built $name ($((SECONDS - t)) s)"
    # Best effort: a run without the packages permission (a pull request from a fork) builds the image every time.
    if docker push -q "$name" > /dev/null 2>&1; then echo "pushed $name"; else echo "::notice::could not push $name; the next run builds it again"; fi
  fi
  export_env IMAGE "$name"
  export_env IMAGE_TAG "$tag"
}

# The cache service's variables, which sccache's GitHub Actions backend reads (set in the environment by the workflow).
cache_env() {
  local v args=()
  for v in ACTIONS_RESULTS_URL ACTIONS_RUNTIME_TOKEN ACTIONS_CACHE_URL ACTIONS_CACHE_SERVICE_V2; do
    [ -n "${!v:-}" ] && args+=(-e "$v")
  done
  printf '%s\n' "${args[@]}"
}

crates() {
  local args; mapfile -t args < <(cache_env)
  mkdir -p "$WORK/out" "$WORK/cargo-registry" "$WORK/target"
  # The checkout is the source, as the Depot context is; the target directory goes on the work disk. The compiler cache's
  # entries are named after the toolchain image and the cache set, so a new toolchain or another set starts empty
  # instead of reading the old one's.
  docker run --rm -v "$PWD:/src" -w /src -v "$WORK/target:/src/target" -v "$WORK/cargo-registry:/root/.cargo/registry" \
    -v "$WORK/out:/out" -e CRATES -e JOBS -e OUT=/out \
    -e SCCACHE_GHA_ENABLED=true -e SCCACHE_GHA_RW_MODE -e SCCACHE_GHA_VERSION="margen-cargo-$IMAGE_TAG-$CACHE_NAME" "${args[@]}" \
    "$IMAGE" bash scripts/gha-build/crates.sh
  echo "--- results"; cat "$WORK/out/results.txt" 2>/dev/null
  echo "--- compiler cache"; cat "$WORK/out/sccache.txt" 2>/dev/null
}

bindings() {
  local args step status=0; mapfile -t args < <(cache_env)
  mkdir -p "$WORK/out" "$WORK/cargo-registry" "$WORK/target"
  # As for the crates. The tests write into the checkout (each language's build directory), which this job then throws away;
  # Go must not ask git about a checkout that another user owns.
  docker run --rm -v "$PWD:/src" -w /src -v "$WORK/target:/src/target" -v "$WORK/cargo-registry:/root/.cargo/registry" \
    -v "$WORK/out:/out" -e JOBS -e OUT=/out -e GOFLAGS=-buildvcs=false \
    -e SCCACHE_GHA_ENABLED=true -e SCCACHE_GHA_VERSION="margen-bindings-$IMAGE_TAG-$CACHE_NAME" "${args[@]}" \
    "$IMAGE" bash scripts/gha-build/bindings.sh
  for step in build rust languages check; do
    grep -q "^$step=OK" "$WORK/out/summary.txt" 2>/dev/null && continue
    status=1; echo "::error::$step did not pass"
    grep -E "error|FAILED|panicked|not ok|undefined" "$WORK/out/$step.log" 2>/dev/null | head -30
    tail -40 "$WORK/out/$step.log" 2>/dev/null
  done
  echo "--- compiler cache"; cat "$WORK/out/sccache.txt" 2>/dev/null
  return "$status"
}

engine() {
  mkdir -p "$WORK/out" "$WORK/cache/src" "$WORK/cache/build" "$WORK/cache/ccache" "$WORK/cache/suites"
  # The context Depot gets (.depot/engine.Dockerfile.dockerignore): webkit/, scripts/, tests/ and crates/, without build
  # output and Python caches.
  rm -rf "$WORK/ctx" && mkdir -p "$WORK/ctx"
  rsync -a --exclude='/crates/*/target/' --exclude='/crates/*/*/target/' --exclude='__pycache__/' --exclude='*.pyc' \
    webkit scripts tests crates "$WORK/ctx/" || { echo "::error::copying the context failed"; exit 1; }
  docker run --rm -v "$WORK/ctx:/ctx:ro" -v "$WORK/cache:/cache" -v "$WORK/out:/out" \
    -e STEPS -e TARGETS -e EXEC -e UPDATE -e CCACHE_MAXSIZE \
    "$IMAGE" bash -c 'cp /ctx/scripts/margen-engine /opt/margen-engine && bash /opt/margen-engine --stage'
  # The stage printed its summary lines as it went.
  [ -f "$WORK/out/status" ] || { mkdir -p "$WORK/out"; echo "fail: engine stage" > "$WORK/out/status"; }
  # The files are root's (written in the container); let the cache and artifact steps read and later remove them.
  sudo chown -R "$(id -u):$(id -g)" "$WORK/out" "$WORK/cache/ccache" "$WORK/cache/suites"
  # A cache entry is never replaced, so an empty or half-fetched checkout must not become one: the stage leaves suites.ok
  # only after a fetch that ran to its end (not without a step that reads the suites, or after a failed build).
  if [ -f "$WORK/cache/suites.ok" ] && [ -d "$WORK/cache/suites/wpt/.git" ] && [ -d "$WORK/cache/suites/webkit-layouttests/.git" ]; then
    export_env SUITES_OK 1
  fi
}

summary() {
  local r=$1
  echo "## Integrated engine"; echo; echo '```'; cat "$r/summary.txt" 2>/dev/null; echo '```'
  if [ -f "$r/wpt/areas.json" ]; then
    echo; echo "### Web-platform-tests subset"; echo; python3 scripts/verify/wpt-readme.py "$r/wpt/areas.json" --markdown
    echo; echo '```'; head -40 "$r/wpt/compare.txt"; echo '```'
  fi
  if [ -f "$r/layouttests/run.log" ]; then echo; echo "### LayoutTests reftests"; echo; echo '```'; tail -5 "$r/layouttests/run.log"; echo '```'; fi
}

case "${1:-}" in
  prepare) prepare "${2:?gigabytes}" ;;
  image) image "${2:?cargo, engine or bindings}" ;;
  crates) crates ;;
  bindings) bindings ;;
  engine) engine ;;
  summary) summary "${2:?results directory}" ;;
  *) sed -n '4,19p' "$0" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac
