#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# G1 link and include gate. --report-only measures P0-P8 without claiming the gate passes.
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
export G1_PAGE_REGEX="$PAGE" G1_STOP_REGEX="$STOP"
# The generic seam helper shares this cache across builds. Rebuild once from the
# selected parity tree; never measure another worktree or yesterday's objects.
rm -f build/closure/graph.pkl
scripts/seams.sh g1-dom '^WebCore::Document::create|^WebCore::HTMLDocumentParser::create|^WebCore::XMLDocumentParser::create|^WebCore::ContainerNode::appendChild|^WebCore::Element::setAttribute\(' "($PAGE)|($STOP)"
scripts/seams.sh g1-style '^WebCore::Document::updateStyleIfNeeded|^WebCore::Style::Resolver::styleForElement|^WebCore::Style::TreeResolver::resolve|^WebCore::MediaQueryEvaluator::evaluate' "($PAGE)|($STOP)"
scripts/seams.sh g1-render '^WebCore::LocalFrameViewLayoutContext::layout\(|^WebCore::RenderView::layout\(|^WebCore::RenderLayer::paint\(|^WebCore::RenderLayerCompositor::updateCompositingLayers|^WebCore::RenderTreeUpdater::commit' "($PAGE)|($STOP)"
scripts/seams.sh g1-css '^WebCore::CSSParser::parseStyleSheet\(|^WebCore::CSSParser::parseValue\(' "($PAGE)|($STOP)"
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
assert not page.search('WebCore::AXNotificationSink::accessibilityEnabled()')
assert not page.search('WebCore::LocalFrameViewBase::~LocalFrameViewBase()')
assert page.search('vtable for WebCore::LocalFrameServices')
assert not page.search('vtable for WebCore::AXNotificationSink')
assert page.search('WebCore::SettingsBase::fooChanged()')
assert page.search('WebCore::LocalFrameServices::ref()')
result = {}
failed = False
for component in ['dom', 'style', 'render', 'css']:
    source = Path(f'build/closure/seams-g1-{component}.txt')
    text = source.read_text()
    if 'seams (component symbol -> foreign symbol):' not in text:
        raise SystemExit(f'ERROR: incomplete seam report: {source}')
    targets = [line.split('  ->  ', 1)[1] for line in text.splitlines() if '  ->  ' in line]
    forbidden = [target for target in targets if page.search(target)]
    stops = collections.Counter(match[1] for target in targets if (match := stop.search(target)))
    result[component] = {'page': len(forbidden), 'stop': dict(stops)}
    print(f'G1 {component}: {len(forbidden)} PAGE cuts; {sum(stops.values())} STOP cuts {dict(stops)}')
    if component != 'css' and forbidden:
        failed = True
Path('build/closure/g1-counts.json').write_text(json.dumps(result, indent=2) + '\n')
print('G1 link gate: ' + ('RED' if failed else 'GREEN'))
if failed and sys.argv[1] != '1':
    sys.exit(1)
PY
if [ "$REPORT" = 1 ]; then
  scripts/check-layer-includes.py --build "$BUILD_DIR" --report-only
else
  scripts/check-layer-includes.py --build "$BUILD_DIR" || status=$?
fi
exit "$status"
