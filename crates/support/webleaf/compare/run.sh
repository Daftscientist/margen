#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Runs the comparisons of docs/cut/leaf-components.md that need the system's C++ libraries:
#
#   1. Unicode conformance files through ICU and through ICU4X (Unicode 15.1 and 18.0.0 files).
#   2. Case mappings of every alphabetic character, ICU against ICU4X.
#   3. Every font under a directory (default /usr/share/fonts) through FreeType and through Fontations.
#
# Needs g++, pkg-config, the ICU and FreeType development packages (libicu-dev, libfreetype-dev), curl and a Rust
# toolchain. The Unicode files are downloaded once into $WORK (default: a temporary directory that is removed).
#
#   compare/run.sh [font directory]
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo="$(cd "$here/../../../.." && pwd)"
fonts="${1:-/usr/share/fonts}"
work="${WORK:-$(mktemp -d)}"
[ -n "${WORK:-}" ] || trap 'rm -rf "$work"' EXIT
mkdir -p "$work"

cxx() { g++ -O1 -std=c++17 "$here/$1.cpp" -o "$work/$1" $(pkg-config --cflags --libs "${@:2}"); }
cxx icu_conformance icu-uc icu-i18n
cxx icu_casemap icu-uc
cxx freetype_dump freetype2
( cd "$repo" && cargo build -q --release -p webleaf --examples )
target="$(cd "$repo" && cargo metadata --format-version 1 --no-deps | python3 -c 'import json,sys; print(json.load(sys.stdin)["target_directory"])')/release/examples"

echo "== 1. Unicode conformance files"
for version in 15.1.0 18.0.0; do
  dir="$work/ucd-$version"
  if [ ! -d "$dir" ]; then
    mkdir -p "$dir"
    for f in auxiliary/LineBreakTest auxiliary/GraphemeBreakTest auxiliary/WordBreakTest auxiliary/SentenceBreakTest NormalizationTest BidiCharacterTest; do
      curl -sfL -o "$dir/$(basename "$f").txt" "https://www.unicode.org/Public/$version/ucd/$f.txt"
    done
  fi
  echo "-- files of Unicode $version"
  "$work/icu_conformance" "$dir"
  "$target/ucd_report" "$dir"
done

echo "== 2. Case mappings, ICU against ICU4X"
"$work/icu_casemap" | sort > "$work/case-icu.txt"
grep -v '^S ' "$work/case-icu.txt" | cut -f1 | sort -u > "$work/case-codepoints.txt"
"$target/casemap_dump" < "$work/case-codepoints.txt" | sort > "$work/case-icu4x.txt"
echo "lines compared: $(wc -l < "$work/case-icu.txt"); lines that differ: $(diff "$work/case-icu.txt" "$work/case-icu4x.txt" | grep -c '^<' || true)"
echo "code points whose mapping differs (ICU4X has newer Unicode data):"
{ diff "$work/case-icu.txt" "$work/case-icu4x.txt" || true; } | { grep '^<' || true; } | cut -f1 | sed 's/^< //' | sort -u | tr '\n' ' '; echo

echo "== 3. Fonts under $fonts, FreeType against Fontations (unhinted, default position)"
fonts_seen=0; glyph_lines=0; differing=0
while IFS= read -r font; do
  "$work/freetype_dump" "$font" 0 > "$work/ft.txt" 2>/dev/null || continue
  "$target/font_dump" "$font" 0 > "$work/fo.txt" 2>/dev/null || { echo "Fontations cannot open $font"; continue; }
  fonts_seen=$((fonts_seen + 1))
  glyph_lines=$((glyph_lines + $(wc -l < "$work/ft.txt")))
  d=$(diff "$work/ft.txt" "$work/fo.txt" | grep -c '^<' || true)
  differing=$((differing + d))
  [ "$d" -eq 0 ] || echo "  $font: $d lines differ"
done < <(find "$fonts" -type f \( -name '*.ttf' -o -name '*.otf' \) | sort)
echo "fonts: $fonts_seen, lines compared: $glyph_lines, lines that differ: $differing"
