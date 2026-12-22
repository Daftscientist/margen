#!/usr/bin/env bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
python3 - "$@" <<'PY'
"""G4 closure audit. Never modifies the selected source or build tree.

The private output/cache is always in this checkout, including --census runs.
Stock core reproduces the approved census; corrected core and wider closure are
separate measurements. No STOP set or hypothetical-cut result can make GREEN.
"""
import argparse
import collections
import csv
import hashlib
import json
import os
from pathlib import Path
import pickle
import re
import subprocess
import sys
import tempfile
import types

root = Path.cwd()
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('--report-only', action='store_true')
ap.add_argument('--build', default=os.environ.get('BUILD_DIR', 'build/cut'))
ap.add_argument('--source', default=str(root))
ap.add_argument('--output', default='build/closure/g4')
ap.add_argument('--census', action='store_true', help='reproduce the preserved 498-seam tree; include results are archived separately')
a = ap.parse_args()
source = Path(a.source).resolve()
build = (root / a.build).resolve()
out = (root / a.output).resolve()
out.mkdir(parents=True, exist_ok=True)

def dump(name, data):
    (out / name).write_text(json.dumps(data, indent=2) + '\n')

def error(message):
    raise SystemExit('ERROR: ' + message)

def run(cmd, **kwargs):
    return subprocess.run(cmd, check=True, capture_output=True, text=True, **kwargs).stdout

# Load the shared graph reader (including ELF section flags) without executing
# its CLI; G4's classifier is intentionally local until
# the lead applies the generic repair to all gates with nonregression evidence.
closure = types.ModuleType('g4_symbol_closure')
text = (root / 'scripts/symbol-closure.py').read_text()
exec(compile(text.rsplit('\nmain()', 1)[0], 'scripts/symbol-closure.py', 'exec'), closure.__dict__)
config_text = (root / 'docs/cut/G4-design.md').read_text().split('## P0 reproducible census configuration', 1)[1]
config = json.loads(config_text.split('```json\n', 1)[1].split('```', 1)[0])
roots_rx = config['roots']
archives = [build / name for name in ['lib/libWebCore.a', 'lib/libWTFGTK.a', 'lib/libPAL.a', 'lib/libbmalloc.a']]
for archive in archives:
    if not archive.is_file() or archive.stat().st_size <= 8:
        error(f'missing/empty archive: {archive}')
if not (build / 'build.ninja').is_file():
    error('unconfigured build')
cache_text = (build / 'CMakeCache.txt').read_text()
if f'CMAKE_HOME_DIRECTORY:INTERNAL={source}/webkit' not in cache_text:
    error('configured source/build mismatch')
if a.census:
    if source != Path(config['repo']) or run(['git', '-C', str(source), 'rev-parse', 'HEAD']).strip() != config['head']:
        error('census must use the exact preserved source HEAD')
else:
    # A successful but stale build is not evidence. Dry-run only: never launch
    # compilers or touch a borrowed build while collecting reports.
    dry = run(['ninja', '-C', str(build), '-n', 'margen_render', 'margen_reftest', 'margen_features', 'margen_snapshot', 'margen_drive', 'margen_smoke'])
    (out / 'freshness.txt').write_text(dry)
    if 'no work to do' not in dry or re.search(r'^\[\d+/\d+\]', dry, re.M):
        error('selected tree is stale; finish the six-target build before measuring')
paths = closure.thin_members(str(build), [str(p.relative_to(build)) for p in archives])
if not paths or any(not Path(p).is_file() or not Path(p).stat().st_size for p in paths):
    error('archive has missing/empty native extraction inputs')
metadata = {'head': run(['git', '-C', str(source), 'rev-parse', 'HEAD']).strip(),
            'source': str(source), 'build': str(build), 'roots': roots_rx,
            'census': a.census, 'archives': {str(p): p.stat().st_mtime_ns for p in archives},
            'objects': {str(p): Path(p).stat().st_mtime_ns for p in paths},
            'manifests': {str(p): hashlib.sha256(p.read_bytes()).hexdigest()
                          for p in sorted((root / 'docs/cut').glob('G4-*-sources.txt'))}}
dump('inputs.json', metadata)
# Always rebuild the private graph from this build; no borrowed census cache.
g = closure.parse_objects(paths)
with (out / 'graph.pkl').open('wb') as f:
    pickle.dump(g, f)
