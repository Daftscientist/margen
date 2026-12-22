#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# G3 link and include gate (docs/cut/G3-design.md section 5): domtree, markdom and svgdom (O2) against the
# forbidden set G3-F, with the lower crates (cssparse: the css model, the name tables and the parser; resload; for svgdom also domtree) as a boundary that is
# not traversed. The boundary and the forbidden layers are decided by the unit that defines a symbol (docs/cut/G3-design.md "Z2: closing, part 2"), not by the
# symbol's name or its class's header.
# --report-only measures without claiming the gate passes.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
REPORT=0
case "${1:-}" in
  --report-only) REPORT=1 ;;
  "") ;;
  *) echo "usage: $0 [--report-only]" >&2; exit 2 ;;
esac
export BUILD_DIR="${BUILD_DIR:-build/cut}"
BUILD="$BUILD_DIR"
CORE=webkit/Source/WebCore
OUT=build/closure
mkdir -p "$OUT"
# A private cache: never reuse G1's or G2's graph, or one from another parity tree.
rm -f "$OUT/g3-graph.pkl"

# Symbol prefixes that belong to a class: metadata, thunks and templates instantiated over it.
P='^(?:non-virtual thunk to |virtual thunk to |vtable for |typeinfo (?:name )?for |guard variable for |VTT for |construction vtable for )?(?:WTF::[A-Za-z]+<)?'
names() { paste -sd'|' -; }
# Classes and structs defined (not just forward-declared) in the given directories.
class_names() { grep -rhE '^(class|struct) ([A-Z_]+_EXPORT )?[A-Z][A-Za-z0-9_]*( final)?( *[:{].*)?$' "$@" --include='*.h' | sed -E 's/^(class|struct) ([A-Z_]+_EXPORT )?([A-Za-z0-9_]+).*/\3/' | sort -u; }

# --- G3-F, the forbidden set (design section 0) ---
CLASSES=$(grep -m1 "^CLASSES=" scripts/g1-gate.sh | sed "s/^CLASSES='//; s/'$//")
PAGE="WebCore::($CLASSES)::|(?:vtable for|typeinfo (?:name )?for|VTT for) WebCore::($CLASSES)(?:\$|[ <])"
LOADRT='FrameLoader|DocumentLoader|CachedResourceLoader|ResourceLoader|SubresourceLoader|LoaderStrategy|PlatformStrategies|LocalFrame'
LOAD_RUNTIME="WebCore::($LOADRT)::|(?:vtable for|typeinfo (?:name )?for|VTT for) WebCore::($LOADRT)(?:\$|[ <])"
# Style: all of WebCore::Style:: (its value and calc types are boundary, below) plus the style-level parts of css/.
# Selector matching (SelectorChecker, SelectorFilter) is dom by decision O4 (dom/selectors/), so it is not banned by
# name; the closure still traverses it, so its own style, render and paint reads are counted as seams where they occur.
# Style and paint are matched on the symbol's owner (anchored), not on argument types: Element's virtuals that take a
# Style::ComputedStyle or a GraphicsContext are dom symbols.
STYLE_RX="(${P}WebCore::Style::)|(${P}WebCore::(?:CSSFontSelector|CSSFontFace|CSSFontFaceSet|CSSFontFaceSource|CSSSegmentedFontFace|CSSSegmentedFontFaceCache|FontFaceSet|FontFace|CSSCounterStyleRegistry|MediaQueryMatcher|MediaQueryEvaluator)(?:::|\$|[ <>,(]))"
# Accessibility by class list (not by the AX name prefix: LocalizedStrings' AX* functions are not accessibility).
AX_RX="${P}WebCore::($(class_names $CORE/accessibility | names))(?:::|\$|[ <>,])"
# Paint: the G3-F paint classes plus the paint namespaces of the G6 design (its skia-rx and gpu-rx regexes):
# Skia and its GPU backend (every skia* namespace, as G6's skia-rx), the WebCore Skia/GL/compositing classes,
# FontCascade::drawGlyphs (G6 skia-rx), and every DisplayList:: symbol. DisplayList is a
# namespace, so it is matched as an owner prefix with no class-name delimiter (DisplayList::RecorderImpl::...).
PAINT_CLASSES='FontCascade::drawGlyphs|GraphicsContext[A-Za-z]*|GraphicsLayer[A-Za-z]*|ImageBuffer[A-Za-z]*|TextureMapper[A-Za-z]*|BitmapTexture[A-Za-z]*|PathSkia|Skia[A-Za-z]*|PlatformDisplay[A-Za-z]*|GLContext[A-Za-z]*|GLFence|GLDisplay|Coordinated[A-Za-z]*|DMABuf[A-Za-z]*'
PAINT_RX="(${P}WebCore::(?:$PAINT_CLASSES)(?:::|\$|[ <>,(]))|(${P}WebCore::DisplayList::)|(${P}(?:sk_sp<|Sk[A-Z]|SkSL::|skia|skgpu::|sktext::|skcms|skif::|Gr[A-Z]))"
PARSERS_RX="${P}WebCore::(?:HTMLDocumentParser[A-Za-z]*|HTMLTreeBuilder|HTMLConstructionSite[A-Za-z]*|HTMLParserScheduler|HTMLPreloadScanner|HTMLElementStack|XMLDocumentParser|XMLErrors|TextDocumentParser|ImageDocumentParser|createFragmentForInnerOuterHTML|createFragmentForMarkup|createContextualFragment)(?:::|\$|[ <>,(])"
RENDER_DIRS=$(find $CORE/rendering -type d | sed "s#^webkit/Source/##" | awk -F/ 'NF<=3' | paste -sd, -)
RENDER_DIRS="$RENDER_DIRS,WebCore/layout,WebCore/page/scrolling"
ANIM_DIRS='WebCore/animation'
SVG_DIRS='WebCore/svg'

