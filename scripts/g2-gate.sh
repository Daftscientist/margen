#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
REPORT=0
case "${1:-}" in
  --report-only) REPORT=1 ;;
  "") ;;
  *) echo "usage: $0 [--report-only]" >&2; exit 2 ;;
esac
BUILD="${BUILD_DIR:-build/cut}"
mkdir -p build/closure
# A private cache: never invalidate or reuse G1's graph from another parity tree.
rm -f build/closure/g2-graph.pkl
ROOTS=(
  '^WebCore::CSSParser::parseStyleSheet\('
  '^WebCore::CSSParser::parseValue\('
  '^WebCore::CSSParser::parseDeclarationList\('
  '^WebCore::CSSParser::parseCustomPropertyValue\('
  '^WebCore::CSSParser::parseRule\('
  '^WebCore::CSSSelectorParser::parseSelectorList'
  '^WebCore::StyleSheetContents::parseString\('
  '^WebCore::StyleProperties::asText\('
  '^WebCore::CSSSelectorList::selectorsText\('
  '^WebCore::CSSValue::cssText\('
)
STYLE_RX='^(non-virtual thunk to |vtable for |typeinfo (name )?for |guard variable for )?(WTF::[A-Za-z]+<)?WebCore::(Style::(LengthResolutionContext|BuilderResolutionContext|ElementResolutionContext|StyleResolutionContext|OwnedStyleResolutionContext|ResolutionContext|AnchorPositionEvaluator|ContainerQueryEvaluator|CustomFunctionRegistry|IfConditionEvaluator|MatchResult|MatchResultCache|MatchedDeclarationsCache|Builder|BuilderState|BuilderContext|ComputedStyle|ComputedStyleBase|ComputedStyleProperties|Resolver|Scope|DocumentScope|TreeResolver|Update|Invalidator|InvalidationRuleSet|RuleSet|RuleSetBuilder|RuleData|ElementRuleCollector|PageRuleCollector|PropertyCascade|SubstitutionResolver|SubstitutionContext|CustomPropertyRegistry|LocalPropertyRegistry|Extractor|ExtractorState|Adjuster|PendingResources|Interpolation[A-Za-z]*|Image|CachedImage|CrossfadeImage|FilterImage|GeneratedImage|GradientImage|ImageSet|MultiImage|CursorImage|NamedImage|PaintImage|ColorImage|InvalidImage|CanvasImage|FilterReference|[A-Za-z]*Data|computedFontSizeFromSpecifiedSize|fontSizeForKeyword|hostForScopeOrdinal|assignedSlotForScopeOrdinal|boxBoundingBoxInContainer|isInsetPropertyContainerStartSide|adjustValueForPageZoom|CSSValueConversion|ResolvedScopedName|ScopeRuleSets|UserAgentStyle)\b|(Weak)?Styleable\b|StyleSheetContentsCache\b|MediaQueryEvaluator|CQ::ContainerQueryEvaluator)'
# G2 R step 3 (decision O3): the generated name tables are the webnames crate, below cssmodel and resload; the generator
# attributes them to the html/ and svg/ directories of their inputs, which would count them as foreign.
WEBNAMES_RX='^WebCore::(HTMLNames|SVGNames|XLinkNames|XMLNames|XMLNSNames|MathMLNames)::'
FORBIDDEN_DIRS='WebCore/dom,WebCore/html,WebCore/html/parser,WebCore/html/shadow,WebCore/svg,WebCore/xml,WebCore/page,WebCore/loader,WebCore/editing,WebCore/accessibility,WebCore/history,WebCore/rendering,WebCore/rendering/svg,WebCore/rendering/updating,WebCore/rendering/line,WebCore/rendering/style,WebCore/rendering/shapes,WebCore/layout,WebCore/animation'
python3 scripts/symbol-closure.py --build "$BUILD" --src webkit --cache build/closure/g2-graph.pkl --seams "$STYLE_RX" --allow "$WEBNAMES_RX" --forbid-dirs "$FORBIDDEN_DIRS" "${ROOTS[@]}" > build/closure/seams-g2-css.txt 2>&1
python3 scripts/symbol-closure.py --build "$BUILD" --src webkit --cache build/closure/g2-graph.pkl "${ROOTS[@]}" > build/closure/closure-g2-css.txt 2>&1
# O2: resload is a second G2 component, above cssmodel but below DOM/runtime.
# Its own CachedResource classes are allowed; the loading driver remains forbidden.
RESLOAD_ROOTS=(
  '^WebCore::CachedImage::CachedImage\('
  '^WebCore::CachedFont::CachedFont\('
  '^WebCore::CachedCSSStyleSheet::CachedCSSStyleSheet\('
  '^WebCore::CachedResourceHandleBase::~CachedResourceHandleBase\('
)
RESLOAD_DIRS="${FORBIDDEN_DIRS/,WebCore\/loader/}"
LOAD_RUNTIME='WebCore::(FrameLoader|DocumentLoader|CachedResourceLoader|ResourceLoader|SubresourceLoader|LoaderStrategy|PlatformStrategies|LocalFrame)::|(?:vtable for|typeinfo (?:name )?for|VTT for) WebCore::(FrameLoader|DocumentLoader|CachedResourceLoader|ResourceLoader|SubresourceLoader|LoaderStrategy|PlatformStrategies|LocalFrame)(?:$|[ <])'
python3 scripts/symbol-closure.py --build "$BUILD" --src webkit --cache build/closure/g2-graph.pkl --seams "($STYLE_RX)|($LOAD_RUNTIME)" --allow "$WEBNAMES_RX" --forbid-dirs "$RESLOAD_DIRS" "${RESLOAD_ROOTS[@]}" > build/closure/seams-g2-resload.txt 2>&1
python3 scripts/symbol-closure.py --build "$BUILD" --src webkit --cache build/closure/g2-graph.pkl "${RESLOAD_ROOTS[@]}" > build/closure/closure-g2-resload.txt 2>&1
python3 - "$REPORT" <<'CHECK'
import json, re, sys
from pathlib import Path
seams = Path('build/closure/seams-g2-css.txt').read_text()
plain = Path('build/closure/closure-g2-css.txt').read_text()
s = re.search(r'(\d+) seams cut;.*? ([0-9.]+) MB', seams)
p = re.search(r'reachable:.*? ([0-9.]+) MB', plain)
if not s or not p:
    raise SystemExit('ERROR: incomplete G2 closure report')
