#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Link closure of entry object files over static archives, the way a linker pulls archive members.

Usage: link-closure.py [--json OUT] [--list] ENTRY_REGEX ARCHIVE [ARCHIVE ...]
ENTRY_REGEX matches member names (e.g. 'CSSParser\\.cpp\\.o$'). Reports how many members and bytes
(object file sizes) the entries pull in, and per-top-level-directory totals.
Weak/COMDAT duplicates: the first archive/member defining a symbol wins (matches linker order).
"""
import collections
import json
import os
import re
import subprocess
import sys

args = sys.argv[1:]
out_json = None
show_list = False
while args and args[0].startswith('--'):
    if args[0] == '--json':
        out_json = args[1]
        args = args[2:]
    elif args[0] == '--list':
        show_list = True
        args = args[1:]
    else:
        sys.exit('unknown option ' + args[0])
entry_re = re.compile(args[0])
archives = args[1:]

members = {}  # key (archive, member) -> dict(defs=set, undefs=set, size=int)
defined_by = {}  # symbol -> key


def load(archive):
    sizes = {}
    ar = subprocess.run(['ar', 'tv', archive], capture_output=True, text=True, check=True).stdout
    for line in ar.splitlines():
        parts = line.split(None, 7)
        sizes.setdefault(parts[-1] if len(parts) == 8 else line.split()[-1], int(parts[2]))
    proc = subprocess.run(['nm', '-A', '--defined-only', '-g', '-C', '--no-demangle', archive], capture_output=True, text=True)
    cur = None
    for line in proc.stdout.splitlines():
        # archive:member: addr type name
        m = re.match(r'^(.*?):([^:]+\.o): *[0-9a-f]* (\w) (.+)$', line)
        if not m:
            continue
        _, mem, typ, sym = m.groups()
        key = (archive, mem)
        info = members.setdefault(key, {'defs': set(), 'undefs': set(), 'size': sizes.get(mem, 0)})
        info['defs'].add(sym)
        defined_by.setdefault(sym, key)
    proc = subprocess.run(['nm', '-A', '-u', '--no-demangle', archive], capture_output=True, text=True)
    for line in proc.stdout.splitlines():
        m = re.match(r'^(.*?):([^:]+\.o): +U (.+)$', line)
        if not m:
            continue
        _, mem, sym = m.groups()
        info = members.setdefault((archive, mem), {'defs': set(), 'undefs': set(), 'size': sizes.get(mem, 0)})
        info['undefs'].add(sym)


for a in archives:
    load(a)

entries = [k for k in members if entry_re.search(k[1])]
if not entries:
    sys.exit('no entry members match')
seen = set(entries)
queue = list(entries)
unresolved = collections.Counter()
while queue:
    k = queue.pop()
    for sym in members[k]['undefs']:
        d = defined_by.get(sym)
        if d is None:
            unresolved[sym] += 1
        elif d not in seen:
            seen.add(d)
            queue.append(d)

total = sum(members[k]['size'] for k in seen)
all_total = sum(v['size'] for v in members.values())
print('entries: %d members; closure: %d of %d members, %.1f of %.1f MB object code (%.1f%%)' % (
    len(entries), len(seen), len(members), total / 1e6, all_total / 1e6, 100.0 * total / max(all_total, 1)))
by_dir = collections.Counter()
for k in seen:
    by_dir[os.path.basename(k[0])] += members[k]['size']
for name, size in by_dir.most_common():
    print('  %-24s %.1f MB' % (name, size / 1e6))
print('unresolved (external) symbols: %d distinct' % len(unresolved))
if show_list:
    for k in sorted(seen):
        print('%s %s %d' % (os.path.basename(k[0]), k[1], members[k]['size']))
if out_json:
    json.dump({'members': sorted('%s:%s' % (os.path.basename(k[0]), k[1]) for k in seen), 'bytes': total,
               'unresolved': sorted(unresolved)}, open(out_json, 'w'), indent=1)
