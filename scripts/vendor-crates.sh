#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# Re-derive the vendored native sources of every Rust crate from the pinned WebKit tree.
# Needs a configured engine build (build/htmlcss) for generated headers and the compile flags.
# Usage: scripts/vendor-crates.sh [crate...]     (default: all)
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
REPO="$PWD"
BUILD="${BUILD_DIR:-build/htmlcss}"
N=scripts/native
# The flag files name the build tree as @REPO@/build/htmlcss; BUILD_DIR selects another configured tree (for example build/g1).
BUILDABS="$(cd "$BUILD" && pwd)"
flags() { sed "s|@REPO@/build/htmlcss|$BUILDABS|g; s|@REPO@|$REPO|g" "$N/$1.flags" > "build/.vendor-$1.flags"; echo "build/.vendor-$1.flags"; }
all=(margen-wtf cssparse htmlparse domtree markdom svgdom)
crates=("${@:-${all[@]}}")
for c in "${crates[@]}"; do
  rm -rf "crates/$c/native"
  case "$c" in
    margen-wtf)
      python3 scripts/extract-native.py --repo . --build "$BUILD" --flags "$(flags margen-wtf)" --dest crates/margen-wtf \
        --map "$REPO/$N/config/cmakeconfig.h=config/cmakeconfig.h" \
        --extra-glob 'Source/WTF/wtf/**/*.h' --extra-glob 'Source/WTF/wtf/**/*.inc' @"$N/margen-wtf.sources" ;;
    cssparse)
      python3 scripts/extract-native.py --repo . --build "$BUILD" --flags "$(flags cssparse)" --dest crates/cssparse \
        --exclude '(/Source/(WTF|bmalloc)/|/(WTF|bmalloc)/(Headers|PrivateHeaders)/|cmakeconfig)' \
        --extra Source/WebCore/css/parser/CSSTokenizer.h @"$N/cssparse.sources" ;;
    htmlparse)
      python3 scripts/extract-native.py --repo . --build "$BUILD" --flags "$(flags htmlparse)" --dest crates/htmlparse \
        --exclude '(/Source/(WTF|bmalloc)/|/(WTF|bmalloc)/(Headers|PrivateHeaders)/|cmakeconfig)' \
        --extra Source/WebCore/html/parser/HTMLTokenizer.h @"$N/htmlparse.sources" ;;
    # The three DOM crates reach WTF, the css model and the name tables (and, for markdom, the DOM tree) through the native roots of the crates
    # below them (cargo `links` metadata), so each vendors only what those crates do not.
    domtree)
      python3 scripts/extract-native.py --repo . --build "$BUILD" --flags "$(flags domtree)" --dest crates/domtree \
        --skip-vendored crates/margen-wtf --skip-vendored crates/cssparse \
        --exclude '(/Source/(WTF|bmalloc)/|/(WTF|bmalloc)/(Headers|PrivateHeaders)/|cmakeconfig)' \
        --extra "$BUILDABS/WebCore/PrivateHeaders/WebCore/ElementIteratorAssertions.h" @"$N/domtree.sources" ;;   # included only when assertions are on (ISOLATION_PROFILE=debug): the release flags never see it; given by its forwarding path so the crate also gets the WebCore/ spelling
    markdom)
      python3 scripts/extract-native.py --repo . --build "$BUILD" --flags "$(flags markdom)" --dest crates/markdom \
        --skip-vendored crates/margen-wtf --skip-vendored crates/cssparse --skip-vendored crates/htmlparse --skip-vendored crates/domtree \
        --exclude '(/Source/(WTF|bmalloc)/|/(WTF|bmalloc)/(Headers|PrivateHeaders)/|cmakeconfig)' @"$N/markdom.sources" ;;
    svgdom)
      python3 scripts/extract-native.py --repo . --build "$BUILD" --flags "$(flags svgdom)" --dest crates/svgdom \
        --skip-vendored crates/margen-wtf --skip-vendored crates/cssparse --skip-vendored crates/domtree \
        --exclude '(/Source/(WTF|bmalloc)/|/(WTF|bmalloc)/(Headers|PrivateHeaders)/|cmakeconfig)' @"$N/svgdom.sources" ;;
    *) echo "unknown crate $c" >&2; exit 1 ;;
  esac
done