# --- boundary (STOP): the lower crates ---
# By provenance (symbol-closure.py --stop-units): a symbol is a lower crate's when the translation unit that defines it is listed in that crate's source manifest
# (crates/<crate>/native/sources.txt; margen-wtf's WebCore and PAL units, per-thread data, timers and text codecs, are boundary for every layer). cssparse is the css model, the webnames crate (QualifiedName, NodeName, TagName, Namespace,
# the generated *Names tables) and the parser; its generated gperf tables (CSSPropertyNames, CSSValueKeywords, ColorData) and the SelectorPseudo maps are units of it, so no
# symbol-name pattern lists them. domtree is the boundary of svgdom (O2: measured above domtree), so its generated EventNames is its unit like any other.
# Inline functions and template instances belong to the code that uses them and are decided by the symbol's own class instead (not by name patterns for lower crates).
# Resload is a crate now (crates/support/resload): its manifest is the boundary, replacing the old list docs/cut/G3-resload-boundary.txt (retired). RESLOAD, the
# class-name list of the G1 gate, stays as well (it also names resource-loading runtime classes that are resload seams by decision O2).
RESLOAD=$(grep -m1 "^STOP=" scripts/g1-gate.sh | sed "s/^STOP='//; s/'$//")
STOP="$RESLOAD"
LOWER_CSSPARSE=(--stop-units crates/internal/margen-wtf/native/sources.txt --stop-units crates/cssparse/native/sources.txt --stop-units crates/support/resload/native/sources.txt)
LOWER_DOMTREE=("${LOWER_CSSPARSE[@]}" --stop-units crates/domtree/native/sources.txt)
# Definition above the component's layer (H1): a symbol whose own definition is in an object of one of these source directories is forbidden whatever its class is, so
# a member of a dom class that the engine defines above dom (Document::window in page/, FormSubmissionAttributes::parseAction in loader/) is a seam, where the class's header
# used to file it under dom. A lower crate's units in these directories (resload in loader/, the css model in css/) are the boundary first, never a seam.
UPPER_OBJECT_DIRS='page,style,stylecompose,rendering,layout,animation,accessibility,editing,loader,paint,history'

FORBID_COMMON="($PAGE)|($LOAD_RUNTIME)|($STYLE_RX)|($AX_RX)|($PAINT_RX)"
DOMTREE_ROOTS=(
  '^WebCore::Document::create\('
  '^WebCore::Document::createElement\('
  '^WebCore::Document::createTextNode\('
  '^WebCore::ContainerNode::appendChild\('
  '^WebCore::ContainerNode::insertBefore\('
  '^WebCore::ContainerNode::removeChild\('
  '^WebCore::ContainerNode::replaceChild\('
  '^WebCore::Element::setAttribute\('
  '^WebCore::Element::removeAttribute\('
  '^WebCore::Node::cloneNode\('
  '^WebCore::Node::setTextContent\('
  '^WebCore::Node::textContent\('
  '^WebCore::ContainerNode::querySelector\('
  '^WebCore::Node::removedLastRef\('
  '^WebCore::Document::~Document\('
)
MARKDOM_ROOTS=(
  '^WebCore::HTMLDocumentParser::create\('
  '^WebCore::HTMLDocumentParser::insert\('
  '^WebCore::HTMLDocumentParser::append\('
  '^WebCore::XMLDocumentParser::XMLDocumentParser\('
  '^WebCore::Element::setInnerHTML\('
  '^WebCore::serializeFragment\('
)
SVGDOM_ROOTS=(
  '^WebCore::SVGElementFactory::createElement\('
  '^WebCore::SVGElement::attributeChanged\('
)
# svgdom (O2) is measured above domtree: the units of the domtree manifest are its boundary too (LOWER_DOMTREE), so its seams are SVG's own.

