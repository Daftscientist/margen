#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Directory-level dependency structure of the built engine, from the section graph cached by symbol-closure.py.

Every function/data section is attributed to a source directory (class name -> header/source directory);
relocation edges between sections give directory -> directory dependency weights. Reports the strongly
connected components (the tangled core), and, for a proposed layering (docs/layers.txt), every edge that
points upward (a lower layer depending on a higher one), which is the work list for the extraction.

Usage: dir-deps.py --src webkit --cache build/closure/graph.pkl [--layers docs/layers.txt] [--depth 2] [--out DIR]
layers.txt: one layer per line, bottom first: "name: dirprefix dirprefix ..."; a directory belongs to the first layer
with a matching prefix (longest prefix wins across layers).
"""
import argparse
import collections
import importlib.util
import os
import pickle
import re
import subprocess
import sys

spec = importlib.util.spec_from_file_location('sc', os.path.join(os.path.dirname(__file__), 'symbol-closure.py'))
# symbol-closure.py runs main() at import; load only the helpers by exec of a trimmed copy
src = open(os.path.join(os.path.dirname(__file__), 'symbol-closure.py')).read().rsplit('\nmain()', 1)[0]
helpers = {}
exec(compile(src, 'symbol-closure-helpers', 'exec'), helpers)
demangle, group_of, build_dir_index = helpers['demangle'], helpers['group_of'], helpers['build_dir_index']


def tarjan(graph):
    index, low, onstack, stack, out, counter = {}, {}, set(), [], [], [0]
    sys.setrecursionlimit(100000)

    def visit(v):
        index[v] = low[v] = counter[0]
        counter[0] += 1
        stack.append(v)
        onstack.add(v)
        for w in graph.get(v, ()):
            if w not in index:
                visit(w)
                low[v] = min(low[v], low[w])
            elif w in onstack:
                low[v] = min(low[v], index[w])
        if low[v] == index[v]:
            comp = []
            while True:
                w = stack.pop()
                onstack.discard(w)
                comp.append(w)
                if w == v:
                    break
            out.append(comp)

    for v in list(graph):
        if v not in index:
            visit(v)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--src', required=True)
    ap.add_argument('--cache', required=True)
    ap.add_argument('--layers')
    ap.add_argument('--depth', type=int, default=2)
    ap.add_argument('--out', default=None)
    a = ap.parse_args()

    g = pickle.load(open(a.cache, 'rb'))
    name_list, defs, edges = g['name_list'], g['defs'], g['edges']
    node_size, node_name = g['node_size'], g['node_name']
    idx = build_dir_index(a.src)
    layers = []
    if a.layers:
        for line in open(a.layers):
            line = line.split('#')[0].strip()
            if not line:
                continue
            name, prefixes = line.split(':', 1)
            layers.append((name.strip(), prefixes.split()))
    # Preserve explicitly classified file stems before directory-depth aggregation.
    # Symbol ownership remains the same class-name heuristic as symbol-closure.py.
    file_prefixes = {}
    for _, prefixes in layers:
        for prefix in prefixes:
            base = os.path.join(a.src, 'Source', prefix)
            if any(os.path.isfile(base + suffix) for suffix in ('.h', '.cpp', '.mm')):
                stem = os.path.basename(prefix)
                if idx.get(stem) == os.path.dirname(prefix):
                    file_prefixes[stem] = prefix

    exact_idx = dict(idx)
    exact_idx.update({stem: '@file:' + prefix.replace('/', ':') for stem, prefix in file_prefixes.items()})

    def attributed_group(symbol):
        # group_of preserves non-WebCore index entries verbatim. A slash-free
        # marker survives group_of directory truncation and keeps file attribution intact without changing other tools.
        group = group_of(symbol, exact_idx)
        return group.removeprefix('@file:').replace(':', '/') if group.startswith('@file:') else group


    mang, keep = [], []
    for n, nm in enumerate(node_name):
        m = re.match(r'\.(?:text|rodata|data\.rel\.ro|data|bss|tbss|tdata)\.(?:unlikely\.|hot\.|startup\.)?(_Z.*)$', nm)
        if m:
            mang.append(m.group(1))
            keep.append(n)
    dem = demangle(mang)
    dirof = {}
    example = {}
    for n, d in zip(keep, dem):
        grp = attributed_group(d)
        if grp.startswith('?:'):
            grp = '?'
        parts = grp.split('/')
        dirof[n] = grp if grp in file_prefixes.values() else ('/'.join(parts[:max(a.depth, 1) + (1 if parts[0] == 'WebCore' else 0)]) if grp != '?' else '?')
        example[n] = d

    weight = collections.Counter()
    sample = {}
    for n, e in edges.items():
        da = dirof.get(n)
        if not da or da == '?':
            continue
        for r in e.tolist():
            t = r if r >= 0 else defs.get(~r)
            if t is None:
                continue
            db = dirof.get(t)
            if not db or db == '?' or db == da:
                continue
            weight[(da, db)] += 1
            sample.setdefault((da, db), (example[n][:90], example[t][:90]))

    if os.environ.get('SHOW_FROM'):
        for (x, y), w in sorted(weight.items(), key=lambda kv: -kv[1]):
            if x == os.environ['SHOW_FROM']:
                print('%s -> %s x%d  %s  ->  %s' % (x, y, w, sample[(x, y)][0], sample[(x, y)][1]))
        return
    dirs = sorted({d for pair in weight for d in pair})
    graph = collections.defaultdict(set)
    for (x, y) in weight:
        graph[x].add(y)
    comps = sorted(tarjan(graph), key=len, reverse=True)
    sizes = collections.Counter()
    for n, d in dirof.items():
        sizes[d] += int(node_size[n])
    lines = ['# Directory dependency structure (depth %d)' % a.depth, '',
             '%d directories, %d dependency pairs' % (len(dirs), len(weight)), '']
    lines.append('## Strongly connected components (size > 1)')
    for c in comps:
        if len(c) > 1:
            lines.append('- %d directories, %.1f MB: %s' % (len(c), sum(sizes[d] for d in c) / 1e6, ', '.join(sorted(c))))
    lines.append('')
    lines.append('## Directories by size (KB) with fan-out and fan-in (distinct directories)')
    fan_in = collections.Counter()
    for (x, y) in weight:
        fan_in[y] += 1
    for d, s in sizes.most_common(60):
        lines.append('- %-40s %8.0f KB  out %3d  in %3d' % (d, s / 1e3, len(graph.get(d, ())), fan_in[d]))

    if a.layers:
        def layer_of(d):
            best, bl = None, -1
            for li, (_, prefixes) in enumerate(layers):
                for p in prefixes:
                    if (d == p or d.startswith(p + '/')) and len(p) > bl:
                        best, bl = li, len(p)
            return best
        lines += ['', '## Upward edges (a lower layer depends on a higher one), heaviest first']
        up = []
        unassigned = collections.Counter()
        for (x, y), w in weight.items():
            lx, ly = layer_of(x), layer_of(y)
            if lx is None:
                unassigned[x] += 1
            if ly is None:
                unassigned[y] += 1
            if lx is not None and ly is not None and lx < ly:
                up.append((w, x, y, lx, ly))
        up.sort(reverse=True)
        lines.append('%d upward pairs, %d relocations total' % (len(up), sum(u[0] for u in up)))
        for w, x, y, lx, ly in up[:120]:
            s = sample[(x, y)]
            lines.append('- %s [%s] -> %s [%s]  x%d   e.g. %s  ->  %s' % (x, layers[lx][0], y, layers[ly][0], w, s[0], s[1]))
        if unassigned:
            lines += ['', '## Directories without a layer', ', '.join(sorted(unassigned))]
        # per-layer sizes
        ls = collections.Counter()
        for d, s in sizes.items():
            li = layer_of(d)
            ls['(unassigned)' if li is None else layers[li][0]] += s
        lines += ['', '## Size by layer (KB)'] + ['- %s: %.0f' % (k, v / 1e3) for k, v in ls.most_common()]
    text = '\n'.join(lines) + '\n'
    if a.out:
        os.makedirs(a.out, exist_ok=True)
        open(os.path.join(a.out, 'dir-deps.md'), 'w').write(text)
    print(text)


main()
