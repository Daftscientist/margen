# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Sourced by scripts/margen-build and scripts/margen-engine. Chooses the build backend and runs a build on GitHub Actions.
# docs/BUILDING.md describes both backends for users; this file is the mechanics.
#
# The GitHub Actions backend, in order:
#   1. HEAD plus the working tree's changes to what the build reads (_gha_paths; uncommitted and untracked files included,
#      git-ignored files left out) is written as one commit on top of HEAD, through a temporary index, so the checkout's
#      own index, HEAD and branch are untouched. Changes anywhere else stay on this machine, as they do with Depot: what
#      is pushed can be read by everyone who can read the repository, and GitHub may serve the commit by its id for a
#      while after its ref is gone.
#   2. That commit is pushed to a throwaway ref, refs/margen-build/<id>-<nonce>. The ref is outside refs/heads/, so the push
#      starts no workflow: GitHub runs push workflows for branches and tags only, and every other workflow here has a bare
#      `push:` trigger. <id> is the mode, the checkout's directory name and a short hash of the machine and path, so a
#      checkout can find and remove its own refs left behind by a run that was killed.
#   3. .github/workflows/remote-build.yml is dispatched (gh workflow run) on main, given the commit and the request. It runs
#      on main so that every run reads and writes the same compiler caches: a GitHub Actions cache written by a run on
#      another ref is visible to that ref only.
#   4. The run is found by its name, which is the request's unique name, and asked about until it ends or the
#      time limit passes, when it is cancelled. When watching fails (a network or API error), the run goes on and is
#      watched again.
#   5. Its artifact is downloaded (gh run download) into the output directory, and the ref is deleted, also when the run
#      fails or this script is interrupted.
# gha_run's stdout is the caller's log. The few lines a person waiting should see (what is pushed where, the run's address, a
# ref that could not be deleted) also go to file descriptor 3, which the caller points at its own stderr.
# What it needs: git and the GitHub CLI, logged in (`gh auth login`) with the repo and workflow scopes. No repository secret.
#
# Settings:
#   MARGEN_BUILDER            depot or gha; unset: depot when a Depot login is set up, else gha, and gha also when the
#                             Depot build gives no result and the GitHub CLI is logged in
#   MARGEN_BUILD_SYSTEM       linux (default), macos or windows: the system scripts/margen-build builds and tests the crates
#                             on; or thumbv7em-none-eabihf or wasm32-unknown-unknown, a target with no operating system,
#                             which it only builds them for. All but linux always build on GitHub Actions.
#   MARGEN_GHA_REMOTE         the git remote to push to (default: origin)
#   MARGEN_GHA_REPO           owner/name of the GitHub repository (default: from the remote's URL)
#   MARGEN_GHA_WORKFLOW_REF   the branch whose remote-build.yml runs (default: main). Another branch runs that branch's
#                             version of the workflow, for testing a change to it; its runs share caches with each other only.
#   MARGEN_GHA_TIMEOUT        minutes to wait for the run, queueing included (default: 360 for crates, 400 for the engine)
#   MARGEN_GHA_POLL           seconds between progress checks (default: 60)
#   MARGEN_GHA_CACHE          the name of the set of caches the run uses (default: shared). Another name starts with
#                             empty caches and keeps its own: for measuring a cold build, or trying a change to the build
#                             without filling the shared caches with its objects. Letters, digits, dots and dashes.

# margen_depot_project: prints the Depot project to build in, or nothing: DEPOT_PROJECT, else what a local
# ~/bin/margen-depot-project prints (it can spread checkouts over several projects), else the id in ./depot.json.
margen_depot_project() {
  local project=${DEPOT_PROJECT:-}
  [ -n "$project" ] || { [ -x "$HOME/bin/margen-depot-project" ] && project=$("$HOME/bin/margen-depot-project"); }
  [ -n "$project" ] || project=$(python3 -c 'import json;print(json.load(open("depot.json"))["id"])' 2>/dev/null)
  echo "$project"
}

