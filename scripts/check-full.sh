#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Full tier: build, every selected reftest checked against the golden, then the feature tests.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

echo "== build"
JOBS="${JOBS:-3}" scripts/build.sh margen_smoke margen_render margen_reftest margen_features margen_snapshot 2>&1 | tail -2

echo "== full reftests"
RUN="build/reftests/runs/full-check-full"
rm -rf "$RUN"
scripts/run-reftests.sh --tier full --workers 2 --name check-full | grep -E "^run |canary|blank-versus"

echo "== ratchet"
python3 -I scripts/ratchet.py check tests/golden/reftest-pass.txt "$RUN/pass.txt"

if [ -x scripts/run-features.sh ]; then
  echo "== feature tests"
  scripts/run-features.sh
fi
echo "FULL TIER OK"
