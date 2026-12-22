#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# The assertion state of LayoutDisallowedScope lives in the lower header dom/LayoutDisallowedScopeValues.h: an
# assertion-enabled (ASan) consumer of that header alone must link and run without any object of rendering/ (G3 Z, PR #56
# review M3). Release builds compile the scope to a no-op, so the include and seam gates cannot see this.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
. "$ROOT/scripts/env.sh"
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
"$CXX" -std=c++2b -fsanitize=address,undefined -I"$ROOT/webkit/Source/WebCore/dom" \
  "$ROOT/tests/standalone/layout_disallowed_scope_probe.cpp" -o "$OUT/probe"
"$OUT/probe"
