#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""G7 link closure (docs/cut/G7-design.md 1.1 and 5.1) over the engine archives and the Margen tool objects.

The graph is symbol-closure.py's (imported, never edited) over lib/libWebCore.a, libWTFGTK.a, libPAL.a,
libbmalloc.a plus the selected build tool objects (margen_snapshot in core; margen_drive in full) (G7's roots live
in Source/Margen). It is cached privately in build/closure/g7-graph.pkl and rebuilt whenever an input
object changed.

Two modes per component:
  own         lower-crate directories (dom, html, xml, svg, css, style, rendering, layout, animation,
              platform/**, WTF, std, bmalloc, PAL) are dead ends: reached, never expanded, never seams.
              Counts only G7's own couplings.
  transitive  nothing is stopped; seams that remain only through lower code belong to the lower gates.
Seams are found by repeatedly cutting the last edge of a shortest path to a forbidden symbol.

Usage: g7-closure.py [--build DIR] [--out DIR] [--components a,b,...]
Writes OUT/<component>-<mode>.{txt,json} and OUT/g7-link.json; prints a summary. Exit 2 on missing inputs.
"""
import argparse
import collections
import hashlib
import json
import multiprocessing
import os
import pickle
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ARCHIVES = ['lib/libWebCore.a', 'lib/libWTFGTK.a', 'lib/libPAL.a', 'lib/libbmalloc.a']
from g7_build import core_profile, tool_target, tool_objects
GRAPH_VERSION = 1


def load_symbol_closure():
    """symbol-closure.py's functions, without running its main()."""
    ns = {'__name__': 'symbol_closure'}
    code = (ROOT / 'scripts/symbol-closure.py').read_text().rsplit('\nmain()', 1)[0]
    exec(compile(code, 'symbol-closure.py', 'exec'), ns)
    return ns


SC = load_symbol_closure()

# ---- Regexes (docs/cut/G7-design.md 5.1; ~/briefs/g7-files/run.sh, run2.sh; G6's skia-rx and gpu-rx) ----
PFX = r'^(?:non-virtual thunk to |virtual thunk to |vtable for |typeinfo (?:name )?for |guard variable for |VTT for |construction vtable for )?(?:WTF::[A-Za-z]+<)?'
# pagerun classes: G1's PAGE regex without the accessibility alternatives, plus the loading runtime.
PAGERUN = PFX + r'WebCore::(?:Page|LocalFrame|RemoteFrame|Frame|LocalFrameView|RemoteFrameView|Chrome|ChromeClient|EmptyChromeClient|FrameLoader|DocumentLoader|LocalFrameLoaderClient|FrameLoaderClient|PolicyChecker|NavigationScheduler|CachedResourceLoader|ResourceLoader|SubresourceLoader|LoaderStrategy|PlatformStrategies|Editor|EventHandler|FrameSelection|DragCaretController|FocusController|PointerCaptureController|ScrollingCoordinator|AsyncScrollingCoordinator|ThreadedScrollingCoordinator|PageOverlayController|PageOverlay|LocalDOMWindow|DOMWindow|LocalFrameServices|FrameViewServices|PageRuntimeServicesProvider|DocumentEditingController|[A-Za-z]*EditCommand|TypingCommand|BackForwardController|BackForwardCache|HistoryController|ContextMenuController|DragController|UserInputBridge|PageConfiguration)(?:::|$|[ <>,])'
# accessibility classes (from accessibility/**, not the AX prefix); G3 C10's false positives are allowed.
AX = PFX + r'WebCore::(?:AXObjectCache|Accessibility(?!Role)[A-Za-z]*|AX(?!NotificationSink\b|Notifications\b)[A-Z][A-Za-z]*)(?:::|$|[ <>,])'
AX_ALLOW = r'^WebCore::AX[A-Za-z]+(Text|Label|Description|String)\('
MARGEN = PFX + r'Margen::'
MARGEN_NOSNAP = PFX + r'Margen::(?!Snapshot::|snapshotToJSON)'
SNAP = PFX + r'Margen::(?:Snapshot::|snapshotToJSON)'
SKIA = r'^(non-virtual thunk to |virtual thunk to |vtable for |typeinfo (name )?for |guard variable for |construction vtable for )?((WTF::[A-Za-z]+<)?(sk_sp<|Sk[A-Z]|SkSL::|skia|skgpu::|sktext::|skcms|skif::|SkSL|Gr[A-Z]|GrGL|SkJpeg|SkPng|SkWebp)|WebCore::(GraphicsContextSkia|ImageBufferSkia[A-Za-z]*|PathSkia|SkiaHarfBuzzFont[A-Za-z]*|Skia[A-Za-z]*|FontCascade::drawGlyphs|PlatformDisplay))'
GPU = r'^(non-virtual thunk to |virtual thunk to |vtable for |typeinfo (name )?for |guard variable for |construction vtable for )?((WTF::[A-Za-z]+<)?(Gr[A-Z]|skgpu::|GrGL)|WebCore::(PlatformDisplay|GLContext|GLFence|GLDisplay|ImageBufferSkiaAcceleratedBackend|SkiaPaintingEngine|SkiaCompositingLayer|SkiaGPUAtlas|SkiaReplayCanvas|SkiaRecordingResult|SkiaBackingStore|GraphicsLayer|TextureMapper|Coordinated|BitmapTexture|SkiaSerializedImageBuffer|DMABuf|GraphicsContextGL))'
LOWER = ('WebCore/dom,WebCore/html,WebCore/html/parser,WebCore/html/shadow,WebCore/xml,WebCore/svg,WebCore/css,'
         'WebCore/css/calc,WebCore/css/parser,WebCore/css/query,WebCore/css/values,WebCore/dom/cssom,WebCore/dom/cssom/typedom,'
         'WebCore/dom/cssom/typedom/color,WebCore/dom/cssom/typedom/numeric,WebCore/dom/cssom/typedom/transform,WebCore/dom/cssom/deprecated-cssom,WebCore/style,WebCore/rendering,WebCore/rendering/svg,WebCore/rendering/updating,'
         'WebCore/rendering/line,WebCore/rendering/style,WebCore/rendering/shapes,WebCore/rendering/mathml,WebCore/layout,'
         'WebCore/animation,WebCore/platform,WebCore/platform/graphics,WebCore/platform/network,WebCore/platform/text,'
         'WebCore/platform/gtk,WebCore/platform/glib,WebCore/platform/audio,WebCore/platform/mock,WebCore/platform/sql,'
         'WebCore/platform/xdg,WebCore/platform/unix,WebCore/platform/adwaita,WebCore/platform/margen,'
         'WebCore/platform/skia,WTF,std,bmalloc,PAL/pal').split(',')
FACADE_STOP = LOWER + ['WebCore/page', 'WebCore/loader', 'WebCore/editing', 'WebCore/accessibility',
                       'WebCore/history', 'WebCore/loader/cache']

PAGERUN_ROOTS = [r'^WebCore::Page::Page\(', r'^WebCore::LocalFrame::create', r'^WebCore::FrameLoader::load\(',
                 r'^WebCore::EventHandler::handleMousePressEvent\(', r'^WebCore::EventHandler::keyEvent\(',
                 r'^WebCore::EventHandler::handleWheelEvent\(', r'^WebCore::Editor::Command::execute\(',
                 r'^WebCore::FocusController::setFocusedElement\(', r'^WebCore::LocalFrameView::layout\(',
                 r'^WebCore::LocalFrameView::updateLayoutAndStyleIfNeededRecursive\(']
AXTREE_ROOTS = [r'^WebCore::AXObjectCache::getOrCreate\(', r'^WebCore::AXObjectCache::postNotification\(',
                r'^WebCore::AXObjectCache::rootObjectForFrame',
                r'^WebCore::AccessibilityObject::(roleValue|title|stringValue|press|setValue|children|accessibilityHitTest)\(',
                r'^WebCore::AccessibilityRenderObject::', r'^WebCore::AccessibilityNodeObject::', r'^WebCore::AXCoreObject::']
DOCSHOT_ROOTS = [r'^Margen::Snapshot::capture\(', r'^Margen::Snapshot::toFlatBuffer\(', r'^Margen::snapshotToJSON']
# The paint driver until LFV lands; LFV replaces these with the paint/compose entry points (paintDocument).
PAINTCOMPOSE_ROOTS = [r'^Margen::Page::paint\(']
# LocalFrameView::paint is inlined/not globally defined; Margen::Page::paint covers its entry.
FACADE_ROOTS = [r'^Margen::Engine::', r'^Margen::Page::']

# name: (roots, forbid regex, allow regex, modes); facade has its own two measurements.
COMPONENTS = {
    'pagerun': (PAGERUN_ROOTS, f'({AX})|({MARGEN})|({SKIA})|({GPU})', AX_ALLOW),
    'axtree': (AXTREE_ROOTS, f'({PAGERUN})|({MARGEN})|({SKIA})|({GPU})', None),
    'docshot': (DOCSHOT_ROOTS, f'({PAGERUN})|({AX})|({MARGEN_NOSNAP})|({SKIA})|({GPU})', AX_ALLOW),
    # Until LFV the paint driver is LocalFrameView::paint (pagerun), so pagerun and Margen are not forbidden yet
    # (design 1.1 "paint driver" row); LFV switches the roots to paint/compose and adds ({PAGERUN})|({MARGEN}).
    'paintcompose': (PAINTCOMPOSE_ROOTS, f'({AX})|({SKIA})|({GPU})', AX_ALLOW),
}


# G6 D3: these are textshape's font implementation classes, not the raster backend.
# Ownership snapshot below comes from G6's draft manifest; no broad Skia exemption.
TEXTSHAPE_CLASSES = {
    Path(line).stem for line in (ROOT / 'docs/cut/G7-textshape-backend-sources.txt').read_text().splitlines()
    if line and not line.startswith('#')
}
# Private implementation symbols in FontCache.cpp and SkiaHarfBuzzFont.cpp (G6 D3/S19).
TEXTSHAPE_CLASSES.update({'FontCacheThreadGlobalSlot', 'harfBuzzFontFunctions'})
SKIA_RX, GPU_RX = re.compile(SKIA), re.compile(GPU)
FONT_SKIA = re.compile(r'(?:^|<)(?:SkTypeface|SkFont(?:Mgr|StyleSet|Style|Arguments)?|SkData|SkString|SkStream[A-Za-z]*|SkMemoryStream)(?:::|[ <>,])')
FONT_BACKEND = re.compile(r'WebCore::(?:SkiaHarfBuzzFont(?:Cache)?|SkiaSystemFallbackFontCache)(?:::|[ <])')


def textshape_symbol(symbol):
    owner = re.search(r'WebCore::([A-Za-z0-9_]+)', symbol.split('(', 1)[0])
    return bool(owner and owner.group(1) in TEXTSHAPE_CLASSES)


def permitted_backend_edge(source, target):
    """Permit font internals and Skia-internal CPU edges, never an upper entry or GPU edge.

    Skia's font subsystem reaches its CPU glyph rasterizer (G6 D3). We keep traversing it,
    so GPU and other forbidden dependencies reached inside that subsystem still count.
    """
    if GPU_RX.search(target):
        return False
    source_skia = SKIA_RX.search(source) and not source.startswith('WebCore::')
    target_skia = SKIA_RX.search(target) and not target.startswith('WebCore::')
    return bool((textshape_symbol(source) and (FONT_BACKEND.search(target) or (target_skia and FONT_SKIA.search(target))))
                or (source_skia and target_skia))


OPTIONAL_ROOTS = {
    'pagerun': {r'^WebCore::LocalFrameView::layout\(': 'inherited/inline since G1; updateLayoutAndStyleIfNeededRecursive remains required'},
    'paintcompose': {r'^WebCore::LocalFrameView::paint\(': 'inline/not a global definition; Margen::Page::paint remains required'},
}

def required_roots(component, roots, core):
    roots = [r for r in roots if r not in OPTIONAL_ROOTS.get(component, {})]
    # Interaction entry points are disabled in core; all remaining expressions are required.
    if component == 'pagerun' and core:
        return [r for r in roots if not any(c in r for c in ('EventHandler::', 'Editor::', 'FocusController::'))]
    return roots


def inputs(build):
    missing = [a for a in ARCHIVES if not (build / a).is_file()]
    if missing:
        sys.exit(f'g7-closure: ERROR: missing archives in {build}: {", ".join(missing)} (build the Margen targets first)')
    margen = tool_objects(build)
    if not margen:
        sys.exit(f'g7-closure: ERROR: no Margen tool objects under {build} (build {tool_target(build)} first)')
    members = SC['thin_members'](str(build), ARCHIVES)
    if not members:
        sys.exit('g7-closure: ERROR: the archives have no members')
    return members + margen


def identity(paths):
    h = hashlib.sha256(str(GRAPH_VERSION).encode())
    for p in paths:
        st = os.stat(p)
        h.update(f'{os.path.realpath(p)}\0{st.st_size}\0{st.st_mtime_ns}\n'.encode())
    return h.hexdigest()


def load_graph(build, cache):
    paths = inputs(build)
    ident = identity(paths)
    if cache.is_file():
        try:
            with open(cache, 'rb') as f:
                stored = pickle.load(f)
            if stored.get('identity') == ident:
                return stored['graph'], ident, len(paths)
        except Exception:
            pass
    print(f'g7-closure: parsing {len(paths)} objects (graph cache {cache} is stale or absent)', file=sys.stderr)
    graph = SC['parse_objects'](paths)
    cache.parent.mkdir(parents=True, exist_ok=True)
    tmp = cache.with_suffix('.tmp')
    with open(tmp, 'wb') as f:
        pickle.dump({'identity': ident, 'graph': graph}, f)
    tmp.replace(cache)
    return graph, ident, len(paths)


G = {}  # shared with forked workers


def prepare(graph, src):
    idx = SC['build_dir_index'](src)
    SC['idx_global'] = idx
    node_name = graph['node_name']
    mang, ids = [], []
    for n, nm in enumerate(node_name):
        m = re.match(r'\.(?:text|rodata|data\.rel\.ro|data|bss|tbss|tdata)\.(?:unlikely\.|hot\.|startup\.)?(_Z.*)$', nm)
        if m:
            mang.append(m.group(1))
            ids.append(n)
    allnames = dict(zip(ids, SC['demangle'](mang)))
    defs = graph['defs']
    G.update(graph=graph, allnames=allnames,
             dgroup={n: SC['group_of'](d, idx) for n, d in allnames.items()},
             def_names=list(zip(list(defs), SC['demangle']([graph['name_list'][i] for i in defs]))))


def succ(n):
    e = G['graph']['edges'].get(n)
    if e is None:
        return ()
    defs = G['graph']['defs']
    return [t for r in e.tolist() if (t := (r if r >= 0 else defs.get(~r))) is not None]


def cls(d):
    d = re.sub(r'^(non-virtual thunk to |virtual thunk to |vtable for |typeinfo for |typeinfo name for |guard variable for )', '', d)
    m = re.search(r'(WebCore|Margen)::((?:Style|Layout|Snapshot)::)?([A-Za-z0-9_]+)', d)
    return (m.group(2) or '') + m.group(3) if m else d[:40]


def measure(job):
    """One component in one mode. Own mode: stop nodes are dead ends (never expanded, never seams)."""
    name, mode, roots_rx, forbid_rx, allow_rx, stop_dirs, cap = job
    graph, allnames, dgroup = G['graph'], G['allnames'], G['dgroup']
    node_size, node_name, defs = graph['node_size'], graph['node_name'], graph['defs']
    rx = [re.compile(r) for r in roots_rx]
    missing = [r.pattern for r in rx if not any(r.search(d) for _, d in G['def_names'])]
    if not rx or missing:
        return name, mode, {'error': 'missing required roots: ' + ' '.join(missing)}, ''
    roots = [defs[i] for i, d in G['def_names'] if any(r.search(d) for r in rx)]
    frx = re.compile(forbid_rx)
    arx = re.compile(allow_rx) if allow_rx else None
    sd = set(stop_dirs)
    forb, stop = set(), set()
    for n, d in allnames.items():
        if arx and arx.search(d):
            continue
        if frx.search(d):
            forb.add(n)
        elif dgroup[n] in sd:
            stop.add(n)
    forbidden_roots = [allnames.get(r, node_name[r]) for r in roots if r in forb]
    if forbidden_roots:
        return name, mode, {'error': 'forbidden roots: ' + '; '.join(forbidden_roots)}, ''
    seen = set(roots)
    st = list(roots)
    while st:
        n = st.pop()
        for t in succ(n):
            if t not in seen:
                seen.add(t)
                st.append(t)
    plain = sum(int(node_size[n]) for n in seen)
    banned, seams = set(), []
    start = [r for r in roots if r not in forb and r not in stop]
    while len(seams) < cap:
        parent = dict.fromkeys(start)
        q = collections.deque(start)
        hit = None
        while q and hit is None:
            n = q.popleft()
            if n in stop:
                continue
            for t in succ(n):
                if t in parent or (n, t) in banned:
                    continue
                if t in forb and not permitted_backend_edge(allnames.get(n, ''), allnames.get(t, '')):
                    hit = (n, t)
                    break
                parent[t] = n
                q.append(t)
        if hit is None:
            break
        banned.add(hit)
        seams.append(hit)
    seen2 = set(start)
    st = list(start)
    boundary = collections.Counter()
    while st:
        n = st.pop()
        if n in stop:
            boundary[dgroup.get(n, '?')] += 1
            continue
        for t in succ(n):
            if t in seen2 or (t in forb and not permitted_backend_edge(allnames.get(n, ''), allnames.get(t, ''))) or (n, t) in banned:
                continue
            seen2.add(t)
            st.append(t)
    after = sum(int(node_size[n]) for n in seen2 if n not in stop)
    label = lambda n: allnames.get(n, node_name[n])
    by = {
        'target_class': collections.Counter(cls(allnames.get(t, '?')) for s, t in seams),
        'source_class': collections.Counter(cls(allnames.get(s, '?')) for s, t in seams),
        'target_dir': collections.Counter(dgroup.get(t, '?') for s, t in seams),
        'source_dir': collections.Counter(dgroup.get(s, '?') for s, t in seams),
    }
    res = {'roots': len(roots), 'plain_mb': round(plain / 1e6, 2), 'seams': len(seams), 'capped': len(seams) >= cap,
           'after_cuts_mb': round(after / 1e6, 2), 'boundary_nodes': sum(boundary.values()),
           **{k: dict(v.most_common()) for k, v in by.items()},
           'seam_list': [[label(s)[:300], label(t)[:300], dgroup.get(s, '?')] for s, t in seams]}
    lines = [f'G7 {name} ({mode}): roots {len(roots)}; plain closure {plain / 1e6:.2f} MB; seams {len(seams)}'
             + (' (cap reached)' if res['capped'] else '')
             + f'; code after cuts {after / 1e6:.2f} MB; boundary (lower-crate) nodes reached {res["boundary_nodes"]}']
    for k, v in by.items():
        lines.append(f'seams by {k.replace("_", " ")}:')
        lines += [f'  {a:<48} {b}' for a, b in v.most_common(60)]
    if boundary:
        lines.append('boundary nodes by dir: ' + ', '.join(f'{a} {b}' for a, b in boundary.most_common(25)))
    lines.append('seams:')
    lines += [f'  {s}  ->  {t}' for s, t, _ in res['seam_list']]
    return name, mode, res, '\n'.join(lines) + '\n'


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--build', default=os.environ.get('BUILD_DIR', 'build/cut'))
    ap.add_argument('--out', default='build/closure/g7')
    ap.add_argument('--cache', default='build/closure/g7-graph.pkl')
    ap.add_argument('--components', default='pagerun,axtree,docshot,paintcompose,facade')
    a = ap.parse_args()
    build = (ROOT / a.build).resolve()
    out = ROOT / a.out
    out.mkdir(parents=True, exist_ok=True)
    graph, ident, nobj = load_graph(build, ROOT / a.cache)
    prepare(graph, str(ROOT / 'webkit'))
    wanted = a.components.split(',')
    jobs = []
    for name, (roots, forbid, allow) in COMPONENTS.items():
        roots = required_roots(name, roots, core_profile(build))
        if name in wanted:
            jobs.append((name, 'own', roots, forbid, allow, LOWER, 6000))
            jobs.append((name, 'transitive', roots, forbid, allow, [], 8000))
    if 'facade' in wanted:
        # Inventory: what the facade reaches directly in engine code (every engine directory is a boundary).
        jobs.append(('facade', 'inventory', FACADE_ROOTS, SNAP, None, FACADE_STOP, 6000))
        # GPU set in the closure (design 5.1: 0 in a build without the gpu feature).
        jobs.append(('facade', 'gpu', FACADE_ROOTS, GPU, None, [], 8000))
    unknown = set(wanted) - set(COMPONENTS) - {'facade'}
    if unknown:
        sys.exit(f'g7-closure: ERROR: unknown components {sorted(unknown)}')
    workers = max(1, min(int(os.environ.get('JOBS', '3')), len(jobs)))
    ctx = multiprocessing.get_context('fork')
    with ctx.Pool(workers) as pool:
        results = pool.map(measure, jobs, chunksize=1)
    head = subprocess.run(['git', '-C', str(ROOT), 'rev-parse', 'HEAD'], capture_output=True, text=True).stdout.strip()
    summary = {'head': head, 'build': str(build), 'graph_identity': ident, 'objects': nobj, 'components': {}}
    errors = []
    for name, mode, res, text in results:
        summary['components'].setdefault(name, {})[mode] = {k: v for k, v in res.items() if k != 'seam_list'}
        if 'error' in res:
            errors.append(f'{name} {mode}: {res["error"]}')
            continue
        (out / f'{name}-{mode}.txt').write_text(text)
        (out / f'{name}-{mode}.json').write_text(json.dumps(res, indent=1) + '\n')
    (out / 'g7-link.json').write_text(json.dumps(summary, indent=1) + '\n')
    print(f'G7 link closure: HEAD {head[:12]}, build {build}, {nobj} objects')
    for name, modes in summary['components'].items():
        for mode, r in modes.items():
            if 'error' in r:
                continue
            print(f'  {name:<13} {mode:<11} roots {r["roots"]:>4}  plain {r["plain_mb"]:6.2f} MB  seams {r["seams"]:>4}'
                  f'{"+" if r["capped"] else " "}  after cuts {r["after_cuts_mb"]:6.2f} MB')
    if errors:
        print('\n'.join('g7-closure: ERROR: ' + e for e in errors), file=sys.stderr)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
