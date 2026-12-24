#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
#
# Runs every program of the documentation site against the real engine on a Depot builder and compares the results with
# the recorded ones: docs/site/programs/remote.sh [--record]
#
# --record keeps the new results (then look at what changed, and commit it). Setup as for scripts/margen-build. Prints
# one line per step; logs and results are in build/.margen-docs. The exit status is 0 only if every step passed.
set -uo pipefail
tool=margen-docs
# shellcheck source=../../../scripts/depot-env.sh
source "$(dirname "${BASH_SOURCE[0]}")/../../../scripts/depot-env.sh"
mkdir -p build && exec 9>build/.margen-docs.lock && flock 9
out="$root/build/.margen-docs"; rm -rf "$out"; mkdir -p "$out"
depot_run docs/site/programs/Dockerfile || true
if [ ! -f "$out/summary.txt" ]; then
  echo "The remote build did not finish. End of its log:"; tail -20 "$out/depot.log"; exit 1
fi
cat "$out/summary.txt"
if [ "${1:-}" = --record ]; then
  python3 docs/site/programs/check.py --record "$out/recorded" && grep -q "^programs=OK" "$out/summary.txt"
  exit $?
fi
status=0
for step in build programs recorded; do
  if ! grep -q "^$step=OK" "$out/summary.txt"; then
    status=1; echo "--- $step failed (end of $step.log)"; tail -40 "$out/$step.log"
  fi
done
exit $status