# margen_depot_missing CLI PROJECT TOKEN [ORG]: prints what is missing to build on Depot, or nothing when it is all there.
# ORG is given only by the tool that needs it.
margen_depot_missing() {
  local missing=""
  [ -x "$1" ] || missing+=", the Depot CLI (https://depot.dev/docs/cli/installation)"
  [ -n "$2" ] || missing+=", a project (run 'depot init' here or set DEPOT_PROJECT)"
  [ -n "$3" ] || missing+=", a token (run 'depot login' or set DEPOT_TOKEN)"
  [ $# -lt 4 ] || [ -n "$4" ] || missing+=", an organization (run 'depot login' or set DEPOT_ORG)"
  echo "${missing#, }"
}

# margen_choose_builder TOOL DEPOT_MISSING
# Prints depot or gha. DEPOT_MISSING is what margen_depot_missing printed. When it is empty, Depot is the choice, without
# asking Depot's API first (a project token cannot list projects, so such a probe would turn working project tokens
# away). A login that turns out not to work makes the Depot build end without a result, and the caller then runs the
# build once more on GitHub Actions. When something is missing, says what on stderr, since building on GitHub Actions
# publishes the changes. Exits 2 on a bad MARGEN_BUILDER. A DEPOT_BIN set by the caller (another Depot CLI, or a wrapper
# around it) always means Depot.
margen_choose_builder() {
  local tool=$1 missing=$2 system=${MARGEN_BUILD_SYSTEM:-linux}
  case "$system" in
    linux) ;;
    macos|windows|thumbv7em-none-eabihf|wasm32-unknown-unknown)
      if [ "$tool" != margen-build ]; then echo "$tool: MARGEN_BUILD_SYSTEM=$system is for margen-build only" >&2; exit 2; fi
      if [ "${MARGEN_BUILDER:-gha}" != gha ]; then echo "$tool: MARGEN_BUILD_SYSTEM=$system needs GitHub Actions; the Depot backend builds for Linux only" >&2; exit 2; fi
      echo gha; return ;;
    *) echo "$tool: MARGEN_BUILD_SYSTEM must be linux, macos, windows, thumbv7em-none-eabihf or wasm32-unknown-unknown, not '$system'" >&2; exit 2 ;;
  esac
  case "${MARGEN_BUILDER:-}" in
    depot|gha) echo "$MARGEN_BUILDER"; return ;;
    "") ;;
    *) echo "$tool: MARGEN_BUILDER must be depot or gha, not '$MARGEN_BUILDER'" >&2; exit 2 ;;
  esac
  if [ -n "${DEPOT_BIN:-}" ] || [ -z "$missing" ]; then echo depot; return; fi
  echo "$tool: not building on Depot, which needs $missing. Set MARGEN_BUILDER=depot to never use GitHub Actions." >&2
  echo gha
}

# gha_ready: whether a logged-in GitHub CLI is available.
gha_ready() { command -v gh > /dev/null && gh auth status > /dev/null 2>&1; }

# gha_check TOOL: exit 2 with a message unless a logged-in GitHub CLI is available.
gha_check() {
  command -v gh > /dev/null || { echo "$1: the GitHub CLI (gh) is needed to build on GitHub Actions (https://cli.github.com)" >&2; exit 2; }
  gh auth status > /dev/null 2>&1 || { echo "$1: the GitHub CLI is not logged in; run 'gh auth login'" >&2; exit 2; }
}

# gha_repo REMOTE: owner/name from the remote's URL (https://github.com/o/n(.git) or git@github.com:o/n(.git)), or nothing
# when it is not a GitHub URL. A user name and token in the URL are dropped: the result is printed and logged.
gha_repo() {
  git remote get-url "$1" 2>/dev/null |
    sed -nE 's#/$##; s#\.git$##; s#^(https://([^@/]*@)?|ssh://git@|git@)github\.com[:/]([^/@]+/[^/@]+)$#\3#p'
}

