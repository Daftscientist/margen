#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# G1 gate (docs/cut/G1-design.md): measures, by link closure and include scan, whether DOM, style and rendering
# still reach the page runtime (Page, frames, loader, editor). --report-only prints the measurements without
# failing (it was used while work packages P0 to P8 were still landing).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
export BUILD_DIR="${BUILD_DIR:-build/cut}"
REPORT=0
case "${1:-}" in
  --report-only) REPORT=1 ;;
  "") ;;
  *) echo "usage: $0 [--report-only]" >&2; exit 2 ;;
esac
CLASSES='Page|LocalFrame|RemoteFrame|Frame|LocalFrameView|RemoteFrameView|Chrome|ChromeClient|EmptyChromeClient|FrameLoader|DocumentLoader|LocalFrameLoaderClient|FrameLoaderClient|PolicyChecker|NavigationScheduler|CachedResourceLoader|Editor|EventHandler|FrameSelection|DragCaretController|FocusController|PointerCaptureController|AXObjectCache|Accessibility[A-Za-z]*|AX(?!NotificationSink(?:\b)|Notifications(?:\b))[A-Z][A-Za-z]*|ScrollingCoordinator|AsyncScrollingCoordinator|ThreadedScrollingCoordinator|PageOverlayController|PageOverlay|LocalDOMWindow|DOMWindow|SVGImage|SVGImageForContainer|LocalFrameServices|FrameViewServices|PageRuntimeServicesProvider|DocumentEditingController|[A-Za-z]*EditCommand|TypingCommand'
# Include class metadata itself, which has no trailing :: in demangled names.
PAGE="WebCore::($CLASSES)::|(?:vtable for|typeinfo (?:name )?for|VTT for) WebCore::($CLASSES)(?:$|[ <])|WebCore::SettingsBase::[A-Za-z0-9_]*Changed\("

