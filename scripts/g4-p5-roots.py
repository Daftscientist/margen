#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""G4 P5 report-only tools (PR62 L5). Not wired into any gate.

  g4-p5-roots.py roots --before DIR --after DIR [--markdown FILE]
      Maps every root symbol of the pre-P5 census expression ^WebCore::Style::Extractor:: (build/closure/p5-before/graph.pkl) to its successor in the
      p5-after graph: the lower WebCore::Style::ComputedStyleSerializer:: member of the same name (a root of the edited expression), the upper
      WebCore::StyleCompose::StyleUsedValueExtractor:: member (a compose root, outside the lower expression), or the forwarding Style::Extractor
      itself (inheritance only, no out-of-line symbol).

  g4-p5-roots.py edges --before DIR --after DIR [--write]
      Re-derives {core,wider}-p5-exact-edges.json of each report directory from its {core,wider}-p5-edges.json (the P5-selected seam rows): the rows whose
      source or chain names Style::Extractor, PropertyExtractorAdaptor, *SharedAdaptor, ExtractorGenerated, extractCSSValue, extractSerialization,
      extractGridTemplate, extractFillLayerProperty or ComputedStyleSerializer, without the generic WTF KeyExtractor/IdentityExtractor template rows.
      It compares the result with the saved exact-edge file (exit 1 on any difference); --write replaces the saved file. These are diagnostic numbers
      (120/121 before, 2/2 after), not gate output: scripts/g4-gate.sh does not produce them.
"""
import argparse
import json
import pickle
import re
import sys
import types
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OLD = r'^WebCore::Style::Extractor::'
EDGE_SOURCE = re.compile(r'Style::Extractor|PropertyExtractorAdaptor|SharedAdaptor|ExtractorGenerated|extractCSSValue|extractSerialization|extractGridTemplate|extractFillLayerProperty|ComputedStyleSerializer')
EDGE_EXCLUDE = re.compile(r'KeyExtractor|IdentityExtractor')


def load_closure():
    closure = types.ModuleType('symbol_closure')
    text = (ROOT / 'scripts/symbol-closure.py').read_text()
    exec(compile(text.rsplit('\nmain()', 1)[0], 'scripts/symbol-closure.py', 'exec'), closure.__dict__)
    return closure


def defined_names(closure, directory):
    with (Path(directory) / 'graph.pkl').open('rb') as f:
        g = pickle.load(f)
    return closure.demangle([g['name_list'][i] for i in g['defs']])


def member(name, prefix):
    rest = name[len(prefix):]
    return re.sub(r'\(.*$', '', rest)  # the member name without its parameter list


def roots(args):
    closure = load_closure()
    before = [n for n in defined_names(closure, args.before) if re.search(OLD, n)]
    after = defined_names(closure, args.after)
    lower = {}
    upper = {}
    for n in after:
        if n.startswith('WebCore::Style::ComputedStyleSerializer::'):
            lower.setdefault(member(n, 'WebCore::Style::ComputedStyleSerializer::'), []).append(n)
        elif n.startswith('WebCore::StyleCompose::StyleUsedValueExtractor::'):
            upper.setdefault(member(n, 'WebCore::StyleCompose::StyleUsedValueExtractor::'), []).append(n)
    legacy_after = [n for n in after if re.search(OLD, n)]
    rows = ['| # | old root (p5-before, one row per defined symbol) | lower successor (root of the edited expression) | compose successor (outside the lower expression) |', '|---|---|---|---|']
    counts = {'lower': 0, 'compose': 0, 'both': 0, 'neither': 0}
    for i, n in enumerate(sorted(before), 1):
        short = n.removeprefix('WebCore::Style::')
        m = member(n, 'WebCore::Style::Extractor::')
        key = {'Extractor': 'StyleUsedValueExtractor', '~Extractor': '~StyleUsedValueExtractor'}.get(m, m)
        lo = 'Style::ComputedStyleSerializer::' + m if m in lower else None
        up = 'StyleCompose::StyleUsedValueExtractor::' + key if key in upper else None
        counts['both' if lo and up else 'lower' if lo else 'compose' if up else 'neither'] += 1
        if m == '~Extractor':
            up = 'implicit (inline destructor of the forwarding class, no out-of-line symbol)'
        rows.append(f'| {i} | `{short}` | {f"`{lo}`" if lo else "-"} | {f"`{up}`" if up and not up.startswith("implicit") else up or "-"} |')
    summary = (f'{len(before)} old root symbols in {Path(args.before).name} (the C1 and C2 constructor variants demangle to the same text); '
               f'{len(legacy_after)} symbols still match the old expression in {Path(args.after).name}; successors: '
               + ', '.join(f'{v} {k}' for k, v in counts.items())
               + f'; the lower successor expression matches {sum(len(v) for v in lower.values())} symbols in {Path(args.after).name}')
    out = '\n'.join(rows) + '\n\n' + summary + '\n'
    if args.markdown:
        Path(args.markdown).write_text(out)
    print(out)
    return 0


def exact(edges):
    def text(e):
        return e['source'] + ' ' + ' '.join(e['chain'])
    return [e for e in edges if EDGE_SOURCE.search(text(e)) and not EDGE_EXCLUDE.search(text(e))]


def edges(args):
    status = 0
    for d in (args.before, args.after):
        for scope in ('core', 'wider'):
            base = Path(d)
            all_edges = json.loads((base / f'{scope}-p5-edges.json').read_text())
            derived = exact(all_edges)
            saved_path = base / f'{scope}-p5-exact-edges.json'
            same = saved_path.exists() and json.loads(saved_path.read_text()) == derived
            print(f'{base.name} {scope}: {len(all_edges)} P5-selected rows -> {len(derived)} exact edges; saved file {"matches" if same else "DIFFERS or missing"}')
            if args.write:
                saved_path.write_text(json.dumps(derived, indent=2) + '\n')
            elif not same:
                status = 1
    return status


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    for name in ('roots', 'edges'):
        p = sub.add_parser(name)
        p.add_argument('--before', default='build/closure/p5-before')
        p.add_argument('--after', default='build/closure/p5-after')
        if name == 'roots':
            p.add_argument('--markdown')
        else:
            p.add_argument('--write', action='store_true')
    args = ap.parse_args()
    sys.exit(roots(args) if args.cmd == 'roots' else edges(args))


main()
