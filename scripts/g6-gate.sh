#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# G6 gate (docs/cut/G6-design.md): measures, on the parity build in BUILD_DIR (default build/g1), whether the
# paint vocabulary (paintlist), the Skia raster (pixpaint), text and images still link code they must not, then
# runs the include scan (g6-paint-includes.py). Writes reports under build/closure/.
# Usage: scripts/g6-gate.sh [--report-only]
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
case "${1:-}" in --report-only|"") ;; *) echo "usage: $0 [--report-only]" >&2; exit 2 ;; esac
link_status=0
python3 - "${1:-}" <<'GATE' || link_status=$?
import collections, json, os, re, subprocess, sys
from pathlib import Path
SKIA = '^(non-virtual thunk to |virtual thunk to |vtable for |typeinfo (name )?for |guard variable for |construction vtable for )?((WTF::[A-Za-z]+<)?(sk_sp<|Sk[A-Z]|SkSL::|skia|skgpu::|sktext::|skcms|skif::|SkSL|Gr[A-Z]|GrGL|SkJpeg|SkPng|SkWebp)|WebCore::(GraphicsContextSkia|ImageBufferSkia[A-Za-z]*|PathSkia|SkiaHarfBuzzFont[A-Za-z]*|Skia[A-Za-z]*|FontCascade::drawGlyphs|PlatformDisplay))'
GPU = '^(non-virtual thunk to |virtual thunk to |vtable for |typeinfo (name )?for |guard variable for |construction vtable for )?((WTF::[A-Za-z]+<)?(Gr[A-Z]|skgpu::|GrGL)|WebCore::(PlatformDisplay|GLContext|GLFence|GLDisplay|ImageBufferSkiaAcceleratedBackend|SkiaPaintingEngine|SkiaCompositingLayer|SkiaGPUAtlas|SkiaReplayCanvas|SkiaRecordingResult|SkiaBackingStore|GraphicsLayer|TextureMapper|Coordinated|BitmapTexture|SkiaSerializedImageBuffer|DMABuf|GraphicsContextGL))'
TEXT = '^(non-virtual thunk to |virtual thunk to |vtable for |typeinfo (name )?for |guard variable for |construction vtable for )?(WTF::[A-Za-z]+<)?WebCore::(Font|FontCascade|FontCascadeFonts|FontCache|FontPlatformData|FontCustomPlatformData|GlyphPage|MixedFontGlyphPage|ComplexTextController|WidthIterator|TextRunIterator|FontRanges|OpenTypeMathData|OpenTypeVerticalData|SystemFontDatabase|FontCascadeCache)(::|\\b)|WebCore::[A-Za-z]+(Software|Neon|Skia)[A-Za-z]*Applier(::|\\b)'
IMG = '^(non-virtual thunk to |virtual thunk to |vtable for |typeinfo (name )?for |guard variable for |construction vtable for )?(WTF::[A-Za-z]+<)?WebCore::(BitmapImage|BitmapImageSource|BitmapImageDescriptor|ImageDecoder|ScalableImageDecoder|[A-Z]+ImageDecoder|ImageFrame|ImageFrameAnimator|ImageFrameWorkQueue|ImageSource|NativeImageSource|ImageBackingStore|ImageAdapter|SVGImage|SVGImageForContainer)(::|\\b)'
UP = 'WebCore/dom,WebCore/html,WebCore/html/parser,WebCore/html/shadow,WebCore/svg,WebCore/xml,WebCore/css,WebCore/css/parser,WebCore/style,WebCore/page,WebCore/loader,WebCore/editing,WebCore/accessibility,WebCore/history,WebCore/rendering,WebCore/rendering/svg,WebCore/rendering/updating,WebCore/rendering/line,WebCore/rendering/style,WebCore/rendering/shapes,WebCore/layout,WebCore/animation,ThirdParty/skia'
PL_ROOTS = ['^WebCore::DisplayList::RecorderImpl::RecorderImpl\\(', '^WebCore::DisplayList::[A-Za-z]+::apply\\(', '^WebCore::DisplayList::DisplayList::', '^WebCore::GraphicsContext::', '^WebCore::Path::', '^WebCore::Gradient::create', '^WebCore::FilterEffect::', '^WebCore::ImageBuffer::create', '^WebCore::(FE[A-Za-z]+|SourceGraphic|SourceAlpha|Filter)::create\\(', '^WebCore::(NativeImage|Pattern|ControlFactory)::create', '^WebCore::(DestinationColorSpace|Color)::']
BUILD = os.environ.get('BUILD_DIR', 'build/g1')
DEST = Path('build/closure')
DEST.mkdir(parents=True, exist_ok=True)
CACHE = DEST / 'g6-graph.pkl'
CACHE.unlink(missing_ok=True)
base = ['python3', 'scripts/symbol-closure.py', '--build', BUILD, '--src', 'webkit', '--cache', str(CACHE),
        '--archives', 'lib/libWebCore.a,lib/libWTFGTK.a,lib/libPAL.a,lib/libbmalloc.a,lib/libSkia.a',
        '--group-override', '^(WTF::ObjectIdentifierGeneric<)?WebCore::RenderingResource=WebCore/platform/graphics']