run() { # name, forbid regex, forbid dirs, object dirs, allow regex, roots...   (the lower-crate manifests are in LOWER_UNITS)
  local name=$1 forbid=$2 dirs=$3 objdirs=$4 allow=$5; shift 5
  python3 scripts/symbol-closure.py --build "$BUILD" --src webkit --cache "$OUT/g3-graph.pkl" --seams "$forbid" --forbid-dirs "$dirs" \
    --stop "$STOP" "${LOWER_UNITS[@]}" --forbid-object-dirs "$objdirs" ${allow:+--allow "$allow"} ${G3_BREAKDOWN:+--breakdown $G3_BREAKDOWN} --composition "$@" > "$OUT/seams-g3-$name.txt" 2>&1
  python3 scripts/symbol-closure.py --build "$BUILD" --src webkit --cache "$OUT/g3-graph.pkl" "$@" > "$OUT/closure-g3-$name.txt" 2>&1
  python3 scripts/g3-classify.py "$OUT/seams-g3-$name.txt" --json "$OUT/g3-classify-$name.json" > "$OUT/classify-g3-$name.txt"
}
LOWER_UNITS=("${LOWER_CSSPARSE[@]}")
run domtree "($FORBID_COMMON)|($PARSERS_RX)" "$RENDER_DIRS,$ANIM_DIRS,$SVG_DIRS" "$UPPER_OBJECT_DIRS,svg" '' "${DOMTREE_ROOTS[@]}"
run markdom "$FORBID_COMMON" "$RENDER_DIRS,$ANIM_DIRS,$SVG_DIRS" "$UPPER_OBJECT_DIRS,svg" '' "${MARKDOM_ROOTS[@]}"
LOWER_UNITS=("${LOWER_DOMTREE[@]}")
run svgdom "$FORBID_COMMON" "$RENDER_DIRS,$ANIM_DIRS" "$UPPER_OBJECT_DIRS" '' "${SVGDOM_ROOTS[@]}"

status=0
python3 - "$REPORT" <<'CHECK' || status=$?
import json, re, sys
from pathlib import Path
out = Path('build/closure')
bounds = {'domtree': 6.0, 'markdom': 6.0, 'svgdom': 3.0}
counts, failed = {}, False
for name, bound in bounds.items():
    seams = (out / f'seams-g3-{name}.txt').read_text()
    plain = (out / f'closure-g3-{name}.txt').read_text()
    s = re.search(r'(\d+) seams cut;.*? ([0-9.]+) MB', seams)
    b = re.search(r'(\d+) boundary cuts; closure above the boundary with no seam cut:.*? ([0-9.]+) MB', seams)
    p = re.search(r'reachable:.*? ([0-9.]+) MB', plain)
    if not s or not b or not p:
        raise SystemExit(f'ERROR: incomplete G3 closure report for {name}')
    c = {'seams': int(s[1]), 'after_cuts_mb': float(s[2]), 'boundary_cuts': int(b[1]), 'above_boundary_mb': float(b[2]),
         'plain_mb': float(p[1]), 'by_coupling': json.loads((out / f'g3-classify-{name}.json').read_text())['by_coupling']}
    counts[name] = c
    print(f"G3 {name}: {c['seams']} G3-F seams; {c['boundary_cuts']} boundary cuts; {c['above_boundary_mb']} MB above the boundary (bound {bound}); "
          f"{c['after_cuts_mb']} MB after cuts; {c['plain_mb']} MB plain closure")
    print((out / f'classify-g3-{name}.txt').read_text().rstrip())
    if c['seams'] or c['above_boundary_mb'] > bound:
        failed = True
(out / 'g3-counts.json').write_text(json.dumps(counts, indent=2) + '\n')
print('G3 link gate: ' + ('RED' if failed else 'GREEN'))
if failed and sys.argv[1] != '1':
    sys.exit(1)
CHECK
if [ "$REPORT" = 1 ]; then
  python3 scripts/g3-dom-includes.py --report-only | grep '^G3 includes'
else
  python3 scripts/g3-dom-includes.py | grep '^G3 includes' || status=1
fi
# svgdom still vendors upper-layer (rendering/, layout/) headers for the bodies the roots do not reach (D15): each has an owner and a row, and a header that enters or
# leaves the crate changes the table, so it cannot happen unrecorded (docs/cut/G3-svgdom-upper-headers.tsv, scripts/g3-svgdom-upper-headers.py).
if [ "$REPORT" = 1 ]; then
  python3 -I scripts/g3-svgdom-upper-headers.py --check | grep -E '^G3 svgdom|^ERROR' || true
else
  python3 -I scripts/g3-svgdom-upper-headers.py --check | grep -E '^G3 svgdom|^ERROR' || status=1
fi
exit "$status"