# _gha_find_run REQUEST: the id of the run started for the request, or nothing while GitHub does not list it yet. The run
# carries the request's name (run-name in the workflow); the dispatch API does not return its id.
_gha_find_run() {
  gh run list -R "$_gha_repo" -w remote-build.yml -e workflow_dispatch -L 100 --json databaseId,displayTitle \
    -q ".[] | select(.displayTitle == \"$1\") | .databaseId" 2>/dev/null | head -1
}

# _gha_tell MESSAGE: to the log and to the person waiting.
_gha_tell() { echo "$1"; { echo "$1" >&3; } 2> /dev/null || true; }

# _gha_paths MODE: what the build of MODE reads from the checkout: the context Depot gets
# (.depot/cargo.Dockerfile.dockerignore, .depot/engine.Dockerfile.dockerignore), and the image and scripts the runner uses.
_gha_paths() {
  case "$1" in
    crates) printf '%s\n' Cargo.toml Cargo.lock .cargo crates examples bindings/conformance/cases.json bindings/conformance/geometry.json bindings/conformance/animations.json .depot scripts/gha-build ;;
    engine) printf '%s\n' webkit scripts tests crates .depot ;;
  esac
}

# _gha_tree MODE INDEX: prints the tree to build: HEAD with the working tree's changes to _gha_paths. INDEX is a scratch
# file. It starts as a copy of the checkout's index, whose file times spare git rehashing every unchanged file, and is reset
# to HEAD so that changes staged elsewhere are left out.
_gha_tree() {
  local path
  cp "$(git rev-parse --git-path index)" "$2" 2>/dev/null
  export GIT_INDEX_FILE=$2
  git read-tree --reset HEAD || return 1
  while read -r path; do
    # git add refuses a path that is neither in the working tree nor in the index.
    [ -e "$path" ] || [ -n "$(git ls-files -- "$path" | head -1)" ] || continue
    git add -A -- "$path" || return 1
  done < <(_gha_paths "$1")
  git write-tree
}

# _gha_wait COMMAND...: runs the command in the background and waits for it, so that an interrupt or a TERM is handled at
# once: bash runs a trap only after the foreground command ends, and `wait` is the exception. Its status is the command's;
# its output is dropped and its errors go to $_gha_tmp/error.
_gha_wait() {
  local rc
  "$@" > /dev/null 2> "$_gha_tmp/error" 3>&- &
  _gha_child=$!
  wait "$_gha_child"; rc=$?
  _gha_child=""
  return "$rc"
}

# _gha_status RUN: prints how GitHub says the run stands. One API call; prints nothing and fails when it cannot be asked.
_gha_status() { gh api "repos/$_gha_repo/actions/runs/$1" -q .status 2> "$_gha_tmp/error"; }

# _gha_wait_completed RUN SECONDS POLL: waits until the run has ended; fails when it has not within SECONDS. It does not use
# `gh run watch`, which makes several API calls at each check: an account has 5,000 an hour for all its builds together. When
# GitHub cannot say how the run stands (a network error, or that limit), the run counts as still going, and is asked about
# again after a pause that grows to five minutes.
_gha_wait_completed() {
  local run=$1 poll=$3 pause=$3 left status
  local deadline=$((SECONDS + $2))
  while :; do
    if status=$(_gha_status "$run"); then
      [ "$status" = completed ] && return
      pause=$poll
    else
      pause=$((pause * 2)); [ "$pause" -le 300 ] || pause=300
      echo "could not ask how the run stands ($(grep . "$_gha_tmp/error" | tail -1 | cut -c1-200)); asking again in $pause s"
    fi
    left=$((deadline - SECONDS)); [ "$left" -gt 0 ] || return 1
    _gha_wait sleep "$((pause < left ? pause : left))"
  done
}