counts = {'seams': int(s[1]), 'after_cuts_mb': float(s[2]), 'plain_mb': float(p[1])}
resload_seams = Path('build/closure/seams-g2-resload.txt').read_text()
resload_plain = Path('build/closure/closure-g2-resload.txt').read_text()
rs = re.search(r'(\d+) seams cut;.*? ([0-9.]+) MB', resload_seams)
rp = re.search(r'reachable:.*? ([0-9.]+) MB', resload_plain)
if not rs or not rp:
    raise SystemExit('ERROR: incomplete G2 resload closure report')
counts['resload'] = {'seams': int(rs[1]), 'after_cuts_mb': float(rs[2]), 'plain_mb': float(rp[1])}
Path('build/closure/g2-counts.json').write_text(json.dumps(counts, indent=2)+'\n')
print(f"G2 css: {s[1]} seams; {p[1]} MB plain closure; {s[2]} MB after cuts")
print(seams[seams.index('seams by the subsystem'):seams.index('seams (component symbol')])
print(f"G2 resload: {rs[1]} seams; {rp[1]} MB plain closure; {rs[2]} MB after cuts")
print(resload_seams[resload_seams.index('seams by the subsystem'):resload_seams.index('seams (component symbol')])
# G2 Z, decision O2 item 6: the css model is zero-strict. resload is recorded as a handoff (docs/cut/G2-resload-handoff.md): its 43 seams are
# the ceiling, so the gate fails when the count grows. Zero (the O2 bound) is restored by the load-driver package, which deletes the ceiling.
RESLOAD_HANDOFF_CEILING = 43
resload_over = counts['resload']['seams'] > RESLOAD_HANDOFF_CEILING
print(f"G2 resload handoff: {counts['resload']['seams']} seams against the recorded ceiling {RESLOAD_HANDOFF_CEILING} (O2 zero is not met; docs/cut/G2-resload-handoff.md)")
failed = counts['seams'] != 0 or counts['plain_mb'] > 6.0 or resload_over
print('G2 link gate: ' + ('RED' if failed else 'GREEN (css zero-strict, resload at its handoff ceiling)'))
if failed and sys.argv[1] != '1':
    sys.exit(1)
CHECK
# Include failures are still reported if the link gate is red in report mode.
python3 scripts/g2-model-includes.py $(if [ "$REPORT" = 1 ]; then echo --report-only; fi)
# Isolation (design 5.3): crates/cssparse builds and passes its tests from a copy with no webkit/ tree and no engine build, and its linked test
# binary contains none of the engine subsystems the model must not reach. Not run in --report-only (it builds the crate in a scratch workspace).
if [ "$REPORT" != 1 ]; then
  scripts/check-isolation.sh cssparse 'WebCore::(Document|Node([^N]|$)|Element|ContainerNode|Cached[A-Za-z]*|ResourceLoader|MemoryCache|Page|LocalFrame|Frame|Render[A-Za-z]*|FontCascade|Style::(Builder|BuilderState|ComputedStyle|Resolver|Scope))|Skia|SkCanvas' margen-wtf margen-build
fi
