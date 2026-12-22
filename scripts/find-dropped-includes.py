#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""M7 helper: list includes in kept WebCore files that name a header living only in a dropped directory.

Usage: scripts/find-dropped-includes.py [--by-includer] [--generated]
Reads the DROP/KEEP lists from scripts/strip-lists.py. Prints, for every header that exists only under dropped
paths, the kept files that include it. With --generated, also lists includes of generated JS*.h headers.
"""
import importlib.util
import os
import re
import sys
from collections import defaultdict

ROOT = 'webkit/Source/WebCore'
spec = importlib.util.spec_from_file_location('strip_lists', 'scripts/strip-lists.py')
strip = importlib.util.module_from_spec(spec)
spec.loader.exec_module(strip)

INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.M)


def is_dropped(rel):
    return strip.dropped(rel)


def main():
    by_includer = '--by-includer' in sys.argv
    show_generated = '--generated' in sys.argv
    by_name = defaultdict(list)  # basename -> [relative paths]
    kept_files = []
    for base, dirs, files in os.walk(ROOT):
        rel_base = os.path.relpath(base, ROOT)
        if rel_base.startswith(('PAL', 'Resources', 'Scripts', 'SaferCPPExpectations')):
            continue
        for f in files:
            rel = os.path.normpath(os.path.join(rel_base, f))
            by_name[f].append(rel)
            if f.endswith(('.h', '.cpp', '.mm', '.c', '.inl')) and not is_dropped(rel):
                kept_files.append(rel)

    result = defaultdict(set)   # dropped header -> includers
    generated = defaultdict(set)
    for rel in kept_files:
        try:
            text = open(os.path.join(ROOT, rel), errors='replace').read()
        except OSError:
            continue
        for inc in INCLUDE.findall(text):
            name = os.path.basename(inc)
            if inc.startswith(('wtf/', 'pal/', 'JavaScriptCore/', 'sys/', 'unicode/')):
                continue
            paths = by_name.get(name)
            if paths is None:
                if show_generated and re.match(r'JS[A-Z]', name):
                    generated[name].add(rel)
                continue
            if all(is_dropped(p) for p in paths):
                result[name].add(rel)

    if by_includer:
        inverted = defaultdict(set)
        for header, includers in result.items():
            for includer in includers:
                inverted[includer].add(header)
        for includer in sorted(inverted):
            print('%s: %s' % (includer, ' '.join(sorted(inverted[includer]))))
    else:
        for header in sorted(result):
            where = ','.join(sorted(set(os.path.dirname(p).split('/')[0] + '/' + (os.path.dirname(p).split('/') + [''])[1] for p in by_name[header])))
            print('%s  [%s]  <- %d: %s' % (header, where, len(result[header]), ' '.join(sorted(result[header])[:6])))
    print('\n%d dropped headers are included by kept files' % len(result), file=sys.stderr)
    if show_generated:
        print('\ngenerated JS headers included by kept files:')
        for name in sorted(generated):
            print('%s <- %d: %s' % (name, len(generated[name]), ' '.join(sorted(generated[name])[:6])))


if __name__ == '__main__':
    main()