print(f'G4 graph: {len(paths)} objects; {len(g["node_name"])} sections', flush=True)
names = dict(zip(g['defs'], closure.demangle([g['name_list'][i] for i in g['defs']])))
root_counts = {rx: sum(bool(re.search(rx, name)) for name in names.values()) for rx in roots_rx}
if any(not count for count in root_counts.values()):
    error(f'missing required root families: {root_counts}')
root_nodes = [g['defs'][i] for i, name in names.items() if any(re.search(rx, name) for rx in roots_rx)]
node_names = {}
for n, section in enumerate(g['node_name']):
    m = re.match(r'\.(?:text|rodata|data\.rel\.ro|data|bss|tbss|tdata)\.(?:unlikely\.|hot\.|startup\.)?(_Z.*)$', section)
    if m:
        node_names[n] = m[1]
node_names = dict(zip(node_names, closure.demangle(list(node_names.values()))))
# Preserve the historical mangled-only census independently of the strict gate.
legacy_nodes = set(node_names)
def section_names(graph, defined_names):
    labels = {}
    for n, section in enumerate(graph['node_name']):
        suffix = re.match(r'\.(?:text|rodata|data\.rel\.ro|data|bss|tbss|tdata)\.(?:unlikely\.|hot\.|startup\.)?(.+)$', section)
        labels[n] = suffix[1] if suffix else section
    for symbol_id, node in graph['defs'].items():
        labels[node] = defined_names[symbol_id]
    return labels
# Every graph node is an allocated ELF section, including C functions, local
# constants, unsuffixed sections and initializer arrays. None may escape auditing
# just because its name is not an Itanium C++ mangling.
node_names = {**section_names(g, names), **node_names}
idx = closure.build_dir_index(str(source / 'webkit'))
core = source / 'webkit/Source/WebCore'

# Map actual declarations, including local implementations whose class names do
# not have an eponymous file (NullDocumentEditing is one such example). Argument
# types and return types cannot override a known qualified function owner.
provenance = collections.defaultdict(set)
forward_provenance = collections.defaultdict(set)
namespaces = set()
for path in core.rglob('*'):
    if path.suffix not in {'.h', '.cpp', '.mm'}:
        continue
    namespaces.update(re.findall(r'\bnamespace\s+(?:WebCore::)?([A-Z]\w*)\s*\{', path.read_text(errors='replace')))
    for name in re.findall(r'\b(?:class|struct|enum\s+class)\s+(?:WEBCORE_EXPORT\s+)?([A-Za-z_]\w*)\s*(?:final\s*)?(?=[:{])', path.read_text(errors='replace')):
        provenance[name].add(path.parent.relative_to(source / 'webkit/Source').as_posix())
    for name in re.findall(r'^\s*(?:class|struct)\s+(?:WEBCORE_EXPORT\s+)?([A-Za-z_]\w*)\s*;', path.read_text(errors='replace'), re.M):
        forward_provenance[name].add(path.parent.relative_to(source / 'webkit/Source').as_posix())

def subgroup(directory):
    parts = directory.split('/')
    return '/'.join(parts[:3]) if len(parts) > 2 and parts[1] in {'platform', 'rendering', 'css', 'html'} else '/'.join(parts[:2])

def owner_prefix(symbol):
    """The qualified owner of a demangled symbol, without return type or parameters.

    Brackets are tracked as a stack ('<' only outside parentheses, so expression
    template arguments cannot unbalance it). The owner ends at the first top-level
    parameter list that is not a decltype(...) return type; operator() keeps its
    own parentheses, and a lambda belongs to its enclosing function. It starts
    after the last top-level space before that list (dropping the return type).
    """
    s = re.sub(r'^(?:non-virtual thunk to |virtual thunk to |vtable for |typeinfo (?:name )?for |guard variable for |construction vtable for |VTT for )', '', symbol)
    s = re.sub(r'\boperator ', 'operator~', s)
    stack = []
    end = len(s)
    spaces = []
    i = 0
    while i < len(s):
        ch = s[i]
        if ch == '<' and (not stack or stack[-1] != '(') and not s.endswith('operator', 0, i) and not s.endswith('operator<', 0, i):
            stack.append('<')
        elif ch == '>' and stack and stack[-1] == '<' and not s.endswith('operator', 0, i) and not s.endswith('-', 0, i):
            stack.pop()
        elif ch in '({':
            if ch == '(' and not stack:
                head = s[:i].rstrip()
                if head.endswith('operator') and s.startswith('()', i):
                    i += 2
                    continue
                if not head.endswith('decltype'):
                    end = i
                    break
            stack.append(ch)
        elif ch in ')}' and stack:
            while stack and stack[-1] == '<':
                stack.pop()
            if stack:
                stack.pop()
        elif ch == ' ' and not stack:
            spaces.append(i)
        i += 1
    cut = max([x + 1 for x in spaces if x < end], default=0)
    return s[cut:end].replace('operator~', 'operator ')

