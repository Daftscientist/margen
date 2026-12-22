# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Sourced by margen-sanitize, margen-fuzz and margen-bindings: finds the Depot CLI, project, token and organisation the same way margen-build
# does, and defines depot_run, which runs one remote build and leaves its exported files in $out.
#
# Settings, in the order they are looked up:
#   DEPOT_BIN      the depot executable (default: depot on PATH, else ~/.depot/bin/depot)
#   DEPOT_PROJECT  the Depot project id (default: "id" in depot.json, which `depot init` writes)
#   DEPOT_TOKEN    an API token (default: api_token in ~/.config/depot/depot.yaml, written by `depot login`)
#   DEPOT_ORG      the organisation id for the build cache (default: org_id in the same file)
#   DEPOT_CONFIG   another path for that file
# In CI set DEPOT_PROJECT, DEPOT_TOKEN and DEPOT_ORG as repository secrets or variables.

root=$(git rev-parse --show-toplevel 2>/dev/null) || { echo "$tool: run inside a Margen checkout" >&2; exit 2; }
cd "$root"
DEPOT=${DEPOT_BIN:-$(command -v depot || echo "$HOME/.depot/bin/depot")}
[ -x "$DEPOT" ] || { echo "$tool: Depot CLI not found (https://depot.dev/docs/cli/installation)" >&2; exit 2; }
project=${DEPOT_PROJECT:-$(python3 -c 'import json;print(json.load(open("depot.json"))["id"])' 2>/dev/null)}
[ -n "$project" ] || { echo "$tool: no Depot project; run 'depot init' here or export DEPOT_PROJECT" >&2; exit 2; }
cfg=${DEPOT_CONFIG:-$HOME/.config/depot/depot.yaml}
export DEPOT_TOKEN=${DEPOT_TOKEN:-$(awk '/^api_token:/{print $2}' "$cfg" 2>/dev/null)}
org=${DEPOT_ORG:-$(awk '/^org_id:/{print $2}' "$cfg" 2>/dev/null)}
[ -n "$DEPOT_TOKEN" ] && [ -n "$org" ] || { echo "$tool: not logged in to Depot; run 'depot login' (or export DEPOT_TOKEN and DEPOT_ORG)" >&2; exit 2; }

# depot_run DOCKERFILE [--target STAGE] [--build-arg NAME=VALUE]...
# One remote build; its exported files land in $out and the build log in $out/depot.log. Returns the build's exit status.
depot_run() {
  local dockerfile=$1; shift
  "$DEPOT" build --project "$project" -f "$dockerfile" \
    --secret id=DEPOT_TOKEN,env=DEPOT_TOKEN \
    --build-arg DEPOT_ORG="$org" --build-arg CACHEBUST="$(date +%s%N)" "$@" \
    --progress plain --output type=local,dest="$out" . > "$out/depot.log" 2>&1
}
