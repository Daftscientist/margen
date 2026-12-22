#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# D2 and D4: JavaScript and the dropped subsystems are gone from the tree, the build graph and the binaries.
# Usage: scripts/check-removed.sh [d2|d4|all]   (exit 0 when everything holds)
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
what="${1:-all}"
BUILD=build/htmlcss
SRC=webkit/Source
status=0
fail() { echo "FAIL: $*"; status=1; }

d4() {
  echo "== D4 dropped subsystems absent"
  for d in WebKit WebKitLegacy WebInspectorUI WebDriver WebGPU JavaScriptCore ThirdParty/ANGLE ThirdParty/pdfjs \
           WebCore/workers WebCore/worklets WebCore/inspector WebCore/crypto WebCore/bridge WebCore/domjit \
           WebCore/storage WebCore/testing WebCore/contentextensions WebCore/automation WebCore/plugins \
           WebCore/bindings/js WebCore/html/canvas; do
    [ -e "$SRC/$d" ] && fail "$SRC/$d still exists"
  done
  # fileapi: only Blob and File support (input type=file, blob URLs), no FileReader.
  ls "$SRC"/WebCore/fileapi/FileReader* >/dev/null 2>&1 && fail "fileapi/FileReader* still exists"
  # mathml: only the name tables the HTML parser needs.
  extra=$(find "$SRC/WebCore/mathml" -type f 2>/dev/null | grep -vE 'mathattrs\.in$|mathtags\.in$')
  [ -n "$extra" ] && fail "mathml has more than the name tables: $(echo "$extra" | head -3 | tr '\n' ' ')"
  # Modules: only highlight (decision: the CSS Custom Highlight classes are C++ only and kept).
  other=$(ls "$SRC/WebCore/Modules" 2>/dev/null | grep -v '^highlight$')
  [ -n "$other" ] && fail "Modules has surviving directories: $(echo "$other" | tr '\n' ' ')"
  # Build graph: no target or source of a dropped subsystem.
  if [ -f "$BUILD/build.ninja" ]; then
    hits=$(grep -oE 'Source/(WebKit|WebKitLegacy|WebInspectorUI|WebDriver|WebGPU|JavaScriptCore)/|ThirdParty/(ANGLE|pdfjs)/|WebCore/(workers|inspector|crypto|Modules/(WebGPU|webaudio|mediastream|indexeddb|fetch))/' "$BUILD/build.ninja" | sort -u | tr '\n' ' ')
    [ -n "$hits" ] && fail "build graph names dropped paths: $hits"
  else
    fail "no $BUILD/build.ninja"
  fi
  # Symbols of dropped subsystems in the binaries.
  for b in margen_features margen-view; do
    [ -x "$BUILD/bin/$b" ] || { fail "missing $BUILD/bin/$b"; continue; }
    n=$(nm -C "$BUILD/bin/$b" 2>/dev/null | grep -cE 'WebCore::(IDB|Notification|XMLHttpRequest|WebSocket|RTCPeerConnection|AudioContext|WebGL|MediaStream|ServiceWorker|FetchRequest|CryptoKey|WorkerGlobalScope|InspectorController)')
    [ "$n" -ne 0 ] && fail "$b has $n symbols of dropped WebCore subsystems"
  done
  [ "$status" -eq 0 ] && echo "D4 ok"
}

d2() {
  echo "== D2 no JavaScript"
  [ -e "$SRC/WebCore/bindings/js" ] && fail "bindings/js exists"
  if [ -f "$BUILD/build.ninja" ]; then
    grep -qE 'JavaScriptCore' "$BUILD/build.ninja" && fail "build graph mentions JavaScriptCore"
  fi
  for b in margen_features margen_render margen_reftest margen_snapshot margen_drive margen-view margen_smoke; do
    [ -x "$BUILD/bin/$b" ] || { fail "missing $BUILD/bin/$b"; continue; }
    n=$(nm -C "$BUILD/bin/$b" 2>/dev/null | grep -cE '(^|[^A-Za-z_])JSC::|JavaScriptCore')
    [ "$n" -ne 0 ] && fail "$b has $n JSC symbols"
  done
  for lib in "$BUILD"/lib/*.a; do
    [ -f "$lib" ] || continue
    n=$(nm -C "$lib" 2>/dev/null | grep -cE '(^|[^A-Za-z_])JSC::')
    [ "$n" -ne 0 ] && fail "$(basename "$lib") has $n JSC symbols"
  done
  # Scripts are inert (F17 in the feature suite).
  grep -q $'^F17\tPASS' build/features/results.tsv 2>/dev/null || fail "F17 (script inertness) is not passing"
  [ "$status" -eq 0 ] && echo "D2 ok"
}

case "$what" in d2) d2 ;; d4) d4 ;; *) d2; d4 ;; esac
[ "$status" -eq 0 ] && echo "REMOVED CHECK OK" || echo "REMOVED CHECK FAILED"
exit "$status"