def object_group(node):
    """Directory of the TU that defines a section (unified bundles name their top directory)."""
    if node is None:
        return None
    path = Path(g['paths'][int(g['node_obj'][node])]).name
    m = re.match(r'UnifiedSource-(.+)-\d+\.cpp\.o$', path)
    if m:
        return None if m[1] == 'root' else 'WebCore/' + m[1]
    rel = str(g['paths'][int(g['node_obj'][node])])
    m = re.search(r'/WebCore\.dir/(.+)/[^/]+\.o$', rel)
    return subgroup('WebCore/' + m[1]) if m and '__' not in m[1] else None

def corrected(symbol, index=idx, node=None):
    # Unqualified symbols/sections have no C++ owner. The defining object is
    # authoritative, even if a C function happens to share a header basename.
    if '::' not in owner_prefix(symbol) and object_group(node):
        return object_group(node)
    group = corrected_owner(symbol, index)
    if '?' in group:
        # No class owner (a free function, or an undeclared template owner):
        # use the defining object's source directory, never an argument type.
        return object_group(node) or group
    return group

def corrected_owner(symbol, index=idx):
    prefix = owner_prefix(symbol)
    qualified = re.findall(r'(?:WebCore|PAL|Margen)::[A-Za-z_~]\w*(?:::[A-Za-z_~]\w*)*', prefix)
    if not qualified:
        return closure.group_of(prefix, index)
    # A direct WebCore owner wins over types nested in its template arguments.
    q = qualified[0]
    tokens = q.split('::')
    ns = tokens[1] if len(tokens) > 1 else ''
    if ns in {'Style', 'CSS', 'MQ', 'CQ', 'Layout', 'LayoutIntegration', 'InlineDisplay', 'InlineIterator', 'StyleCompose'}:
        if ns == 'Style':
            token = tokens[2] if len(tokens) > 2 else ''
            # Style-prefixed headers are authoritative over bare-name collisions.
            if 'Style'+token in index:
                return subgroup(index['Style'+token])
            return 'WebCore/style'
        return {'CSS':'WebCore/css', 'MQ':'WebCore/css', 'CQ':'WebCore/style',
                'StyleCompose':'WebCore/compose'}.get(ns, 'WebCore/layout')
    declarations = provenance.get(ns, set())
    groups = {subgroup(d) for d in declarations}
    if len(groups) == 1:
        return next(iter(groups))
    if not groups:
        # Opaque marker types (e.g. identifier generator tags) are only ever
        # forward-declared; attribute them when every declaration agrees.
        groups = {subgroup(d) for d in forward_provenance.get(ns, set())}
        if len(groups) == 1:
            return next(iter(groups))
    return closure.group_of(q, index)

