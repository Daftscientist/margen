#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

# Render every fuzz regression reproducer under a per-file time limit and fail on
# any crash or timeout. Reproducers live in tests/fuzz/regressions/:
#   *.html  rendered as a full HTML document (margen_fuzz_html inputs)
#   *.css   rendered as the <style> text of the fixed page margen_fuzz_css builds
# Usage: scripts/check-fuzz-regressions.sh [LIMIT_SECONDS=30]
#   env: BUILD_DIR  tree holding bin/margen_render (default build/htmlcss)
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
LIMIT="${1:-30}"
BUILD_DIR="${BUILD_DIR:-build/htmlcss}"
case "$BUILD_DIR" in /*) BIN="${BUILD_DIR%/}/bin" ;; *) BIN="$ROOT/${BUILD_DIR%/}/bin" ;; esac
RENDER="$BIN/margen_render"
REGRESS="$ROOT/tests/fuzz/regressions"

# The fixed page margen_fuzz_css injects fuzzed CSS into (see Source/Margen/fuzz_html.cpp).
CSS_PAGE_HEAD="<!DOCTYPE html><html><head><style>"
CSS_PAGE_TAIL="</style></head><body class=a id=b><div class='a b' style='width:100px;height:80px'><p>text <b>bold</b> <i>it</i> <a href=#>link</a></p><ul><li>one<li>two</ul><table><tr><td>c1<td>c2</table><input type=text value=v><button>b</button><select><option>o</select><img alt=x width=10 height=10><span>s</span><svg width=20 height=20><rect width=10 height=10 /></svg></div><section><h1>h</h1><article><p>q</p></article></section></body></html>"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
fail=0
count=0
for f in "$REGRESS"/*.html "$REGRESS"/*.css; do
    [ -e "$f" ] || continue
    count=$((count + 1))
    src="$f"
    if [[ "$f" == *.css ]]; then
        src="$tmp/$(basename "$f").html"
        { printf '%s' "$CSS_PAGE_HEAD"; cat "$f"; printf '%s' "$CSS_PAGE_TAIL"; } > "$src"
    fi
    out="$tmp/$(basename "$f").png"
    timeout "$LIMIT" "$RENDER" --size 320x240 "$src" "$out" >/dev/null 2>&1
    rc=$?
    if [ "$rc" -eq 124 ]; then
        echo "TIMEOUT (${LIMIT}s): $f" >&2
        fail=1
    elif [ "$rc" -ge 128 ]; then
        echo "CRASH (signal, rc=$rc): $f" >&2
        fail=1
    else
        echo "ok: $f"
    fi
done
echo "check-fuzz-regressions: $count reproducer(s) rendered without crash or timeout"
exit $fail
