#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# G5 gate: render tree and box layout separated from the page runtime, paint
# backends, composition and (for the render tree) layout algorithms.
# Usage: [BUILD_DIR=build/g1] scripts/g5-gate.sh [--report-only]
# BUILD_DIR must be the caller's own complete parity build. Reports and the
# private symbol graph live under build/closure/g5/ (never G1/G2 caches).
# --report-only returns success for measured unfinished cuts, but still fails on
# malformed, stale or empty inputs and on incomplete reports (exit 2).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
REPORT=()
case "${1:-}" in
  --report-only) REPORT=(--report-only) ;;
  "") ;;
  *) echo "usage: $0 [--report-only]" >&2; exit 2 ;;
esac
BUILD="${BUILD_DIR:-build/g1}"
OUT=build/closure/g5
mkdir -p "$OUT"
# One gate run per worktree at a time: the graph cache and reports are shared.
exec 9>"$OUT/.lock"
flock 9

# Fail-closed tooling checks first: empty/forbidden roots, initializer edges,
# seam cap, stale graph, mixed unified inputs, upper files in manifests.
python3 scripts/g5-native-includes.py --self-test
python3 scripts/g5-audit-isolation.py --self-test

# Native crates (N1/N2) are audited from their current artifacts before the
# link gate reads those audits. Absent crates leave strict mode RED.
for crate in rendertree boxlayout; do
  if [ -d "crates/$crate" ]; then
    python3 scripts/g5-audit-isolation.py "$crate"
  fi
done

python3 scripts/g5-native-includes.py --build "$BUILD" --link-gate "${REPORT[@]}"
