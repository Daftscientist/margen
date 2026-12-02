#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# List the native dependencies of linked artifacts (G5 isolation evidence).
# Usage: scripts/g5-list-deps.sh [--crate NAME] ARTIFACT...
# For each artifact: size, sha256, dynamic libraries (ldd), defined WebCore
# classes, undefined C++ symbols grouped by namespace/class. With --crate, also
# the crate's Cargo `links` key, path dependencies and build-script link lines,
# so a hidden libWebCore/webkit/engine build-dir dependency is visible.
# Exit 2 on a missing/empty artifact; never prints an empty report as success.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
crate=""
if [ "${1:-}" = "--crate" ]; then crate="$2"; shift 2; fi
if [ "$#" -eq 0 ]; then echo "usage: $0 [--crate NAME] ARTIFACT..." >&2; exit 2; fi

if [ -n "$crate" ]; then
  dir="$ROOT/crates/$crate"
  [ -f "$dir/Cargo.toml" ] || { echo "ERROR: no crate $crate" >&2; exit 2; }
  echo "== crate $crate"
  echo "links: $(sed -n 's/^links *= *"\(.*\)"/\1/p' "$dir/Cargo.toml")"
  echo "path dependencies: $(grep -oE 'path *= *"\.\./[^"]+"' "$dir/Cargo.toml" | sed 's/.*\.\.\///; s/"//' | sort -u | tr '\n' ' ')"
  if [ -f "$dir/build.rs" ]; then
    echo "build-script link/search lines:"
    grep -nE 'rustc-link-(lib|search)|webkit|build/g1|libWebCore|Skia' "$dir/build.rs" | sed 's/^/  /' || echo "  (none)"
  fi
fi

for artifact in "$@"; do
  if [ ! -s "$artifact" ]; then echo "ERROR: missing or empty artifact: $artifact" >&2; exit 2; fi
  echo "== $artifact"
  echo "size: $(stat -c %s "$artifact") bytes; sha256: $(sha256sum "$artifact" | cut -d' ' -f1)"
  echo "dynamic libraries:"
  { ldd "$artifact" 2>/dev/null || true; } | awk '{print "  " $1 " " $3}' | grep -vE 'linux-vdso|ld-linux' || echo "  (static)"
  echo "defined WebCore classes: $({ nm -C --defined-only "$artifact" 2>/dev/null | grep -oE 'WebCore::[A-Za-z_]+' || true; } | sort -u | wc -l)"
  echo "undefined C++ symbols by owner:"
  { nm -C --undefined-only "$artifact" 2>/dev/null || true; } | awk '{ $1=""; print }' \
    | grep -oE '(WebCore|WTF|PAL|Sk[A-Za-z]*|hb_[a-z]+|FT_[A-Za-z]+)(::[A-Za-z_]+)?' | sort | uniq -c | sort -rn | sed 's/^/  /' || true
done
