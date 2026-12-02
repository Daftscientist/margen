#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""G1 include entry-edge report (read-only).

For every file that the include gate treats as lower layer (plus platform/** and
allowlisted headers), list each direct #include of a header that the gate still
forbids: file:line, the enclosing #if guard, and how many violation pairs
(object, header) that header causes in a check-layer-includes.py report.

The forbidden()/lower_source()/allow logic is imported from check-layer-includes.py,
never copied, so this report always agrees with the gate.

  scripts/g1-include-entries.py REPORT [--delta AFTER_REPORT] [--by-header]
  scripts/g1-include-entries.py --check-decisions docs/cut/G1-data-headers.md

REPORT is the output of `check-layer-includes.py --build B --report-only`.
With --delta, the per-header violation counts of both reports are compared
instead of listing entry edges.
With --check-decisions, the decision record is checked against the gate:
every allowlist entry of the Z1 section has an allow-* row; every allowlist entry (Z1 and P0
sections) has a row with a target layer and an owner in the "Remaining allowlist entries"
table, and that table lists no entry the allowlist lacks; every allow-* row
either names its Z-D destination in the "Moved to" column (the file exists there
and the gate allows that directory) or stays allowlisted in the Z1 section; no
not-data row is allowed; and the "G2 boundary" section lists exactly the
G2_BOUNDARY headers of check-layer-includes.py.
"""
import argparse
import collections
import fnmatch
import importlib.util
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location('check_layer_includes', HERE / 'check-layer-includes.py')
gate = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(gate)

# Port directories that the Linux/GTK-free Margen build never compiles.
FOREIGN_PLATFORM = ('platform/mac', 'platform/ios', 'platform/cocoa', 'platform/win',
                    'platform/playstation', 'platform/wpe', 'platform/gamepad/mac',
                    'platform/graphics/cocoa', 'platform/graphics/cg', 'platform/graphics/win',
                    'platform/graphics/ca/cocoa', 'platform/graphics/ca/win',
                    'platform/graphics/mac', 'platform/graphics/avfoundation',
                    'platform/mediastream/mac', 'platform/audio/mac', 'platform/audio/cocoa',
                    'platform/network/cocoa', 'platform/network/mac', 'platform/network/curl',
                    'platform/network/soup')

INCLUDE = re.compile(r'^\s*#\s*include\s*[<"](?:WebCore/)?([A-Za-z0-9_+./-]+\.h)[>"]')
COND = re.compile(r'^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b(.*)')
GUARD_NOISE = re.compile(r'^(!?defined\(.*_H\)|[A-Z0-9_]+_H|!?defined\(HAVE_CONFIG_H\)|HAVE_CONFIG_H)$')


def read_report(path):
    """header -> set of objects, plus the object count line."""
    per_header = collections.defaultdict(set)
    summary = ''
    for line in Path(path).read_text().splitlines():
        if line.startswith('G1 includes:'):
            summary = line
            continue
        # G2-boundary pairs keep their per-header counts (reported for G2, not counted as G1 violations).
        line = line.removeprefix('G2 boundary: ')
        m = re.match(r'^(.*): (\S+\.h) \(sources: ', line)
        if m:
            per_header[m.group(2)].add(m.group(1))
    return per_header, summary


def includer(rel, allow):
    p = Path(rel)
    if gate.forbidden(rel, allow):
        return False
    if p.parts[0] == 'platform':
        return not rel.startswith(FOREIGN_PLATFORM)
    # lower_source() only understands source suffixes; classify a header by its
    # same-stem translation unit so both files share one definition of "lower".
    if gate.lower_source(str(p.with_suffix('.cpp'))):
        return True
    return p.suffix == '.h' and any(fnmatch.fnmatchcase(rel, pattern) for pattern in allow)


def scan(allow, counts):
    names = sorted(f.relative_to(gate.CORE).as_posix()
                   for f in gate.CORE.rglob('*') if f.suffix in {'.h', '.cpp', '.mm'})
    by_base = collections.defaultdict(list)
    for name in names:
        if gate.forbidden(name, allow):
            by_base[Path(name).name].append(name)
    for rel in names:
        if not includer(rel, allow):
            continue
        stack = []
        text = (gate.CORE / rel).read_text(errors='replace')
        for number, line in enumerate(text.splitlines(), 1):
            c = COND.match(line)
            if c:
                kind, rest = c.group(1), c.group(2).strip()
                # Each stack level keeps the conditions of every branch of its #if chain seen so far.
                # The effective guard of the current branch is the negation of the earlier ones plus its own.
                if kind in ('if', 'ifdef', 'ifndef'):
                    cond = ('!defined(' + rest + ')' if kind == 'ifndef' else 'defined(' + rest + ')' if kind == 'ifdef' else rest)
                    stack.append({'previous': [], 'current': cond})
                elif kind == 'endif' and stack:
                    stack.pop()
                elif kind in ('elif', 'else') and stack:
                    level = stack[-1]
                    level['previous'].append(level['current'])
                    level['current'] = rest if kind == 'elif' else None
                continue
            m = INCLUDE.match(line)
            if not m:
                continue
            spelled = m.group(1)
            for header in by_base.get(Path(spelled).name, []):
                if '/' in spelled and not header.endswith(spelled):
                    continue
                parts = []
                for level in stack:
                    branch = ['!(' + p + ')' for p in level['previous']]
                    if level['current'] is not None:
                        branch.append(level['current'])
                    parts.extend(g for g in branch if not GUARD_NOISE.match(g))
                guard = ' && '.join(parts)
                yield rel, number, header, guard, counts.get(header, 0)


Z1_MARKER = '# ---- Z1 data and model headers'
ROW = re.compile(r'^\|\s*`([^`]+)`\s*\|\s*(allow-data|allow-model|not-data)\s*\|')
MOVED = re.compile(r'\|\s*`([^`]+)`\s*\|\s*$')
G2_SECTION = '## G2 boundary'
G2_ROW = re.compile(r'^\|\s*`([^`]+\.h)`\s*\|')
REMAINING_SECTION = '## Remaining allowlist entries'
# | `entry` | allow-data/allow-model | target layer | owner | reason |
REMAINING_ROW = re.compile(r'^\|\s*`([^`]+)`\s*\|\s*(allow-data|allow-model)\s*\|\s*([^|]*?)\s*\|\s*([^|]*?)\s*\|')


def check_decisions(allow_path, doc_path):
    """Return a list of problems between the allowlist and the decision record."""
    allow = gate.load_allow(allow_path)
    rows, moved, g2_rows, remaining, section = {}, {}, set(), {}, ''
    for line in Path(doc_path).read_text().splitlines():
        if line.startswith('## '):
            section = line
        if section.startswith(REMAINING_SECTION):
            if r := REMAINING_ROW.match(line):
                remaining[r.group(1)] = (r.group(3), r.group(4))
            continue
        m = ROW.match(line)
        if m:
            rows[m.group(1)] = m.group(2)
            # Last cell: the Z-D destination as a backticked path, or a plain-text reason it stays.
            if (d := MOVED.search(line)) and d.group(1) != m.group(1):
                moved[m.group(1)] = d.group(1)
        elif section.startswith(G2_SECTION) and (g := G2_ROW.match(line)):
            g2_rows.add(g.group(1))
    z1, in_z1 = [], False
    for line in Path(allow_path).read_text().splitlines():
        if line.startswith(Z1_MARKER):
            in_z1 = True
            continue
        pattern = line.split('#', 1)[0].strip()
        if in_z1 and pattern:
            z1.append(pattern)
    problems = []
    for pattern in z1:
        if rows.get(pattern) not in ('allow-data', 'allow-model'):
            problems.append(f'allowlist entry {pattern} has no allow-* decision row')
    for path, decision in sorted(rows.items()):
        if decision == 'not-data':
            if not gate.forbidden(path, allow):
                problems.append(f'{path}: decision is not-data but the gate allows it')
            continue
        target = moved.get(path)
        if target:
            if (gate.CORE / path).exists() or not (gate.CORE / target).exists():
                problems.append(f'{path}: moved to {target} in the record, but the tree disagrees')
            if gate.forbidden(target, allow):
                problems.append(f'{path}: moved to {target}, which the gate still forbids')
            if path in z1:
                problems.append(f'{path}: moved to {target} but still in the Z1 allowlist section')
            continue
        if gate.forbidden(path, allow):
            problems.append(f'{path}: decision is {decision} but the gate still forbids it')
        if path not in z1:
            problems.append(f'{path}: allow row has no destination and is not in the Z1 allowlist section')
    # Every remaining allowlist entry, whatever its section, needs a layer decision and an owner (G2).
    for pattern in allow:
        target, owner = remaining.get(pattern, ('', ''))
        if pattern not in remaining:
            problems.append(f'allowlist entry {pattern} has no row in the "{REMAINING_SECTION[3:]}" table')
        elif not target or not owner.startswith('G2'):
            problems.append(f'allowlist entry {pattern}: row needs a target layer and a G2 owner (got {target!r}, {owner!r})')
    for pattern in sorted(set(remaining) - set(allow)):
        problems.append(f'{pattern}: row in "{REMAINING_SECTION[3:]}" but not in the allowlist')
    for header in sorted(set(gate.G2_BOUNDARY) ^ g2_rows):
        problems.append(f'{header}: G2_BOUNDARY and the "{G2_SECTION}" section of the record disagree')
    return problems, len(rows), len(z1), len(allow)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('report', nargs='?', help='check-layer-includes.py --report-only output')
    ap.add_argument('--check-decisions', metavar='DOC', help='verify the decision record against the allowlist')
    ap.add_argument('--allow', default=str(gate.ROOT / 'scripts/layer-includes-allow.txt'))
    ap.add_argument('--delta', metavar='AFTER', help='compare per-header counts with a second report')
    ap.add_argument('--by-header', action='store_true', help='group entry edges by forbidden header')
    args = ap.parse_args()
    if args.check_decisions:
        problems, nrows, nentries, nallow = check_decisions(args.allow, args.check_decisions)
        for problem in problems:
            print('ERROR: ' + problem)
        print(f'{nrows} decision rows, {nentries} Z1 allowlist entries, {nallow} allowlist entries with an owner row, '
              f'{len(problems)} problems')
        return 1 if problems else 0
    if not args.report:
        ap.error('REPORT is required unless --check-decisions is given')
    before, before_summary = read_report(args.report)
    if args.delta:
        after, after_summary = read_report(args.delta)
        rows = sorted(set(before) | set(after),
                      key=lambda h: (-len(before.get(h, ())), h))
        print('header\tbefore\tafter\tdelta')
        for h in rows:
            b, a = len(before.get(h, ())), len(after.get(h, ()))
            if b != a:
                print(f'{h}\t{b}\t{a}\t{a - b:+d}')
        print(f'before: {before_summary}\nafter:  {after_summary}')
        return 0
    allow = gate.load_allow(args.allow)
    counts = {h: len(objs) for h, objs in before.items()}
    edges = list(scan(allow, counts))
    if args.by_header:
        grouped = collections.defaultdict(list)
        for rel, number, header, guard, n in edges:
            grouped[header].append((rel, number, guard))
        for header in sorted(grouped, key=lambda h: (-counts.get(h, 0), h)):
            print(f'{header}\t{counts.get(header, 0)}')
            for rel, number, guard in grouped[header]:
                print(f'    {rel}:{number}\t{guard}')
    else:
        print('file:line\tforbidden header\tguard\tviolations')
        for rel, number, header, guard, n in sorted(edges, key=lambda e: (-e[4], e[2], e[0], e[1])):
            print(f'{rel}:{number}\t{header}\t{guard}\t{n}')
    unguarded = sum(1 for e in edges if not e[3])
    print(f'{len(edges)} entry edges ({unguarded} unguarded) into {len({e[2] for e in edges})} forbidden headers; {before_summary}',
          file=sys.stderr)
    return 0


if __name__ == '__main__':
    sys.exit(main())