# Source ownership (split.py), with S19's thread-global font slot correctly owned by textshape.
TEXT_SOURCE = re.compile(r'WebCore::(Font|FontCascade\w*|FontCache|FontCacheThreadGlobalSlot|FontPlatformData|FontCustomPlatformData|GlyphPage|MixedFontGlyphPage|ComplexTextController|WidthIterator|SkiaHarfBuzz\w*|SkiaSystemFallback\w*|computeSynthesisProperties|defaultFontVariationValues|FontRanges)\b')
IMG_SOURCE = re.compile(r'WebCore::(ImageBackingStore|ImageDecoder\w*|BitmapImage\w*|[A-Z]+ImageDecoder|convertImagePixels)\b')
GPU_SOURCE = re.compile(r'WebCore::(Coordinated\w*|BitmapTexture\w*|GraphicsLayer\w*|TextureMapper\w*|SkiaPaintingEngine|SkiaCompositing\w*|SkiaUtilities::(PromiseImage|createPromise|flushAndSubmit|rewrap))|CoordinatedPlatformLayer')
PIX_SOURCE = re.compile(r'WebCore::(GraphicsContextSkia|\w+SkiaApplier|PathSkia|ImageBufferSkia\w*|SkiaPaintBackend|SkiaUtilities|NativeImageSkia|SharedBuffer::createSkData)\b')

def owner(source):
    head = source[:200]
    for pattern, name in [(TEXT_SOURCE, 'textshape'), (IMG_SOURCE, 'imgcodec'), (GPU_SOURCE, 'GPU/compositing'), (PIX_SOURCE, 'pixpaint internal')]:
        if pattern.search(head):
            return name
    return 'G6 vocabulary' if 'WebCore' in head else 'Skia internal'


def measure(name, roots, forbidden, directories):
    reports = {}
    for mode, extra in [('plain', []), ('seams', ['--seams', forbidden, '--forbid-dirs', directories])]:
        result = subprocess.run(base + extra + roots, capture_output=True, text=True)
        path = DEST / f'g6-{name}-{mode}.txt'
        path.write_text(result.stdout + result.stderr)
        if result.returncode:
            raise SystemExit(f'ERROR: {path}: {result.stderr[-2000:]}')
        reports[mode] = result.stdout
    p = re.search(r'reachable:.*? ([0-9.]+) MB', reports['plain'])
    s = re.search(r'(\d+) seams cut;.*? ([0-9.]+) MB', reports['seams'])
    if not p or not s:
        raise SystemExit(f'ERROR: incomplete {name} closure report')
    edges = [line.strip().split('  ->  ', 1) for line in reports['seams'].splitlines() if '  ->  ' in line]
    classified = collections.Counter(owner(source) for source, target in edges)
    webcore = sum('WebCore' in source[:200] for source, target in edges)
    counts = dict(seams=int(s[1]), plain_mb=float(p[1]), after_cuts_mb=float(s[2]), webcore_seams=webcore, source_owners=dict(classified))
    print(f'G6 {name}: {s[1]} seams; {p[1]} MB plain closure; {s[2]} MB after cuts; {webcore} WebCore-sourced seams', flush=True)
    for key in ['textshape', 'imgcodec', 'G6 vocabulary', 'GPU/compositing', 'pixpaint internal', 'Skia internal']:
        print(f'  {key}: {classified[key]}', flush=True)
    return counts

forbidden = '|'.join(f'({r})' for r in [SKIA, GPU, TEXT, IMG])
# The private cache is shared across these eight invocations only, never across builds.
counts = {}
counts['paintlist'] = measure('paintlist', PL_ROOTS, forbidden, UP)
counts['gfxtypes'] = measure('gfxtypes', [r'^WebCore::(Color|FloatRect|IntRect|FloatRoundedRect|AffineTransform|TransformationMatrix|DestinationColorSpace|PreserveAspectRatio)::'], forbidden + r'|WebCore::(DisplayList::|GraphicsContext::)', UP)
pxroots = [r'^WebCore::GraphicsContextSkia::GraphicsContextSkia', r'^WebCore::ImageBufferSkiaUnacceleratedBackend::create', r'^WebCore::GraphicsContext::drawDisplayList', r'^WebCore::DisplayList::[A-Za-z]+::apply', r'^WebCore::PathSkia::create', r'^WebCore::[A-Za-z]+SkiaApplier::create', r'^WebCore::SkiaPaintBackend::']
counts['pixpaint'] = measure('pixpaint', pxroots, f'({GPU})|({IMG})', ','.join(d for d in UP.split(',') if d != 'ThirdParty/skia'))
counts['render-boundary'] = measure('render-boundary', [r'^WebCore::RenderLayer::paint\(', r'^WebCore::RenderView::paint\(', r'^WebCore::LocalFrameView::paint\('], SKIA, '')
rows = counts['render-boundary']['source_owners']
counts['render-boundary']['g6_rows'] = sum(rows.get(row, 0) for row in ['G6 vocabulary', 'GPU/compositing', 'pixpaint internal'])
print(f"G6 render-boundary G6 rows: {counts['render-boundary']['g6_rows']}")
failed = counts['paintlist']['seams'] or counts['paintlist']['plain_mb'] > 2.0 or counts['gfxtypes']['seams'] or counts['pixpaint']['webcore_seams']
(DEST / 'g6-counts.json').write_text(json.dumps(counts, indent=2) + '\n')
print('G6 link gate: ' + ('RED' if failed else 'GREEN'))
if failed and sys.argv[1] != '--report-only':
    sys.exit(1)
GATE
# Include isolation is independent of link reachability. Always report it, even
# when the link criteria are red, and preserve either failure in enforcement mode.
include_status=0
python3 scripts/g6-paint-includes.py "$@" || include_status=$?
if (( link_status )); then
    exit "$link_status"
fi
exit "$include_status"