# _gha_watch TOOL RUN MINUTES POLL: waits until the run has ended, or cancels it after MINUTES. Nothing but the time limit
# cancels it.
_gha_watch() {
  local tool=$1 run=$2 minutes=$3 poll=$4
  _gha_wait_completed "$run" "$((minutes * 60))" "$poll" && return
  _gha_tell "$tool: the run did not finish within $minutes minutes; cancelling it"
  gh run cancel "$run" -R "$_gha_repo" 2>&1
  # A cancelled run still uploads the results it had, which takes it a moment.
  _gha_wait_completed "$run" 300 "$poll"
}

# _gha_download RUN ARTIFACT DEST: the artifact's files into DEST. Tried again after a network or API error, so that one
# does not lose a finished run's results; by way of a scratch directory, so that DEST never gets half of them.
_gha_download() {
  local try error
  for try in 1 2 3 4 5; do
    rm -rf "$_gha_tmp/results"
    if error=$(gh run download "$1" -R "$_gha_repo" -n "$2" -D "$_gha_tmp/results" 2>&1); then
      mkdir -p "$3" && cp -R "$_gha_tmp/results/." "$3/"
      return
    fi
    echo "downloading $2 failed: $error"
    # gh's words for a run that has no such artifact: asking again does not help.
    [[ "$error" == *"no artifact matches"* || "$error" == *"no valid artifacts"* ]] && return 1
    [ "$try" = 5 ] || _gha_wait sleep $((try * 15))
  done
  return 1
}

_gha_cleanup() {
  [ -z "${_gha_tmp:-}" ] || rm -rf "$_gha_tmp"
  _gha_tmp=""
  [ -n "${_gha_ref:-}" ] || return 0
  local ref=$_gha_ref left
  _gha_ref=""
  if git push -q "$_gha_remote" --delete "$ref" > /dev/null 2>&1; then
    echo "deleted $ref"
  elif left=$(git ls-remote "$_gha_remote" "$ref" 2>/dev/null) && [ -z "$left" ]; then
    # The push that should have created it failed, or it was deleted by hand.
    echo "$ref is not on the remote"
  else
    _gha_tell "warning: could not delete the throwaway ref; delete it with: git push $_gha_remote --delete $ref"
  fi
}

_gha_interrupted() {
  # A second interrupt must not stop the clean-up half way.
  trap '' INT TERM
  [ -n "${_gha_child:-}" ] && kill "$_gha_child" 2>/dev/null
  # Interrupted between the dispatch and the run's appearance: give GitHub a moment to list it, so that it can be cancelled.
  if [ -z "${_gha_run:-}" ] && [ -n "${_gha_dispatched:-}" ]; then
    local i
    for i in 1 2 3 4 5; do _gha_run=$(_gha_find_run "$_gha_dispatched"); [ -n "$_gha_run" ] && break; sleep 2; done
  fi
  [ -n "${_gha_run:-}" ] && gh run cancel "$_gha_run" -R "$_gha_repo" > /dev/null 2>&1 && echo "cancelled run $_gha_run"
  _gha_cleanup
  exit 130
}

