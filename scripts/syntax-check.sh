#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# Fast per-file syntax check of WebCore sources (M7 helper): compiles each given .cpp with -fsyntax-only using
# the flags of a real WebCore translation unit (no precompiled header, no ccache, no object file written).
# Usage: [BUILD_DIR=build/cut] scripts/syntax-check.sh webkit/Source/WebCore/dom/Node.cpp [more files...]
# Prints "OK file" or the compiler errors (first SYNTAX_LINES, default 40, per file; SYNTAX_FLAGS adds flags). Exit code 1 if any file fails.
# Needs a configured build tree (it reads the compile command from ninja) and the generated sources to exist.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
BUILD="${BUILD_DIR:-build/htmlcss}"   # BUILD_DIR selects the build tree
TARGET='Source/WebCore/CMakeFiles/WebCore.dir/__/__/WebCore/DerivedSources/unified-sources/UnifiedSource-dom-1.cpp.o'

template=$(ninja -C "$BUILD" -t commands "$TARGET" | tail -1)
[ -n "$template" ] || { echo "cannot read the compile command (is $BUILD configured?)"; exit 2; }
# Drop ccache, dependency output, the object file and the source; keep every flag and include path.
template=$(printf '%s' "$template" | sed -E 's#^/usr/bin/ccache ##; s# /usr/bin/ccache##; s# -MD -MT [^ ]+ -MF [^ ]+##; s# -o [^ ]+##; s# -c [^ ]+##')

# At most 3 checks run at once across all users of this machine (each needs about 1 GB).
acquire_slot() {
  while true; do
    for i in 1 2 3; do
      exec {slot_fd}>"/tmp/margen-syntax-slot-$i"
      if flock -n "$slot_fd"; then return 0; fi
      exec {slot_fd}>&-
    done
    sleep 2
  done
}

fail=0
for file in "$@"; do
  acquire_slot
  abs="$ROOT/$file"
  [ -f "$abs" ] || abs="$file"
  out=$(cd "$BUILD" && eval "$template -fno-color-diagnostics -fdiagnostics-color=never -fsyntax-only ${SYNTAX_FLAGS:-} -x c++ \"$abs\"" 2>&1)
  if [ $? -eq 0 ]; then
    echo "OK $file"
  else
    echo "FAIL $file"
    printf '%s\n' "$out" | grep -E "${SYNTAX_GREP:-error|fatal}" | sed -E "s#$ROOT/##g" | head -"${SYNTAX_LINES:-40}"
    fail=1
  fi
  exec {slot_fd}>&-
done
exit $fail
