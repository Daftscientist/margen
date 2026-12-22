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
#   4. The run is found by its name, which is the request's unique name, and watched (gh run watch) until it ends or the
#      time limit passes, when it is cancelled.
#   5. Its artifact is downloaded (gh run download) into the output directory, and the ref is deleted, also when the run
#      fails or this script is interrupted.
# gha_run's stdout is the caller's log. The few lines a person waiting should see (what is pushed where, the run's address, a
# ref that could not be deleted) also go to file descriptor 3, which the caller points at its own stderr.
# What it needs: git and the GitHub CLI, logged in (`gh auth login`) with the repo and workflow scopes. No repository secret.
#
# Settings:
#   MARGEN_BUILDER            depot or gha; unset: depot when a Depot login is set up, else gha, and gha also when the
#                             Depot build gives no result and the GitHub CLI is logged in
#   MARGEN_GHA_REMOTE         the git remote to push to (default: origin)
#   MARGEN_GHA_REPO           owner/name of the GitHub repository (default: from the remote's URL)
#   MARGEN_GHA_WORKFLOW_REF   the branch whose remote-build.yml runs (default: main). Another branch runs that branch's
#                             version of the workflow, for testing a change to it; its runs share caches with each other only.
#   MARGEN_GHA_TIMEOUT        minutes to wait for the run, queueing included (default: 360 for crates, 400 for the engine)
#   MARGEN_GHA_POLL           seconds between progress checks (default: 30)
#   MARGEN_GHA_CACHE          the name of the set of caches the run uses (default: shared). Another name starts with
#                             empty caches and keeps its own: for measuring a cold build, or trying a change to the build
#                             without filling the shared caches with its objects. Letters, digits, dots and dashes.

# margen_choose_builder TOOL DEPOT_READY
# Prints depot or gha. DEPOT_READY is 1 when the caller found a Depot CLI, a project and a token: Depot is then the
# choice, without asking Depot's API first (a project token cannot list projects, so such a probe would turn working
# project tokens away). A login that turns out not to work makes the Depot build end without a result, and the caller
# then runs the build once more on GitHub Actions. Exits 2 on a bad MARGEN_BUILDER. A DEPOT_BIN set by the caller (a
# wrapper such as scripts/size-report.py) always means Depot.
margen_choose_builder() {
  local tool=$1 ready=$2
  case "${MARGEN_BUILDER:-}" in
    depot|gha) echo "$MARGEN_BUILDER"; return ;;
    "") ;;
    *) echo "$tool: MARGEN_BUILDER must be depot or gha, not '$MARGEN_BUILDER'" >&2; exit 2 ;;
  esac
  if [ -n "${DEPOT_BIN:-}" ] || [ "$ready" = 1 ]; then echo depot; else echo gha; fi
}

# gha_ready: whether a logged-in GitHub CLI is available.
gha_ready() { command -v gh > /dev/null && gh auth status > /dev/null 2>&1; }

# gha_check TOOL: exit 2 with a message unless a logged-in GitHub CLI is available.
gha_check() {
  command -v gh > /dev/null || { echo "$1: the GitHub CLI (gh) is needed to build on GitHub Actions (https://cli.github.com)" >&2; exit 2; }
  gh auth status > /dev/null 2>&1 || { echo "$1: the GitHub CLI is not logged in; run 'gh auth login'" >&2; exit 2; }
}

# gha_repo REMOTE: owner/name from the remote's URL (https://github.com/o/n(.git) or git@github.com:o/n(.git)).
gha_repo() {
  git remote get-url "$1" 2>/dev/null | sed -E 's#^(https://|ssh://git@|git@)github\.com[:/]##; s#\.git$##; s#/$##'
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
    crates) printf '%s\n' Cargo.toml Cargo.lock .cargo crates examples bindings/conformance/cases.json .depot scripts/gha-build ;;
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

_gha_cleanup() {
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
  [ -n "${_gha_watch:-}" ] && kill "$_gha_watch" 2>/dev/null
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
  local poll=${MARGEN_GHA_POLL:-30}
  local limit=${MARGEN_GHA_TIMEOUT:-$([ "$mode" = engine ] && echo 400 || echo 360)}
  local name id request tmp tree commit f run="" i
  name=$(basename "$root" | tr -c 'A-Za-z0-9._\n-' '-' | cut -c1-40)
  id="$mode-$name-$(printf '%s' "$(hostname)$root" | sha256sum | cut -c1-6)"
  request="$id-$(date +%Y%m%d%H%M%S)-$(od -An -N3 -tx1 /dev/urandom | tr -d ' \n')"

  # Refs of this checkout left by a run that was killed before it could delete them (one run at a time per checkout).
  git ls-remote "$_gha_remote" "refs/margen-build/$id-*" 2>/dev/null | while read -r _ f; do
    git push -q "$_gha_remote" --delete "$f" > /dev/null 2>&1 && echo "deleted the stale ref $f"
  done

  # 1. The working tree as a commit.
  tmp=$(mktemp -d) || return 1
  if ! tree=$(_gha_tree "$mode" "$tmp/index"); then
    rm -rf "$tmp"; echo "$tool: could not record the working tree"; return 1
  fi
  rm -rf "$tmp"
  commit=$(git commit-tree "$tree" -p HEAD -m "$tool request $request (throwaway; deleted after the run)") || return 1

  # 2. The throwaway ref, deleted on every way out from here.
  _gha_ref="refs/margen-build/$request" _gha_run="" _gha_watch="" _gha_dispatched=""
  trap _gha_cleanup EXIT
  trap _gha_interrupted INT TERM
  _gha_tell "$tool: building on GitHub Actions. This pushes your commits and changes to github.com/$_gha_repo, where anyone who can read the repository can see them, possibly also after the build (docs/BUILDING.md)."
  echo "pushing $commit to $_gha_ref"
  git push -q "$_gha_remote" "$commit:$_gha_ref" || { echo "$tool: git push to $_gha_remote failed"; _gha_cleanup; return 1; }

  # 3. The request.
  local fields=(-f request="$request" -f sha="$commit" -f mode="$mode" -f cache="${MARGEN_GHA_CACHE:-shared}")
  for f in "$@"; do fields+=(-f "$f"); done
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
  # In the background, so that an interrupt or a TERM is handled at once: bash runs a trap only after the foreground
  # command ends, and `wait` is the exception.
  timeout "$((limit * 60))" gh run watch "$run" -R "$_gha_repo" -i "$poll" > /dev/null 2>&1 3>&- &
  _gha_watch=$!
  if ! wait "$_gha_watch"; then
    # gh run watch ends with the run; a time-out (or an API error) leaves it going.
    if [ "$(gh run view "$run" -R "$_gha_repo" --json status -q .status 2>/dev/null)" != completed ]; then
      gh run cancel "$run" -R "$_gha_repo" > /dev/null 2>&1
      echo "$tool: the run did not finish within $limit minutes and was cancelled"
    fi
  fi
  _gha_watch=""
  gh run view "$run" -R "$_gha_repo" 2>&1 | sed -n '1,40p'

  # 5. The results.
  if ! gh run download "$run" -R "$_gha_repo" -n "$artifact" -D "$dest"; then
    echo "$tool: the run left no $artifact artifact"; _gha_cleanup; return 1
  fi
  _gha_cleanup
  trap - EXIT INT TERM
  return 0
}