# STOP = the G2 resource-loader boundary (resload, loader/cache). G2 P0 added resload adapters
# (CachedResourceSlot, CachedCSSImportFetch, requestCSSImport, cachedImage/cachedFont); they are
# boundary code, so their internal calls are not counted as separate cuts (PR #11 review, re-baselined
# g1-css STOP at 355 on 8762bca9). Their vtable/typeinfo/VTT metadata is STOP too (PR #12 review):
# otherwise each slot vtable's internal method relocations count as separate cuts.
STOP='WebCore::(CachedResource|CachedImage|CachedCSSStyleSheet|CachedFont|CachedSVGDocument|CachedXSLStyleSheet|CachedRawResource|CachedResourceHandleBase|MemoryCache|SubresourceLoader|ResourceLoader|LoaderStrategy|PlatformStrategies|CachedCSSImportFetch|CachedResourceSlot<[^>]*>)::|WebCore::(requestCSSImport|cachedImage|cachedFont)\(WebCore::|(vtable for|typeinfo (name )?for|VTT for) WebCore::(CachedResourceSlot<[^>]*>|CachedCSSImportFetch)($|[ <])'
# Explicit exception (lead decision 2026-12-01, decision row in docs/cut/G1-data-headers.md, "G1 gate exceptions"):
# rendering/AccessibilityRegionContext.{h,cpp} is a paint-time render class. It reaches the accessibility tree only through
# AXNotificationSink (virtual calls) and no page runtime, but its name matches Accessibility[A-Za-z]*. The CLASSES pattern is not
# narrowed; edges INTO this one class are reported as "exempt" instead of PAGE. The exemption is conditional: the extra seams run
# g1-axregion below roots the closure at the class with the exempt name removed from the forbidden set (same STOP boundary as the
# component runs), and the check fails if any of its page cuts (source -> target edge) is missing from the forbidden list of the
# dom, style or render run, all of which reach the class. That covers helpers, lambdas and template instantiations reached through
# the class, not only members. Z-D keeps this block during the gate sync.
EXEMPT='^(?:(?:vtable for|typeinfo (?:name )?for|VTT for) )?WebCore::AccessibilityRegionContext(?:::|$|[ <])'
CLASSES_NOAX="${CLASSES/Accessibility\[A-Za-z\]\*/Accessibility(?!RegionContext\\b)[A-Za-z]*}"
PAGE_NOAX="WebCore::($CLASSES_NOAX)::|(?:vtable for|typeinfo (?:name )?for|VTT for) WebCore::($CLASSES_NOAX)(?:$|[ <])|WebCore::SettingsBase::[A-Za-z0-9_]*Changed\("
export G1_PAGE_REGEX="$PAGE" G1_STOP_REGEX="$STOP" G1_EXEMPT_REGEX="$EXEMPT" G1_PAGE_NOAX_REGEX="$PAGE_NOAX"
# The generic seam helper shares this cache across builds. Rebuild once from the
# selected parity tree; never measure another worktree or yesterday's objects.
rm -f build/closure/graph.pkl
scripts/seams.sh g1-dom '^WebCore::Document::create|^WebCore::HTMLDocumentParser::create|^WebCore::XMLDocumentParser::create|^WebCore::ContainerNode::appendChild|^WebCore::Element::setAttribute\(' "($PAGE)|($STOP)"
scripts/seams.sh g1-style '^WebCore::Document::updateStyleIfNeeded|^WebCore::Style::Resolver::styleForElement|^WebCore::Style::TreeResolver::resolve|^WebCore::MediaQueryEvaluator::evaluate' "($PAGE)|($STOP)"
scripts/seams.sh g1-render '^WebCore::LocalFrameViewLayoutContext::layout\(|^WebCore::RenderView::layout\(|^WebCore::RenderLayer::paint\(|^WebCore::RenderLayerCompositor::updateCompositingLayers|^WebCore::RenderTreeUpdater::commit' "($PAGE)|($STOP)"
scripts/seams.sh g1-css '^WebCore::CSSParser::parseStyleSheet\(|^WebCore::CSSParser::parseValue\(' "($PAGE)|($STOP)"
# Evidence for the AccessibilityRegionContext exception: its own closure, with the class itself no longer a stop node.
scripts/seams.sh g1-axregion '^WebCore::AccessibilityRegionContext::|^vtable for WebCore::AccessibilityRegionContext' "($PAGE_NOAX)|($STOP)"
status=0
python3 - "$REPORT" <<'PY' || status=$?
import collections
import json
import os
from pathlib import Path
import re
import sys
page = re.compile(os.environ['G1_PAGE_REGEX'])
stop = re.compile(os.environ['G1_STOP_REGEX'])
exempt = re.compile(os.environ['G1_EXEMPT_REGEX'])
page_noax = re.compile(os.environ['G1_PAGE_NOAX_REGEX'])
assert not page.search('WebCore::AXNotificationSink::accessibilityEnabled()')
assert not page.search('WebCore::LocalFrameViewBase::~LocalFrameViewBase()')
assert page.search('vtable for WebCore::LocalFrameServices')
assert not page.search('vtable for WebCore::AXNotificationSink')
assert page.search('WebCore::SettingsBase::fooChanged()')
assert page.search('WebCore::LocalFrameServices::ref()')
# The Accessibility* class pattern stays as it is; the one exempt class is a separate, explicit rule.
assert page.search('WebCore::AccessibilityRegionContext::takeBounds(WebCore::RenderBox const&, WebCore::LayoutPoint)')
assert exempt.search('WebCore::AccessibilityRegionContext::takeBounds(WebCore::RenderBox const&, WebCore::LayoutPoint)')
assert exempt.search('vtable for WebCore::AccessibilityRegionContext')
assert page.search('WebCore::AccessibilityObject::foo()')
assert not exempt.search('WebCore::AccessibilityObject::foo()')
assert not exempt.search('WebCore::AccessibilityRegionContextOther::foo()')
assert not exempt.search('WebCore::Page::paint(WebCore::AccessibilityRegionContext&)')
assert not exempt.search('WebCore::Page::paint(WebCore::AccessibilityRegionContext const&)')
# The proof run's regex differs from PAGE only for the exempt class.
assert not page_noax.search('WebCore::AccessibilityRegionContext::takeBounds(WebCore::RenderBox const&, WebCore::LayoutPoint)')
assert page_noax.search('WebCore::AccessibilityObject::foo()')
assert page_noax.search('WebCore::Page::~Page()')
result = {}
failed = False
counted = {}
for component in ['dom', 'style', 'render', 'css']:
    source = Path(f'build/closure/seams-g1-{component}.txt')
    text = source.read_text()
    if 'seams (component symbol -> foreign symbol):' not in text:
        raise SystemExit(f'ERROR: incomplete seam report: {source}')
    targets = [line.split('  ->  ', 1)[1] for line in text.splitlines() if '  ->  ' in line]
    exempted = [target for target in targets if page.search(target) and exempt.search(target)]
    forbidden = [target for target in targets if page.search(target) and not exempt.search(target)]
    edges = [line.strip() for line in text.splitlines() if '  ->  ' in line]
    counted[component] = {edge for edge in edges if page.search(edge.split('  ->  ', 1)[1]) and not exempt.search(edge.split('  ->  ', 1)[1])}
    stops = collections.Counter(match[1] for target in targets if (match := stop.search(target)))
    result[component] = {'page': len(forbidden), 'exempt': len(exempted), 'stop': dict(stops)}
    print(f'G1 {component}: {len(forbidden)} PAGE cuts ({len(exempted)} exempt AccessibilityRegionContext edges not counted); {sum(stops.values())} STOP cuts {dict(stops)}')
    if component != 'css' and forbidden:
        failed = True
# The exception holds only while the class is page-free: every page cut in the class's own closure must already be a counted cut
# of each component that reaches the class (dom, style, render), so nothing reached through the class is hidden by the exemption.
axregion = Path('build/closure/seams-g1-axregion.txt')
axtext = axregion.read_text()
if 'seams (component symbol -> foreign symbol):' not in axtext:
    raise SystemExit(f'ERROR: incomplete seam report: {axregion}')
axcuts = sorted({line.strip() for line in axtext.splitlines() if '  ->  ' in line and page_noax.search(line.split('  ->  ', 1)[1])})
missing = {component: [cut for cut in axcuts if cut not in counted[component]] for component in ['dom', 'style', 'render']}
invalid = any(missing.values())
print(f'G1 axregion: {len(axcuts)} PAGE cuts in the class closure; not counted by ' + ', '.join(f'{c} {len(m)}' for c, m in missing.items()) + (' (exception INVALID)' if invalid else ' (exception holds)'))
for component, cuts in missing.items():
    for cut in cuts:
        print(f'  not in {component}: {cut}')
if invalid:
    failed = True
Path('build/closure/g1-counts.json').write_text(json.dumps(result, indent=2) + '\n')
print('G1 link gate: ' + ('RED' if failed else 'GREEN'))
if failed and sys.argv[1] != '1':
    sys.exit(1)
PY
scripts/check-layer-includes.py --self-test
if [ "$REPORT" = 1 ]; then
  scripts/check-layer-includes.py --build "$BUILD_DIR" --report-only
else
  scripts/check-layer-includes.py --build "$BUILD_DIR" || status=$?
fi
exit "$status"
