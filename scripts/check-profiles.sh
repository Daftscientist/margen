#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# D13 build profiles (docs/PHASE1-GOAL.md, PROJECT.md "Build profiles"): configure and build both profiles, run
# each profile's suite, check what `core` must not contain, and log library and binary sizes.
#   full  build/htmlcss       every target; suite = quick reftest tier + ratchet + all feature tests (check-quick.sh)
#   core  build/profile-core  margen_smoke, margen_snapshot, margen_features; suite = smoke, a snapshot of a sample
#                             page, and the core feature list (tests/golden/features-core.txt)
# Core must have no Skia GPU code (no Gr* or skgpu:: symbol in any core binary or archive), no image encoders and
# none of the interaction tools. Sizes (stripped binaries, archives as built) go to build/profiles/sizes.txt.
# Exits non-zero on any failure.  env: JOBS (default 3)
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
. scripts/env.sh >/dev/null
export JOBS="${JOBS:-3}"

FULL=build/htmlcss
CORE=build/profile-core
OUT=build/profiles
mkdir -p "$OUT"
failed=0
ok() { printf 'PASS  %s\n' "$*"; }
bad() { printf 'FAIL  %s\n' "$*"; failed=1; }
step() { # name, command...   (output to $OUT/<name>.log)
  local name="$1"; shift
  if "$@" >"$OUT/$name.log" 2>&1; then ok "$name"; else bad "$name (see $OUT/$name.log)"; return 1; fi
}

# ---- full ----------------------------------------------------------------------------------------------------------
echo "== full"
FULL_TARGETS=(margen_smoke margen_render margen_reftest margen_features margen_snapshot margen_drive margen_view)
step full-build scripts/build.sh "${FULL_TARGETS[@]}"
if [ -x "$FULL/bin/margen_smoke" ]; then
  step full-suite scripts/check-quick.sh
else
  bad "full-suite (no full build)"
fi

# ---- core ----------------------------------------------------------------------------------------------------------
echo "== core"
if ! grep -q "^MARGEN_PROFILE_CORE:BOOL=ON" "$CORE/CMakeCache.txt" 2>/dev/null; then
  step core-configure scripts/configure.sh --profile core
fi
CORE_TARGETS=(margen_smoke margen_snapshot margen_features)
step core-build env BUILD_DIR="$CORE" scripts/build.sh "${CORE_TARGETS[@]}"

core_suite() {
  set -e
  for t in "${CORE_TARGETS[@]}"; do [ -x "$CORE/bin/$t" ]; done
  "$CORE/bin/margen_smoke"
  local page; page="$(mktemp --suffix=.html)"
  cat > "$page" <<'HTML'
<!DOCTYPE html><title>t</title><style>#a{width:100px;height:40px;margin:7px;background:#369}</style>
<div id="a"><p>core profile snapshot</p></div>
HTML
  local snap; snap="$("$CORE/bin/margen_snapshot" --sections all "$page")"
  rm -f "$page"
  grep -q '"tag"' <<<"$snap" || grep -q 'div' <<<"$snap"
  scripts/run-features.sh --profile core
}
if [ -x "$CORE/bin/margen_features" ]; then
  step core-suite core_suite
else
  bad "core-suite (no core build)"
fi

