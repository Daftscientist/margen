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
python3 scripts/symbol-closure.py --build "$BUILD" --src webkit --cache build/closure/g2-graph.pkl --seams '^(non-virtual thunk to |vtable for |typeinfo (name )?for |guard variable for )?(WTF::[A-Za-z]+<)?WebCore::(Style::(LengthResolutionContext|BuilderResolutionContext|ElementResolutionContext|StyleResolutionContext|ResolutionContext|AnchorPositionEvaluator|ContainerQueryEvaluator|CustomFunctionRegistry|IfConditionEvaluator|MatchResult|MatchResultCache|MatchedDeclarationsCache|Builder|BuilderState|BuilderContext|ComputedStyle|ComputedStyleBase|ComputedStyleProperties|Resolver|Scope|DocumentScope|TreeResolver|Update|Invalidator|InvalidationRuleSet|RuleSet|RuleSetBuilder|RuleData|ElementRuleCollector|PageRuleCollector|PropertyCascade|SubstitutionResolver|SubstitutionContext|CustomPropertyRegistry|LocalPropertyRegistry|Extractor|ExtractorState|Adjuster|PendingResources|Interpolation[A-Za-z]*|Image|CachedImage|CrossfadeImage|FilterImage|GeneratedImage|GradientImage|ImageSet|MultiImage|CursorImage|NamedImage|PaintImage|ColorImage|InvalidImage|CanvasImage|FilterReference|[A-Za-z]*Data|computedFontSizeFromSpecifiedSize|fontSizeForKeyword|hostForScopeOrdinal|assignedSlotForScopeOrdinal|boxBoundingBoxInContainer|isInsetPropertyContainerStartSide|adjustValueForPageZoom|CSSValueConversion|ResolvedScopedName|ScopeRuleSets|UserAgentStyle)\b|(Weak)?Styleable\b|StyleSheetContentsCache\b|MediaQueryEvaluator|CQ::ContainerQueryEvaluator)' --forbid-dirs WebCore/dom,WebCore/html,WebCore/html/parser,WebCore/html/shadow,WebCore/svg,WebCore/xml,WebCore/page,WebCore/loader,WebCore/editing,WebCore/accessibility,WebCore/history,WebCore/rendering,WebCore/rendering/svg,WebCore/rendering/updating,WebCore/rendering/line,WebCore/rendering/style,WebCore/rendering/shapes,WebCore/layout,WebCore/animation "${ROOTS[@]}" > build/closure/seams-g2-css.txt 2>&1
python3 scripts/symbol-closure.py --build "$BUILD" --src webkit --cache build/closure/g2-graph.pkl "${ROOTS[@]}" > build/closure/closure-g2-css.txt 2>&1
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
Path('build/closure/g2-counts.json').write_text(json.dumps(counts, indent=2)+'\n')
print(f"G2 css: {s[1]} seams; {p[1]} MB plain closure; {s[2]} MB after cuts")
print(seams[seams.index('seams by the subsystem'):seams.index('seams (component symbol')])
failed = counts['seams'] != 0 or counts['plain_mb'] > 6.0
print('G2 link gate: ' + ('RED' if failed else 'GREEN'))
if failed and sys.argv[1] != '1':
    sys.exit(1)
CHECK
# Include failures are still reported if the link gate is red in report mode.
python3 scripts/g2-model-includes.py $(if [ "$REPORT" = 1 ]; then echo --report-only; fi)