# The graphics identity marker under whichever name the measured source declares
# (the census tree predates the P0 rename).
MARKER = 'GraphicsResourceIdentifierType' if 'GraphicsResourceIdentifierType' in forward_provenance else 'RenderingResourceIdentifierType'
cases = {
 'WebCore::Style::CSSValueConversion<WebCore::Style::LineWidth>::operator()(int)': 'WebCore/style',
 'WTF::ObjectIdentifierGeneric<WebCore::'+MARKER+', WTF::ObjectIdentifierThreadSafeAccessTraits<unsigned long>, unsigned long, (WTF::SupportsObjectIdentifierNullState)1>::generate()': 'WebCore/platform/graphics',
 'void WTF::RefCountHeader::derefSlowCase<WebCore::RenderLayer>(WebCore::RenderLayer const*)': 'WebCore/rendering',
 'WebCore::Style::LineWidth::value() const': 'WebCore/style',
 'WebCore::NullDocumentEditing::setCaretRect(WebCore::RenderBox const&)': 'WebCore/dom',
 'WebCore::RenderBox::setStyle(WebCore::Style::ComputedStyle const&)': 'WebCore/rendering',
 'vtable for WebCore::RenderBox': 'WebCore/rendering',
 'non-virtual thunk to WebCore::RenderBox::paint()': 'WebCore/rendering',
 'WebCore::StyleCompose::StylePipeline::resolve()': 'WebCore/compose',
 'WebCore::Layout::BlockFormattingContext::layout()': 'WebCore/layout',
}
prefix_cases = {
 'decltype(auto) WebCore::Style::Foo::bar<WebCore::RenderBox>(int)': 'WebCore::Style::Foo::bar<WebCore::RenderBox>',
 'WebCore::Style::Foo::operator()(WebCore::RenderBox const&) const': 'WebCore::Style::Foo::operator()',
 'void WTF::RefCountHeader::derefSlowCase<WebCore::RenderLayer>(WebCore::RenderLayer const*)': 'WTF::RefCountHeader::derefSlowCase<WebCore::RenderLayer>',
 'vtable for WebCore::RenderBox': 'WebCore::RenderBox',
 'WebCore::Style::Scope::resolver()::{lambda(int)#1}::operator()(int) const': 'WebCore::Style::Scope::resolver',
 'decltype (makeSimpleRangeHelper(makeBoundaryPointHelper((std::forward<WebCore::Position>)({parm#1})))) WebCore::makeSimpleRange<WebCore::Position>(WebCore::Position&&)': 'WebCore::makeSimpleRange<WebCore::Position>',
 'WebCore::Style::InsetEdgeSharedAdaptor<(WebCore::CSSPropertyID)439>::computedValue<int>(WebCore::Style::InsetEdge const&) const::{lambda(auto:1&&)#1}::operator()<int>(int&&) const': 'WebCore::Style::InsetEdgeSharedAdaptor<(WebCore::CSSPropertyID)439>::computedValue<int>',
 'WebCore::Foo::operator bool() const': 'WebCore::Foo::operator bool',
 'bool WebCore::operator==(WebCore::A const&, WebCore::A const&)': 'WebCore::operator==',
}
for symbol, expected in prefix_cases.items():
    if owner_prefix(symbol) != expected:
        error(f'owner prefix case {symbol}: {owner_prefix(symbol)} != {expected}')
for symbol, expected in cases.items():
    actual = corrected(symbol)
    if actual != expected:
        error(f'classifier case {symbol}: {actual} != {expected}')
dump('classifier-cases.json', cases)
# Enumerate every current rendering subgroup from the actual classifier index.
# Prefix enforcement below also catches future directories without an allowlist.
all_groups = sorted({subgroup(v) for v in idx.values()})
core_dirs = [v for v in all_groups if v == 'WebCore/layout' or v.startswith('WebCore/rendering')]
dump('directory-groups.json', {'all': all_groups, 'render_layout': core_dirs})

core_rx = re.compile(config['forbidden_regex'])
stock_dirs = config['forbidden_dirs'].split(',')

def is_render_group(group):
    return group == 'WebCore/layout' or group.startswith('WebCore/layout/') or group == 'WebCore/rendering' or group.startswith('WebCore/rendering/')

# Owner matching covers class metadata (no :: suffix) and template arguments of
# the owner; only the owner prefix is examined, never function argument types.
# A WebCore class is a render/layout owner by declaration provenance (where the
# class is declared), not by its spelling: RenderingResource and the graphics
# identifier marker are platform/graphics. An undeclared Render* name stays
# forbidden (fail closed).
RENDER_NAMESPACES = {'Layout', 'LayoutIntegration', 'InlineDisplay', 'InlineIterator'}
RENDER_RUNTIME_CLASSES = {'LocalFrameViewBase', 'FrameView', 'LocalFrameViewLayoutContext'}

def render_class(token):
    if token in RENDER_NAMESPACES or token in RENDER_RUNTIME_CLASSES:
        return True
    if token in namespaces:
        return False  # e.g. WebCore::Style::...; its classes are attributed by corrected()
    groups = {subgroup(d) for d in provenance.get(token, ())}
    if groups:
        return any(is_render_group(g) for g in groups)
    groups = {subgroup(d) for d in forward_provenance.get(token, ())}
    if len(groups) == 1:
        return is_render_group(next(iter(groups)))
    return token.startswith('Render')

def render_owner(prefix):
    return any(render_class(t) for t in re.findall(r'(?<![A-Za-z0-9_:])WebCore::([A-Za-z_]\w*)', prefix))