# What core must not contain.
core_exclusions() {
  set -e
  local bins=() libs=() f n
  for f in "$CORE"/bin/margen_*; do bins+=("$f"); done
  mapfile -t libs < <(find "$CORE" -name '*.a' | sort)
  # 1. No Skia GPU symbols anywhere.
  n=0
  for f in "${bins[@]}" "${libs[@]}"; do
    # Count symbols whose own (demangled) name is Gr*/skgpu::, not ones that merely take a Gr type as a
    # parameter (SkSurface_Base::replaceBackendTexture(GrBackendTexture...), WebCore::NativeImage(GrDirectContext*),
    # the SkPngEncoder_none stubs, ...). Strip the address/type prefix (and archive member headers) first.
    c="$(nm -C --defined-only "$f" 2>/dev/null | sed -E 's/^[0-9a-f]+ [A-Za-z] //' | grep -cE '^(skgpu::|Gr[A-Z])' || true)"
    [ "$c" = 0 ] || { echo "$f: $c Gr*/skgpu symbols"; n=$((n + c)); }
  done
  echo "Gr*/skgpu defined symbols in core: $n"
  [ "$n" = 0 ]
  # 2. No image encoders (Skia encoder implementations, Margen's PNG writer).
  n="$(for f in "${bins[@]}" "${libs[@]}"; do nm -C --defined-only "$f" 2>/dev/null; done | grep -cE 'SkPngEncoderImpl|SkJpegEncoderImpl|SkWebpEncoderImpl|Margen::writePNG' || true)"
  echo "image encoder symbols in core: $n"
  [ "$n" = 0 ]
  # 3. No interaction tools.
  for t in margen_render margen_reftest margen_drive margen-view; do [ ! -e "$CORE/bin/$t" ]; done
  # 4. No interaction runtime objects.
  n="$(for f in "${bins[@]}"; do nm -C --defined-only "$f" 2>/dev/null; done | grep -cE 'Margen::(handleKeyboardEvent|setClipboardBridge|createPasteboardStrategy)|MargenView::' || true)"
  echo "interaction runtime symbols in core binaries: $n"
  [ "$n" = 0 ]
}
if [ -d "$CORE/bin" ]; then
  step core-exclusions core_exclusions
else
  bad "core-exclusions (no core build)"
fi

# ---- sizes ---------------------------------------------------------------------------------------------------------
sizes() {
  local strip_tool; strip_tool="$(command -v "$LLVM_BIN/llvm-strip" || command -v llvm-strip-20 || command -v strip)"
  local tmp; tmp="$(mktemp -d)"
  printf '# Margen profile sizes, bytes. Binaries are stripped copies; archives are as built.\n'
  printf '# generated %s\n' "$(date -u +%FT%TZ)"
  printf '%-28s %14s %14s %9s\n' item full core core/full
  row() { # label, fullfile, corefile
    local a b
    a=$( [ -e "$2" ] && stat -c %s "$2" || echo 0 )
    b=$( [ -e "$3" ] && stat -c %s "$3" || echo 0 )
    if [ "$a" -gt 0 ] && [ "$b" -gt 0 ]; then
      printf '%-28s %14d %14d %8d%%\n' "$1" "$a" "$b" $((b * 100 / a))
    else
      printf '%-28s %14d %14d %9s\n' "$1" "$a" "$b" "-"
    fi
  }
  for t in margen_smoke margen_snapshot margen_features margen_render margen_reftest margen_drive margen-view; do
    for p in full core; do
      src="$FULL/bin/$t"; [ "$p" = core ] && src="$CORE/bin/$t"
      [ -e "$src" ] && "$strip_tool" -o "$tmp/$p-$t" "$src" 2>/dev/null
    done
    row "$t (stripped)" "$tmp/full-$t" "$tmp/core-$t"
  done
  for lib in libWebCore.a libSkia.a libWTFGTK.a libPAL.a libbmalloc.a libxdgmime.a; do
    f="$(find "$FULL" -name "$lib" | head -1)"; c="$(find "$CORE" -name "$lib" | head -1)"
    row "$lib" "${f:-/nonexistent}" "${c:-/nonexistent}"
  done
  tot() { find "$1" -name '*.a' -print0 | xargs -0 stat -c %s 2>/dev/null | awk '{s+=$1} END{print s+0}'; }
  a=$(tot "$FULL"); b=$(tot "$CORE")
  printf '%-28s %14d %14d %8d%%\n' "all archives" "$a" "$b" $((a > 0 ? b * 100 / a : 0))
  rm -rf "$tmp"
}
if sizes >"$OUT/sizes.txt" 2>"$OUT/sizes.err"; then ok "sizes (build/profiles/sizes.txt)"; else bad "sizes (see $OUT/sizes.err)"; fi
cat "$OUT/sizes.txt"

echo
if [ "$failed" = 0 ]; then echo "PROFILES OK"; else echo "PROFILES FAILED"; fi
exit "$failed"