# gha_run TOOL MODE ARTIFACT DEST [NAME=VALUE...]
# Runs one remote-build.yml request of MODE (crates or engine) with the given workflow inputs, and downloads the run's
# artifact ARTIFACT into DEST. Progress goes to stdout (the caller sends it to a log). Returns 0 when the artifact was
# downloaded, whatever the build's own result, which is in the artifact; 1 when there is none.
gha_run() {
  local tool=$1 mode=$2 artifact=$3 dest=$4; shift 4
  local root; root=$(git rev-parse --show-toplevel) || return 1
  _gha_remote=${MARGEN_GHA_REMOTE:-origin}
  _gha_repo=${MARGEN_GHA_REPO:-$(gha_repo "$_gha_remote")}
  [ -n "$_gha_repo" ] || { echo "$tool: cannot tell the GitHub repository of remote '$_gha_remote'; set MARGEN_GHA_REPO"; return 1; }
  [[ "${MARGEN_GHA_CACHE:-shared}" =~ ^[A-Za-z0-9._-]+$ ]] || { echo "$tool: MARGEN_GHA_CACHE: letters, digits, dots and dashes only"; return 1; }
  local workflow_ref=${MARGEN_GHA_WORKFLOW_REF:-main}
  local poll=${MARGEN_GHA_POLL:-60}
  local limit=${MARGEN_GHA_TIMEOUT:-$([ "$mode" = engine ] && echo 400 || echo 360)}
  local name id request tree commit f run="" i
  name=$(basename "$root" | tr -c 'A-Za-z0-9._\n-' '-' | cut -c1-40)
  id="$mode-$name-$(printf '%s' "$(hostname)$root" | sha256sum | cut -c1-6)"
  request="$id-$(date +%Y%m%d%H%M%S)-$(od -An -N3 -tx1 /dev/urandom | tr -d ' \n')"

  # Refs of this checkout left by a run that was killed before it could delete them (one run at a time per checkout).
  git ls-remote "$_gha_remote" "refs/margen-build/$id-*" 2>/dev/null | while read -r _ f; do
    git push -q "$_gha_remote" --delete "$f" > /dev/null 2>&1 && echo "deleted the stale ref $f"
  done

  # 1. The working tree as a commit.
  # The scratch directory, and from step 2 the throwaway ref, are deleted on every way out from here.
  _gha_ref="" _gha_run="" _gha_child="" _gha_dispatched=""
  _gha_tmp=$(mktemp -d) || return 1
  trap _gha_cleanup EXIT
  trap _gha_interrupted INT TERM
  tree=$(_gha_tree "$mode" "$_gha_tmp/index") || { echo "$tool: could not record the working tree"; _gha_cleanup; return 1; }
  commit=$(git commit-tree "$tree" -p HEAD -m "$tool request $request (throwaway; deleted after the run)") || { _gha_cleanup; return 1; }

  # 2. The throwaway ref.
  _gha_ref="refs/margen-build/$request"
  _gha_tell "$tool: building on GitHub Actions. This pushes your commits and changes to github.com/$_gha_repo, where anyone who can read the repository can see them, possibly also after the build (docs/BUILDING.md)."
  echo "pushing $commit to $_gha_ref"
  git push -q "$_gha_remote" "$commit:$_gha_ref" || { echo "$tool: git push to $_gha_remote failed"; _gha_cleanup; return 1; }

  # 3. The request.
  local fields=(-f request="$request" -f sha="$commit" -f mode="$mode" -f cache="${MARGEN_GHA_CACHE:-shared}")
  for f in "$@"; do fields+=(-f "$f"); done
  # Sent only when it is not the default, so that a workflow from before this input still accepts the request.
  [ "${MARGEN_BUILD_SYSTEM:-linux}" = linux ] || fields+=(-f system="$MARGEN_BUILD_SYSTEM")
  echo "dispatching remote-build.yml on $workflow_ref"
  if ! gh workflow run remote-build.yml -R "$_gha_repo" --ref "$workflow_ref" "${fields[@]}"; then
    echo "$tool: could not start .github/workflows/remote-build.yml on $workflow_ref of $_gha_repo"; _gha_cleanup; return 1
  fi

  _gha_dispatched=$request

  # 4. The run, found by the request's name, and its end.
  for i in $(seq 40); do
    run=$(_gha_find_run "$request")
    [ -n "$run" ] && break
    sleep 3
  done
  [ -n "$run" ] || { echo "$tool: the dispatched run did not appear"; _gha_cleanup; return 1; }
  _gha_run=$run
  _gha_tell "$tool: run https://github.com/$_gha_repo/actions/runs/$run"
  _gha_watch "$tool" "$run" "$limit" "$poll"
  gh run view "$run" -R "$_gha_repo" 2>&1 | sed -n '1,40p'

  # 5. The results.
  if ! _gha_download "$run" "$artifact" "$dest"; then
    echo "$tool: the run left no $artifact artifact"; _gha_cleanup; return 1
  fi
  _gha_cleanup
  trap - EXIT INT TERM
  return 0
}