forbidden_cases = {
 'WebCore::Style::LineWidth::value() const': False,
 'WebCore::NullDocumentEditing::setCaretRect(WebCore::RenderBox const&)': False,
 'void WTF::ThreadSafeWeakPtrControlBlock::strongDeref<WebCore::RenderingResource, (WTF::DestructionThread)0>() const': False,
 'WTF::ObjectIdentifierGeneric<WebCore::'+MARKER+', WTF::ObjectIdentifierThreadSafeAccessTraits<unsigned long>, unsigned long, (WTF::SupportsObjectIdentifierNullState)1>::generate()': False,
 'WebCore::Style::Adjuster::adjust(WebCore::Style::ComputedStyle&) const': False,
 'vtable for WebCore::RenderBox': True,
 'void WTF::RefCountHeader::derefSlowCase<WebCore::RenderLayer>(WebCore::RenderLayer const*)': True,
 'WebCore::Layout::BlockFormattingContext::layout()': True,
 'WebCore::LocalFrameViewLayoutContext::layout()': True,
 'WebCore::HitTestResult::~HitTestResult()': True,
}
runtime_owner = re.compile(r'WebCore::(?:Page|LocalFrame|RemoteFrame|Frame|LocalFrameView|RemoteFrameView|Chrome|ChromeClient|FrameLoader|DocumentLoader|CachedResourceLoader|ResourceLoader|SubresourceLoader|LoaderStrategy|PlatformStrategies|Editor|EventHandler|FrameSelection|DragCaretController|FocusController|PointerCaptureController|AXObjectCache|Accessibility[A-Za-z0-9_]*|ScrollingCoordinator|LocalDOMWindow|DOMWindow|DocumentEditingController|[A-Za-z]*EditCommand|KeyframeEffect|KeyframeEffectStack|WebAnimation|DocumentTimeline|AnimationTimeline|ScrollTimeline|ViewTimeline)(?=::|[< >,]|$)')

def classify(name, mode, node=None):
    if mode == 'stock':
        # The approved census classifier, byte-for-byte: reproduces 498 seams.
        return bool(core_rx.search(name)) or closure.group_of(name, idx) in stock_dirs
    if mode == 'corrected':
        # Same forbidden definition as stock; only owner attribution is repaired.
        return bool(core_rx.search(name)) or corrected(name, node=node) in stock_dirs
    group = corrected(name, node=node)
    prefix = owner_prefix(name)
    render = is_render_group(group) or render_owner(prefix)
    if mode == 'core':
        return render
    return render or bool(runtime_owner.search(prefix)) or group in {'WebCore/page','WebCore/editing','WebCore/accessibility','WebCore/history','WebCore/animation','WebCore/compose','WebCore/stylecompose'} or (group == 'WebCore/loader' and not 'Cached' in prefix and not 'MemoryCache' in prefix)

for symbol, expected in forbidden_cases.items():
    if classify(symbol, 'core') != expected:
        error(f'forbidden-owner case {symbol}: {not expected} != {expected}')
dump('forbidden-cases.json', forbidden_cases)

def forbidden(n, mode):
    return classify(node_names.get(n, ''), mode, n)

# Do not exclude loader/cache by class spelling: prefer source provenance, then
# identify runtime implementations via the full G1 runtime owner expression.
# No graph STOP boundary exists; every resource/DOM path remains traversable.
def target_nodes(n):
    for raw in g['edges'].get(n, []):
        raw = int(raw)
        t = raw if raw >= 0 else g['defs'].get(~raw)
        if t is not None:
            yield t

seen = set()
stack = list(root_nodes)
pulled_objects = set()
unresolved = set()
while stack:
    n = stack.pop()
    if n in seen:
        continue
    seen.add(n)
    obj = int(g['node_obj'][n])
    if obj not in pulled_objects:
        pulled_objects.add(obj)
        stack.extend(g['obj_init'].get(obj, []))
    for raw in g['edges'].get(n, []):
        raw = int(raw)
        t = raw if raw >= 0 else g['defs'].get(~raw)
        if t is None:
            unresolved.add(g['name_list'][~raw])
        else:
            stack.append(t)
plain_bytes = sum(int(g['node_size'][n]) for n in seen)
dump('plain.json', {'roots': root_counts, 'sections':len(seen), 'bytes':plain_bytes, 'external':sorted(unresolved)})

