#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# G3 isolation acceptance (design 5.3, package Z2): crates/domtree, crates/markdom and crates/svgdom build and pass their tests from a copy with no
# webkit/ tree and no engine build, and each linked test binary contains none of the engine subsystems it must not reach.
# The domtree crate is also built and tested in the debug profile: assertions are on there (no NDEBUG, so WTF's ASSERT and LayoutDisallowedScope's
# state exist), which runs the assertion-enabled text-control path (HTMLTextFormControlElement::setInnerTextValue) with no object of rendering/ linked.
# Usage: scripts/g3-isolation.sh [domtree|markdom|svgdom ...]   (default: all three)
# Each crate is copied with every crate below it, since include roots are transitive: domtree reads htmlparse's headers, and svgdom reads markdom's
# (the SVG headers the tree builders share live in markdom). Header-only dependencies link nothing, so the forbidden sets are unchanged.
set -uo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
UPPER='Render[A-Za-z]*|LegacyRender[A-Za-z]*|Style::(Resolver|Scope|TreeResolver|Builder|BuilderState|ComputedStyle|Update)|LocalFrameView[A-Za-z]*|Page|LocalFrame|FrameLoader|AXObjectCache|DocumentTimeline|WebAnimation'
status=0
iso() { # crate, forbidden regex, dependency crates...
  local out; out=$(scripts/check-isolation.sh "$@" 2>&1) || status=1
  echo "$out" | grep -E "^ISOLATION|^[a-z0-9_]+-[0-9a-f]+: [0-9]+ bytes|^error|undefined|FAILED" || true
}
want=("$@"); [ ${#want[@]} -gt 0 ] || want=(domtree markdom svgdom)
for c in "${want[@]}"; do
  case "$c" in
    domtree)
      iso domtree "WebCore::(${UPPER}|SVG[A-Za-z]*Element|HTMLTreeBuilder|HTMLDocumentParser)|Skia|SkCanvas" margen-wtf margen-build cssparse htmlparse
      ISOLATION_PROFILE=debug iso domtree "WebCore::(${UPPER}|SVG[A-Za-z]*Element|HTMLTreeBuilder|HTMLDocumentParser)|Skia|SkCanvas" margen-wtf margen-build cssparse htmlparse ;;
    markdom)
      iso markdom "WebCore::(${UPPER}|SVG[A-Za-z]*Element)|Skia|SkCanvas" margen-wtf margen-build cssparse htmlparse domtree ;;
    svgdom)
      iso svgdom "WebCore::(${UPPER}|FE[A-Za-z]*Applier|GraphicsContext[A-Za-z]*|ImageBuffer[A-Za-z]*|PathSkia)|Skia|SkCanvas" margen-wtf margen-build cssparse htmlparse domtree markdom ;;
    *) echo "unknown crate $c" >&2; exit 2 ;;
  esac
done
exit "$status"
