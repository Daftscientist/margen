#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Owners of the upper-layer headers that crates/svgdom vendors (PR #61 review, L3).

svgdom's translation units still include headers of rendering/ and layout/ for bodies that the DOM roots do not reach (the JS-binding-only methods of
SVGTextContentElement, SVGSVGElement and others), so the crate vendors them. That is an upward include dependency of G3's own sources: the cut is G3 SV's
work (D15, docs/cut/G3-design.md "Transitional paths left"), and each header has the package that owns it (docs/cut/G5-ownership.tsv; the three
headers that table does not list are recorded below), so the crate is not left depending on an unowned header.

  g3-svgdom-upper-headers.py --write   regenerate docs/cut/G3-svgdom-upper-headers.tsv from the files in crates/svgdom/native
  g3-svgdom-upper-headers.py --check   fail (exit 1) unless the table is exactly what --write would produce: every vendored rendering/, layout/ and stylecompose/ header has a row
                                       with an owner, and no row is stale. A header that enters (or leaves) the crate changes the table, so it cannot happen unrecorded.
"""
import csv
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CRATE = ROOT / 'crates/svgdom'
NATIVE_CORE = CRATE / 'native/Source/WebCore'
OWNERSHIP = ROOT / 'docs/cut/G5-ownership.tsv'
G4_OWNERSHIP = ROOT / 'docs/cut/G4-ownership.tsv'
TABLE = ROOT / 'docs/cut/G3-svgdom-upper-headers.tsv'
SVG_SOURCES = CRATE / 'native/sources.txt'

# Headers that G5-ownership.tsv does not list (they were added after it): their owner, with the reason.
EXTRA_OWNERS = {
    'rendering/RenderViewOf.h': ('G3', 'Z36 free-function accessor of the render layer (G3 Z2); moves with the render crate'),
    'rendering/anchors/G4AnchorScrollSnapshots.h': ('G4', 'anchor-positioning scroll snapshots of the style driver (G4 P11b)'),
    'rendering/stage/a1/RenderObjectStageState.h': ('A1', 'G5 stage state of RenderObject (G5 B1, stage path of A1)'),
}


def vendored_upper_headers():
    """The crate's rendering/, layout/ and stylecompose/ headers, relative to Source/WebCore."""
    out = []
    for top in ('rendering', 'layout', 'stylecompose'):
        out += [str(p.relative_to(NATIVE_CORE)) for p in (NATIVE_CORE / top).rglob('*.h')]
    return sorted(set(out))


def includers():
    """The svgdom sources that name each header in an #include directly (by path or basename)."""
    # sources.txt lines are crate-relative (native/Source/WebCore/svg/X.cpp); generated sources (native/generated/...) are not scanned.
    sources = [line.strip() for line in SVG_SOURCES.read_text().splitlines() if line.strip() and not line.startswith('#')]
    result = {}
    texts = {}
    for source in sources:
        path = CRATE / source
        if not path.is_relative_to(NATIVE_CORE) or not path.exists():
            continue
        texts[str(path.relative_to(NATIVE_CORE))] = path.read_text(errors='replace')
        header = path.with_suffix('.h')
        if header.exists():
            texts[str(header.relative_to(NATIVE_CORE))] = header.read_text(errors='replace')
    return texts, result


def build():
    owners = {}
    for row in csv.DictReader(OWNERSHIP.open(), delimiter='\t'):
        owners[row['path']] = row['owner']
    g4_owners = {}  # stylecompose/ headers are the compose layer above style/: their owner is the G4 package in G4-ownership.tsv (P5 for the used-value extractor)
    for line in G4_OWNERSHIP.read_text().splitlines():
        if line.startswith('#') or line.startswith('package'):
            continue
        parts = line.split('\t')
        if len(parts) >= 2 and parts[1].startswith('webkit/Source/WebCore/stylecompose/'):
            g4_owners[parts[1][len('webkit/Source/WebCore/'):]] = parts[0]
    texts, _ = includers()
    lines = ['header\towner\tincluded directly by\tcut owner\tnote']
    problems = []
    for header in vendored_upper_headers():
        base = header.rsplit('/', 1)[1]
        if header in g4_owners:
            owner, note = "G4 " + g4_owners[header].upper(), "docs/cut/G4-ownership.tsv (stylecompose/, a real package)"
        elif header in owners:
            owner, note = owners[header], 'docs/cut/G5-ownership.tsv'
            if not owner.startswith('G'):
                owner = 'G5 ' + owner.upper()  # a G5 package id (S1A, L2, ...); G2-R, G3 and G6 rows already name their gate
        elif header in EXTRA_OWNERS:
            owner, note = EXTRA_OWNERS[header]
        else:
            problems.append(f'{header}: no owner in G5-ownership.tsv and none recorded in EXTRA_OWNERS')
            continue
        needle = re.compile(r'#\s*include\s+[<"](?:[\w/]*/)?' + re.escape(base) + r'[>"]')
        users = sorted(name for name, text in texts.items() if needle.search(text))
        shown = ', '.join(users[:4]) + (f' (+{len(users) - 4})' if len(users) > 4 else '') if users else 'transitive'
        lines.append(f'{header}\t{owner}\t{shown}\tG3 SV\t{note}')
    return '\n'.join(lines) + '\n', problems


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else '--check'
    text, problems = build()
    count = text.count('\n') - 1
    if mode == '--write':
        TABLE.write_text(text)
        print(f'wrote {TABLE.relative_to(ROOT)}: {count} headers')
    elif mode == '--check':
        current = TABLE.read_text() if TABLE.exists() else ''
        if current != text:
            old, new = set(current.splitlines()), set(text.splitlines())
            for line in sorted(old - new):
                problems.append('stale or changed row: ' + line.split('\t')[0])
            for line in sorted(new - old):
                problems.append('missing or changed row: ' + line.split('\t')[0])
        for p in problems:
            print('ERROR:', p)
        print(f'G3 svgdom upper headers: {count} vendored rendering/ and layout/ headers, {len(problems)} problems')
        sys.exit(1 if problems else 0)
    else:
        sys.exit('usage: g3-svgdom-upper-headers.py [--write|--check]')


main()