# Boundary seams. The shared tool cuts repeated shortest paths until no forbidden
# node is reachable. Forbidden nodes are never traversed, so the reachable allowed
# set never changes and that loop emits exactly the frontier edges (allowed
# reachable node -> forbidden node), each with a shortest chain. One BFS computes
# the same set; on the stock classifier both are computed and must agree. The
# shared tool's 6,000-seam cap is recorded, but a complete exact report beyond it
# is not an incomplete one.
SEAM_CAP = 6000

def label(n):
    return node_names.get(n, g['node_name'][n])

def iterative_seams(bad):
    banned = set()
    cuts = []
    while len(cuts) < SEAM_CAP:
        parent = {r: None for r in root_nodes if r not in bad}
        queue = collections.deque(parent)
        hit = None
        while queue and hit is None:
            n = queue.popleft()
            for t in target_nodes(n):
                if t in parent or (n, t) in banned:
                    continue
                if t in bad:
                    hit = (n, t)
                    break
                parent[t] = n
                queue.append(t)
        if hit is None:
            return banned
        banned.add(hit)
    error(f'stock exhausted the {SEAM_CAP}-seam cap')

# Only unnamed, non-executable data may inherit its same-object referrers'
# classification. This keeps COMDAT WTF literal pools from being blamed on the
# upper object that happens to instantiate them. Every referrer must be forbidden
# (greatest fixed point); without a referrer, object provenance decides.
# Executable sections ALWAYS keep their own classification, including local
# implementations in unsuffixed .text, .text.* or misleading data-like names.
# Named data (vtables, constants, etc.) also keeps its own classification.
OWNERLESS_DATA_SECTION = re.compile(r'(?:str\d+\.\d+|cst\d+|\.L.*|\.(?:rodata|data\.rel\.ro|data|bss|tbss|tdata)(?:\.(?:unlikely|hot|startup))?\.?)')

def ownerless_data(n, defined):
    return (n not in defined
            and not int(g['node_flags'][n]) & closure.SHF_EXECINSTR
            and OWNERLESS_DATA_SECTION.fullmatch(node_names.get(n, '')))

def bad_set(mode):
    if mode in {'stock', 'corrected'}:
        return {n for n in legacy_nodes if forbidden(n, mode)}
    defined = set(g['defs'].values())
    referrers = collections.defaultdict(set)
    for n, raws in g['edges'].items():
        for raw in raws:
            raw = int(raw)
            if raw >= 0 and raw not in defined and int(g['node_obj'][raw]) == int(g['node_obj'][n]):
                referrers[raw].add(n)
    bad = {n for n in range(len(g['node_name'])) if forbidden(n, mode)}
    changed = True
    while changed:
        changed = False
        for n in [n for n in bad if referrers.get(n) and ownerless_data(n, defined)]:
            if not referrers[n] <= bad:
                bad.discard(n)
                changed = True
    return bad

def seams(mode):
    bad = bad_set(mode)
    bad_roots = sorted(set(root_nodes) & bad)
    parent = {r: None for r in root_nodes if r not in bad}
    queue = collections.deque(parent)
    frontier = []
    frontier_seen = set()
    while queue:
        n = queue.popleft()
        for t in target_nodes(n):
            if t in bad:
                if (n, t) not in frontier_seen:
                    frontier_seen.add((n, t))
                    frontier.append((n, t))
                continue
            if t not in parent:
                parent[t] = n
                queue.append(t)
    if mode == 'stock' and iterative_seams(bad) != frontier_seen:
        error('one-pass frontier disagrees with the shared iterative seam algorithm')
    cuts = []
    for n, t in frontier:
        chain = [t, n]
        p_ = parent[n]
        while p_ is not None:
            chain.append(p_)
            p_ = parent[p_]
        cuts.append({'source': label(n), 'target': label(t),
                     'source_group': corrected(node_names.get(n, ''), node=n),
                     'target_group': corrected(node_names.get(t, ''), node=t),
                     'attribution': ['object' if '?' in corrected_owner(node_names.get(x, '')) and object_group(x) else 'owner' for x in (n, t)],
                     'chain': [label(x) for x in reversed(chain)]})
    reachable_bad = seen & bad
    unknown = [row for row in cuts if '?' in row['source_group'] or '?' in row['target_group']]
    data = {'seams': len(cuts), 'exceeds_shared_tool_cap': len(cuts) > SEAM_CAP, 'edges': cuts,
            'by_source': dict(collections.Counter(row['source_group'] for row in cuts)),
            'by_target': dict(collections.Counter(row['target_group'] for row in cuts)),
            'distinct_targets': len({t for _, t in frontier}),
            'unknown_owner_edges': unknown,
            'object_attributed_edges': sum('object' in row['attribution'] for row in cuts),
            'forbidden_roots': [label(n) for n in bad_roots],
            'reachable_forbidden_sections': len(reachable_bad)}
    dump(mode + '.json', data)
    print(f'G4 {mode}: {len(cuts)} seams ({data["distinct_targets"]} distinct targets); {len(unknown)} unknown-owner edges; {data["object_attributed_edges"]} object-attributed; {len(reachable_bad)} forbidden reachable sections', flush=True)
    return data

