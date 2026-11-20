#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""M7 helper: summarize compiler errors from a ninja build log.

Usage: scripts/build-errors.py LOG [--files N] [--symbols N] [--file PATH_SUBSTRING]
Deduplicates (file, line, message) and prints: errors per source file (worst first), the most frequent
"unknown identifier" kinds, and the other message kinds. With --file, prints every distinct error whose file
path contains the substring.
"""
import re
import sys
from collections import Counter, defaultdict

ANSI = re.compile(r'\x1b\[[0-9;]*m')
DIAG = re.compile(r'^(?P<file>[^\s:][^:]*):(?P<line>\d+):(?P<col>\d+): (?:fatal )?error: (?P<msg>.*)$')


def main():
    args = sys.argv[1:]
    if not args:
        print(__doc__)
        return
    log = args[0]
    n_files = int(args[args.index('--files') + 1]) if '--files' in args else 40
    n_syms = int(args[args.index('--symbols') + 1]) if '--symbols' in args else 40
    only = args[args.index('--file') + 1] if '--file' in args else None

    seen = set()
    by_file = defaultdict(list)
    for raw in open(log, errors='replace'):
        line = ANSI.sub('', raw.rstrip('\n'))
        m = DIAG.match(line)
        if not m:
            continue
        f = m.group('file').split('/webkit/Source/')[-1].split('/build/htmlcss/')[-1]
        key = (f, m.group('line'), m.group('msg'))
        if key in seen:
            continue
        seen.add(key)
        by_file[f].append((int(m.group('line')), m.group('msg')))

    if only:
        for f in sorted(by_file):
            if only in f:
                print('## ' + f)
                for ln, msg in sorted(by_file[f]):
                    print('  %5d  %s' % (ln, msg[:200]))
        return

    total = sum(len(v) for v in by_file.values())
    print('%d distinct errors in %d files' % (total, len(by_file)))
    print('\nworst files:')
    for f, errs in sorted(by_file.items(), key=lambda kv: -len(kv[1]))[:n_files]:
        print('  %4d  %s' % (len(errs), f))

    kinds = Counter()
    symbols = Counter()
    for f, errs in by_file.items():
        for _, msg in errs:
            m = re.match(r"unknown type name '([^']+)'", msg) or re.match(r"use of undeclared identifier '([^']+)'", msg) \
                or re.match(r"no type named '([^']+)'", msg) or re.match(r"no member named '([^']+)' in", msg) \
                or re.match(r"use of undeclared identifier '([^']+)'", msg) or re.match(r"'([^']+)' file not found", msg) \
                or re.match(r"no template named '([^']+)'", msg) or re.match(r"unknown class name '([^']+)'", msg)
            if m:
                symbols[m.group(1)] += 1
            else:
                kinds[re.sub(r"'[^']*'", "'_'", msg)[:110]] += 1
    print('\nmost frequent unknown names / missing members / missing files:')
    for s, c in symbols.most_common(n_syms):
        print('  %4d  %s' % (c, s))
    print('\nother message kinds:')
    for k, c in kinds.most_common(25):
        print('  %4d  %s' % (c, k))


if __name__ == '__main__':
    main()
