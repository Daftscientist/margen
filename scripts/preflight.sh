#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# Verifies the machine can build and test the whole-engine reference build (the CMake build from Phase 1).
# Exit 0 only when every REQUIRED check passes.
# Usage: scripts/preflight.sh
set -u
fail=0
ok()   { printf '  PASS  %s\n' "$1"; }
bad()  { printf '  FAIL  %s\n' "$1"; fail=1; }
warn() { printf '  WARN  %s\n' "$1"; }

echo "== machine"
echo "  host: $(hostname)   cores: $(nproc)"
mem_total_gb=$(awk '/MemTotal/{printf "%.1f", $2/1048576}' /proc/meminfo)
mem_avail_gb=$(awk '/MemAvailable/{printf "%.1f", $2/1048576}' /proc/meminfo)
swap_free_gb=$(awk '/SwapFree/{printf "%.1f", $2/1048576}' /proc/meminfo)
echo "  RAM total ${mem_total_gb} GB, available ${mem_avail_gb} GB, free swap ${swap_free_gb} GB"
awk -v a="$mem_avail_gb" -v s="$swap_free_gb" 'BEGIN{exit !(a+s >= 6)}' && ok "RAM + free swap >= 6 GB" || bad "RAM + free swap < 6 GB (add swap or free memory)"
root="$(cd "$(dirname "$0")/.." && pwd)"
free_gb=$(df -BG --output=avail "$root" | tail -1 | tr -dc '0-9')
echo "  free disk at $root: ${free_gb} GB"
[ "${free_gb:-0}" -ge 3 ] && ok "free disk >= 3 GB (stop-and-report threshold)" || bad "free disk < 3 GB"

echo "== tools"
need() { command -v "$1" >/dev/null 2>&1 && ok "$1: $("$1" --version 2>&1 | head -1)" || bad "$1 missing"; }
for t in cmake ninja ruby gperf python3 perl git jq curl xz pkg-config; do need "$t"; done
if command -v clang-20 >/dev/null 2>&1; then ok "clang-20: $(clang-20 --version | head -1)"
elif command -v clang >/dev/null 2>&1; then ok "clang: $(clang --version | head -1)"
else bad "clang missing"; fi
for l in /usr/lib/llvm-20/bin/ld.lld /usr/bin/ld.lld; do [ -x "$l" ] && { ok "lld: $l"; found_lld=1; break; }; done
[ "${found_lld:-0}" = 1 ] || bad "lld missing"
command -v ccache >/dev/null 2>&1 && ok "ccache present" || warn "ccache missing (builds will be slower)"

echo "== libraries (pkg-config)"
for p in harfbuzz freetype2 fontconfig icu-uc libpng libjpeg libwebp libxml-2.0 glib-2.0 sqlite3 libwoff2dec libbrotlidec lcms2 sdl2; do
  v=$(pkg-config --modversion "$p" 2>/dev/null) && ok "$p $v" || bad "$p missing"
done

echo "== system fonts (reftest golden lists depend on them)"
# The golden pass lists were recorded with this font set (Ubuntu 24.04 packages): fonts-dejavu-core fonts-dejavu-mono
# fonts-jetbrains-mono fonts-liberation fonts-liberation-sans-narrow fonts-noto-cjk fonts-noto-color-emoji fonts-noto-core
# fonts-noto-mono fonts-ubuntu fonts-ubuntu-console fonts-urw-base35. Fallback fonts (counter-style symbols, CJK, emoji)
# change rendering, so a machine without them fails tests that pass elsewhere.
for fam in "Noto Serif" "Noto Sans" "Noto Sans Mono" "Noto Sans CJK JP" "Noto Color Emoji" "Liberation Serif" "Liberation Sans" "DejaVu Sans" "Nimbus Roman" "Ubuntu" "JetBrains Mono"; do
  fc-list ":family=$fam" family | grep -q . && ok "font: $fam" || bad "font missing: $fam (install the packages listed in scripts/preflight.sh)"
done
# Ubuntu desktop fontconfig rules (package language-selector-common) change script-specific font preferences;
# the golden lists were recorded with them (Georgian, Kannada and Armenian counter-style tests depend on them).
[ -e /etc/fonts/conf.d/56-language-selector-prefer.conf ] && ok "fontconfig: language-selector rules" || bad "fontconfig: language-selector rules missing (apt install language-selector-common)"
echo "== project"
[ -d "$root/webkit/Source/WebCore" ] && ok "webkit/ source tree present" || bad "webkit/ source tree missing"
[ -f "$root/upstream/webkitgtk-2.54.3.tar.xz" ] && ok "pristine tarball present" || warn "pristine tarball missing"
(cd "$root/upstream" 2>/dev/null && [ "$(sha256sum webkitgtk-2.54.3.tar.xz 2>/dev/null | cut -d' ' -f1)" = "2779c1b46f88762e8400650271ba14452dc4e30b37059981552d8b562b7d0862" ]) \
  && ok "tarball sha256 matches published value" || warn "tarball sha256 not confirmed"

echo
[ "$fail" = 0 ] && echo "PREFLIGHT OK" || echo "PREFLIGHT FAILED"
exit "$fail"
