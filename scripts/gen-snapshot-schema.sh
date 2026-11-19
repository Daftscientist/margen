#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# Regenerate the C++ header for the snapshot schema. The generated header is committed so builds do not
# need flatc; `scripts/gen-snapshot-schema.sh --check` fails when it is out of date (used by check-phase1).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DIR="$ROOT/webkit/Source/Margen/snapshot"
command -v flatc >/dev/null || { echo "flatc not installed (apt install flatbuffers-compiler)"; exit 1; }

out="$DIR"
[ "${1:-}" = "--check" ] && out="$(mktemp -d)"
flatc --cpp --scoped-enums -o "$out" "$DIR/snapshot.fbs"
if [ "${1:-}" = "--check" ]; then
  if diff -q "$out/snapshot_generated.h" "$DIR/snapshot_generated.h" >/dev/null; then
    echo "snapshot_generated.h is up to date"
  else
    echo "snapshot_generated.h is out of date: run scripts/gen-snapshot-schema.sh"
    exit 1
  fi
fi