# Real C ELF graph regression: a lower root reaches a scalar-returning upper
# thunk with no subsequent C++ call. Also exercise an unsuffixed local constant
# reached from that thunk, for which there is no exported symbol name. Local
# executable sections must stay forbidden even when a WTF-owned caller is allowed.
def check_c_linkage_graph():
    global g, names, node_names, root_nodes, seen, out, legacy_nodes
    saved = g, names, node_names, root_nodes, seen, out, legacy_nodes
    reports = {}
    try:
        with tempfile.TemporaryDirectory(prefix='g4-c-linkage-', dir=out) as tmp:
            base = Path(tmp)
            objects = []
            # wtf.cpp: a WTF-owned C++ function whose definition the graph takes
            # from a rendering object (as with a COMDAT template), with a merged
            # string pool. Neither the function nor its pool is upper implementation.
            fixtures = {
                ('style', 'adapter.c'): 'extern int margen_render_metric(void); extern int margen_compose_metric(void); extern const char* margen_wtf_name(int); int lower_root(void) { return margen_render_metric() + margen_compose_metric() + (margen_wtf_name(1) != 0); }',
                ('rendering', 'adapter.c'): 'int margen_render_metric(void) { return 7; }',
                ('style', 'executable.cpp'): 'namespace WTF { int lower_entry(); } int lower_exec_root() { return WTF::lower_entry(); }',
                ('rendering', 'executable.cpp'): '''
                    static __attribute__((noinline,section(".text"))) int upper_helper() { return 7; }
                    static __attribute__((noinline,section(".text.anonymous"))) int suffixed_helper() { return 11; }
                    static __attribute__((noinline,section(".rodata.exec"))) int misleading_helper() { return 13; }
                    static __attribute__((noinline,section(".Lexec"))) int local_named_helper() { return 17; }
                    namespace WTF { int lower_entry() { return upper_helper() + suffixed_helper() + misleading_helper() + local_named_helper(); } }
                ''',
                ('rendering', 'wtf.cpp'): 'namespace WTF { const char* name(int i) { return i ? "alpha-pool" : "beta-pool"; } } extern "C" const char* margen_wtf_name(int i); const char* margen_wtf_name(int i) { return WTF::name(i); }',
                ('stylecompose', 'adapter.c'): 'static volatile const int metric = 3; int margen_compose_metric(void) { return metric; }',
            }
            # The configured tree's own C++ compiler (the host cc may lack C++).
            cxx = re.search(r'^CMAKE_CXX_COMPILER:[A-Z]+=(.+)$', cache_text, re.M)[1]
            for (directory, filename), code in fixtures.items():
                target = base / 'WebCore.dir' / directory / (filename + '.o')
                target.parent.mkdir(parents=True, exist_ok=True)
                source_file = target.with_suffix('')
                source_file.write_text(code)
                run([cxx if filename.endswith('.cpp') else 'cc', '-O0', '-ffunction-sections', '-fdata-sections', '-c', str(source_file), '-o', str(target)])
                objects.append(str(target))
            g = closure.parse_objects(objects)
            names = dict(zip(g['defs'], closure.demangle([g['name_list'][i] for i in g['defs']])))
            node_names = section_names(g, names)
            legacy_nodes = set()
            root_nodes = [n for i,n in g['defs'].items() if names[i] in {'lower_root', 'lower_exec_root()'}]
            seen = set(root_nodes)
            stack = list(root_nodes)
            while stack:
                for target in target_nodes(stack.pop()):
                    if target not in seen:
                        seen.add(target)
                        stack.append(target)
            out = base
            reports = {mode:seams(mode) for mode in ['stock','core','wider']}
            assert reports['stock']['seams'] == 0
            # margen_wtf_name is C linkage in a rendering object: forbidden.
            executable_sections = {'.text', '.text.anonymous', '.rodata.exec', '.Lexec'}
            assert {row['target'] for row in reports['core']['edges']} == {'margen_render_metric', 'margen_wtf_name', '.text', 'anonymous', 'exec', '.Lexec'}
            assert {row['target'] for row in reports['wider']['edges']} == {'margen_render_metric', 'margen_compose_metric', 'margen_wtf_name', '.text', 'anonymous', 'exec', '.Lexec'}
            wider_bad = bad_set('wider')
            defined = set(g['defs'].values())
            executable = [n for n in seen if g['node_name'][n] in executable_sections]
            assert len(executable) == 4
            assert all(int(g['node_flags'][n]) & closure.SHF_EXECINSTR for n in executable)
            assert all(n not in defined and object_group(n) == 'WebCore/rendering' for n in executable)
            assert all(n in bad_set(mode) for mode in ('core', 'wider') for n in executable)
            lower_entry = [n for i, n in g['defs'].items() if names[i] == 'WTF::lower_entry()']
            assert len(lower_entry) == 1 and lower_entry[0] not in wider_bad
            assert set(target_nodes(lower_entry[0])) == set(executable)
            # The volatile local data lives in an allocated data section without a
            # def; its only referrer is the upper C thunk, so it stays forbidden.
            anonymous_upper = [n for n in seen if n not in defined and object_group(n) == 'WebCore/stylecompose']
            assert anonymous_upper and all(n in wider_bad for n in anonymous_upper)
            # WTF::name and its string pool are not upper implementation, although
            # they live in a rendering object.
            wtf = [n for i, n in g['defs'].items() if names[i] == 'WTF::name(int)']
            assert len(wtf) == 1 and wtf[0] not in wider_bad
            pools = [n for n in target_nodes(wtf[0]) if n not in defined]
            assert pools and not any(n in wider_bad for n in pools)
    finally:
        g, names, node_names, root_nodes, seen, out, legacy_nodes = saved
    dump('c-linkage-cases.json', reports)

