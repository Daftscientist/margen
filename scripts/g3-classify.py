#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""G3 coupling classifier (G3 design section 1.1 table, ported from the design-time cat.py).

Reads one symbol-closure.py seam report ("seams (component symbol -> foreign symbol):" section) and prints the
seams by coupling (C1-C18), by target class within each coupling, and by owning source file (the file whose
basename is the source symbol's class, searched in dom/, html/, xml/, svg/, editing/, loader/; otherwise the
class name). --json writes the counts.
Usage: g3-classify.py SEAMS.txt [--json OUT] [--top N]
"""
import argparse
import collections
import json
import os
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CORE = ROOT / 'webkit/Source/WebCore'

CATS = [
    ('C1 style invalidation scopes', r'Style::(PseudoClassChangeInvalidation|ChildChangeInvalidation|AttributeChangeInvalidation|ClassChangeInvalidation|IdChangeInvalidation|CustomStatesChangeInvalidation|Invalidator|RuleSetAndNegation|MatchElement|HasSelectorFilter|InvalidationRuleSet)'),
    ('C2 style scope and stylesheets', r'Style::(Scope|DocumentScope|StyleSheetContentsCache|ScopeRuleSets)|StyleSheetContentsCache|ExtensionStyleSheets'),
    ('C3 style driving and computed storage', r'Style::(Update|TreeResolver|Resolver|resolveForDocument|PostResolutionCallbackDisabler|determineChanges|ComputedStyle|[A-Za-z]*Data\b|MatchResult|ColorPropertyResolver|Builder|Extractor|CustomProperty|loadExternalSVGResource)|DataRef<WebCore::Style|Style::[A-Za-z]*Data[>:]|RenderTreeUpdater|MediaQueryMatcher|ConstantPropertyMap'),
    ('C7 form-control theme', r'RenderTheme'),
    ('C4 renderer objects', r'WebCore::(Render[A-Za-z]*|LegacyInline[A-Za-z]*|LegacyRoot[A-Za-z]*|InlineIterator|RenderObjectDeleter|isSkippedContentRoot|isRendererReplacedElement|LayoutIntegration|Layout::)'),
    ('C6 view and layout context', r'WebCore::(LocalFrameViewBase|LocalFrameViewLayoutContext|FrameView)\b'),
    ('C8 svg', r'WebCore::SVG[A-Za-z]*|SVGResourcesMap'),
    ('C9 animation', r'WebCore::(ElementAnimationRareData|StyleOriginatedTimelinesController|AnimationTimelinesController|DocumentTimeline|KeyframeEffect[A-Za-z]*|WebAnimation|StyleOriginatedAnimation|CSSTransition|CSSAnimation|AnimationEffect|ViewTimeline|ScrollTimeline|ElementAnimation)'),
    ('C10 accessibility', r'WebCore::AX[A-Z][A-Za-z]*|Accessibility'),
    ('C11 page', r'WebCore::(Page|LocalFrame|Frame|Chrome|FrameLoader|CachedResourceLoader|DocumentLoader)\b'),
    # The paint names of g3-gate.sh's PAINT_RX (G3-F paint plus the G6 Skia/GPU namespaces).
    ('C12 paint', r'WebCore::(FontCascade::drawGlyphs|GraphicsContext|ImageBuffer|GraphicsLayer|DisplayList|TextureMapper|BitmapTexture|PathSkia|Skia|PlatformDisplay|GLContext|GLFence|GLDisplay|Coordinated|DMABuf)|^(?:(?:non-virtual thunk to |virtual thunk to |vtable for |typeinfo (?:name )?for |guard variable for |construction vtable for )?(?:WTF::[A-Za-z]+<)?)(?:sk_sp<|Sk[A-Z]|SkSL::|skia|skgpu::|sktext::|skcms|skif::|Gr[A-Z])'),
    ('C15 fonts', r'CSSFontSelector|CSSFontFace|FontFaceSet|CSSSegmentedFontFace|DocumentFontLoader'),
    ('C16 selector matching', r'SelectorChecker|SelectorFilter'),
    ('C18 parsers', r'HTMLDocumentParser|XMLDocumentParser|HTMLTreeBuilder|HTMLConstructionSite|TextDocumentParser|ImageDocumentParser|createFragmentFor|createContextualFragment'),
    ('C4c editing model line boxes', r'convert(NodeOffset|OffsetInTextFragment)|collapsedSpaceLength|positionFor|caret'),
]
PREFIX = re.compile(r'^(non-virtual thunk to |virtual thunk to |vtable for |typeinfo for |typeinfo name for |guard variable for |construction vtable for |VTT for )')


def cls(symbol):
    symbol = PREFIX.sub('', symbol)
    m = re.search(r'WebCore::((?:Style|Layout)::)?([A-Za-z0-9_]+)', symbol)
    return (m.group(1) or '') + m.group(2) if m else symbol[:40]


def file_index():
    index = {}
    for top in ('dom', 'html', 'xml', 'svg', 'editing', 'loader', 'css', 'style', 'page', 'platform'):
        for path in sorted((CORE / top).rglob('*')):
            if path.suffix in ('.cpp', '.h'):
                key = path.stem
                rel = path.relative_to(CORE).as_posix()
                if key not in index or (path.suffix == '.cpp' and index[key].endswith('.h')):
                    index[key] = rel
    return index


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('seams')
    ap.add_argument('--json')
    ap.add_argument('--top', type=int, default=40)
    a = ap.parse_args()
    text = Path(a.seams).read_text()
    # symbol-closure.py seam reports; the design-time g3measure.py reports ('seams:') are accepted too.
    marker = next((m for m in ('seams (component symbol -> foreign symbol):\n', '\nseams:\n') if m in text), None)
    if marker is None:
        raise SystemExit(f'ERROR: incomplete seam report: {a.seams}')
    body = text.split(marker, 1)[1].split('\nboundary cuts by target directory:', 1)[0]
    index = file_index()
    by_cat = collections.Counter()
    targets = collections.defaultdict(collections.Counter)
    sources = collections.defaultdict(collections.Counter)
    by_file = collections.Counter()
    for line in body.splitlines():
        if '  ->  ' not in line:
            continue
        src, dst = line.strip().split('  ->  ', 1)
        cat = next((name for name, rx in CATS if re.search(rx, dst)), 'other')
        by_cat[cat] += 1
        targets[cat][cls(dst)] += 1
        source_class = cls(src)
        sources[cat][source_class] += 1
        by_file[index.get(source_class.split('::')[-1], source_class)] += 1
    total = sum(by_cat.values())
    print(f'seams by coupling ({total}):')
    for cat in sorted(by_cat, key=lambda c: (c == 'other', int(re.match(r'C(\d+)', c).group(1)) if c[0] == 'C' else 99, c)):
        print(f'  {cat:<42} {by_cat[cat]:5d}   targets: ' + ', '.join(f'{k} {v}' for k, v in targets[cat].most_common(6)))
    print(f'seams by source file (top {a.top} of {len(by_file)}):')
    for name, count in by_file.most_common(a.top):
        print(f'  {name:<60} {count}')
    if a.json:
        Path(a.json).write_text(json.dumps({'total': total, 'by_coupling': dict(by_cat), 'by_source_file': dict(by_file),
                                            'targets': {k: dict(v) for k, v in targets.items()}}, indent=1) + '\n')


if __name__ == '__main__':
    main()
