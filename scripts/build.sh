#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# Build targets in the whole-engine reference build tree under a memory cap, so a build cannot exhaust the machine.
# Usage: scripts/build.sh [target...]        env: BUILD_DIR, JOBS, MEM_HIGH, MEM_MAX
# Logs memory samples to $BUILD_DIR/mem.log every 30 s (evidence for peak-memory reporting).
set -euo pipefail
# One build at a time in a build tree (several people or tools may ask for builds): take a lock, wait if needed.
. "$(dirname "${BASH_SOURCE[0]}")/env.sh"
BUILD_DIR="${BUILD_DIR:-$PROJECT_ROOT/build/htmlcss}"
mkdir -p "$BUILD_DIR"
exec 9>"$BUILD_DIR/.margen-build.lock"
flock 9
# About 3 GB per compile job (some WebCore unified sources peak near 2.5 GB). MemoryHigh defaults to the hard cap:
# a soft limit below it, with no swap, throttles the compilers indefinitely (a silent hang) instead of failing.
if [ -z "${MEM_MAX:-}" ]; then
  # Fewer jobs rather than a cap the machine cannot honour: keep ~3 GB per job within available memory.
  avail_gb=$(awk '/MemAvailable/{printf "%d", $2 / 1048576}' /proc/meminfo)
  fit=$(( (avail_gb - 2) / 3 )); [ "$fit" -lt 1 ] && fit=1
  [ "$JOBS" -gt "$fit" ] && JOBS=$fit
  MEM_MAX="$(( JOBS * 3 ))G"
fi
MEM_HIGH="${MEM_HIGH:-$MEM_MAX}"

grep -q "^MARGEN:BOOL=ON" "$BUILD_DIR/CMakeCache.txt" 2>/dev/null || "$PROJECT_ROOT/scripts/configure.sh"
mkdir -p "$BUILD_DIR"

( while sleep 30; do
    echo "$(date +%T) $(free -m | awk '/Mem:/{printf "avail=%s ",$7} /Swap:/{printf "swapused=%s",$3}') load=$(cut -d' ' -f1 /proc/loadavg)"
  done >> "$BUILD_DIR/mem.log" ) &
MON=$!
trap 'kill $MON 2>/dev/null || true' EXIT

CAP=()
if command -v systemd-run >/dev/null 2>&1 && systemd-run --user --scope -q true 2>/dev/null; then
  CAP=(systemd-run --user --scope -q -p "MemoryHigh=$MEM_HIGH" -p "MemoryMax=$MEM_MAX")
fi

start=$(date +%s)
"${CAP[@]}" nice -n 10 choom -n 500 -- ninja -C "$BUILD_DIR" -j "$JOBS" "$@"
echo "build finished in $(( $(date +%s) - start ))s"