check_c_linkage_graph()
results = {mode:seams(mode) for mode in ['stock','corrected','core','wider']}
if a.census and results['stock']['seams'] != 498:
    error('stock classifier census did not reproduce 498 seams')
# Positive upper audit: never substitute these roots into cssstyle's root set.
compose_roots = [name for name in names.values() if re.search(r'^WebCore::(?:Style::TreeResolver::|RenderTreeUpdater::|StyleCompose::)', name)]
dump('compose-roots.json', compose_roots)
if not compose_roots:
    error('empty compose audit')
includes = None
if not a.census:
    log = run([sys.executable,'scripts/g4-style-includes.py','--report-only','--output',str(out/'includes.json')], env={**os.environ,'BUILD_DIR':str(build)})
    (out/'includes.txt').write_text(log)
    print(log.splitlines()[-1], flush=True)
    includes = json.loads((out/'includes.json').read_text())
# P12's isolated binary and integrated compose fixture are mandatory final
# evidence, not inferred from integrated engine success or a cached executable.
failures = []
if results['core']['seams'] or results['core']['reachable_forbidden_sections']:
    failures.append('forbidden render/layout closure remains (core)')
if results['wider']['seams'] or results['wider']['reachable_forbidden_sections']:
    failures.append('forbidden implementation closure remains')
if results['wider']['unknown_owner_edges']:
    failures.append('unresolved owner chains remain; see wider.json')
if includes is None or includes['violations']:
    failures.append('forbidden transitive includes remain or census-only run')
failures.extend(['P12 cssstyle ABI/root correspondence and real isolation not finalized',
                 'Z integrated compose fixture and fresh parity evidence required'])
counts = {'head':metadata['head'], 'source':str(source), 'build':str(build),
          'plain_bytes':plain_bytes, 'root_matches':root_counts,
          'matched_roots':len(root_nodes),
          'measurements':{k:{key:value for key,value in v.items() if key != 'edges'} for k,v in results.items()},
          'includes':includes, 'compose_root_count':len(compose_roots),
          'isolation':'P12 pending; no isolated cssstyle crate/binary exists at P0',
          'parity':'record actual six-target/quick/full logs; never inferred by gate',
          'status':'RED' if failures else 'GREEN', 'failures':failures}
dump('g4-counts.json', counts)
print(f'G4 plain closure: {plain_bytes} bytes; {len(root_nodes)} matching roots')
print('G4 gate: '+counts['status'])
for failure in failures:
    print('  '+failure)
if failures and not a.report_only:
    sys.exit(1)
PY
