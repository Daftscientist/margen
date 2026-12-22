#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""G1 include closure gate, using actual Ninja dependencies (including unified sources).

Run after a successful build. --report-only measures violations without failing on them.
The allowlist contains data/model headers, never runtime service implementations.

The gate fails closed. The set of lower-layer objects it must check is derived from the configured build graph
(`ninja -t compdb`: every WebCore object, with the members of each UnifiedSource bundle read from the generated
bundle file), not from whatever dependency records happen to exist. Exit status 2, even with --report-only, when

  * a lower-layer object, or its dependency record, is missing or out of date,
  * a lower-layer source (single file or unified-source member) is missing from the record of its object,
  * a recorded dependency path (or a unified-source member) does not exist, or
  * the build graph yields no lower-layer object at all.

Obsolete records (objects no longer in the build graph) are filtered. `--self-test` runs the fixtures of the
fail-closed rules (including the one-clean-record-one-omitted-object case) and is a step of check-quick.sh.
"""
import argparse
import fnmatch
import json
from functools import lru_cache
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
CORE = ROOT / 'webkit/Source/WebCore'
LOWER = {'dom', 'xml', 'html', 'css', 'style', 'animation', 'rendering', 'layout', 'svg'}
# Classification follows directories: Z-D (Z9) moved every G1 model and data header into a directory of its
# layer (dom/, dom/editing/, dom/csp/, rendering/, css/, html/parser/, platform/), so there is no stem or prefix
# list. Headers that G2 relocates later stay in scripts/layer-includes-allow.txt with a decision row.

# G2 boundary (lead decision 2026-12-01): resource-loader runtime that the G2 design assigns to the resload gate
# (decision O2). The same classes are the STOP set of scripts/g1-gate.sh. A lower-layer object that reaches one of
# these headers is reported in a separate "G2 boundary" section and is not a G1 violation; G2 solves them. G1 is
# green only when every remaining pair is in this explicit list. Each entry has a row in docs/cut/G1-data-headers.md
# ("G2 boundary"). Never add a page/ or editing/ runtime header here.
G2_BOUNDARY = (
    'loader/cache/LinkPreloadResourceClients.h',  # CachedRawResource/CachedScript/CachedTextTrack clients; G2 R step 5
    'loader/LoaderStrategy.h',              # STOP LoaderStrategy:: (entry platform/PlatformStrategies.cpp:30)
    'loader/cache/CachedRawResource.h',     # STOP CachedRawResource::
    'loader/cache/CachedRawResourceClient.h',
    'loader/cache/CachedResourceSlot.h',    # STOP CachedResourceSlot<>:: (G2 P0 resload adapter)
    'loader/cache/CachedScript.h',
    'loader/cache/CachedTextTrack.h',
    'loader/cache/MemoryCache.h',           # STOP MemoryCache::
)

UNIFIED = 'unified-sources/UnifiedSource-'
INCLUDE_RE = re.compile(r'^\s*#\s*include\s+"([^"]+)"')


@lru_cache(maxsize=None)
def core_path(path, build):
    p = Path(path)
    if not p.is_absolute():
        p = build / p
    # resolve() follows WebCore/PrivateHeaders symlinks back to their actual layer.
    try:
        return p.resolve().relative_to(CORE).as_posix()
    except ValueError:
        return None


def lower_source(name):
    p = Path(name)
    if p.suffix not in {'.cpp', '.mm', '.c'}:
        return False
    return p.parts[0] in LOWER


def forbidden(name, allow):
    p = Path(name)
    if p.suffix != '.h' or p.parts[0] not in {'page', 'loader', 'editing', 'accessibility'}:
        return False
    return not any(fnmatch.fnmatchcase(name, pattern) for pattern in allow)


def load_allow(path):
    """Allowlist patterns (fnmatch, relative to Source/WebCore); # starts a comment."""
    lines = [line.split('#', 1)[0].strip() for line in Path(path).read_text().splitlines()]
    return [line for line in lines if line]


def parse_deps(text):
    """`ninja -t deps` output -> {object: (state, [dependency paths])}."""
    records, obj, state, deps = {}, None, None, []
    for line in text.splitlines():
        if line and not line[0].isspace():
            if obj is not None:
                records[obj] = (state, deps)
            head, _, rest = line.partition(': #deps')
            obj = head
            state = 'STALE' if '(STALE)' in rest else 'VALID'
            deps = []
        elif line.startswith('    '):
            deps.append(line.strip())
    if obj is not None:
        records[obj] = (state, deps)
    return records


def expected_objects(build, compdb, active, read_members, resolve):
    """Lower-layer objects the configured build graph must produce.

    Returns ({object: sorted lower-layer source names}, [problems]). A single-file object is expected when its
    source is a lower-layer file of WebCore. A UnifiedSource bundle is expected when any member is; the members
    are read from the generated bundle file. Objects outside the build graph (`active`) are not expected.
    """
    expected, problems = {}, []
    for entry in compdb:
        obj, source = entry['output'], entry['file']
        if obj not in active or 'WebCore.dir' not in obj:
            continue
        if UNIFIED in source:
            members = []
            try:
                lines = read_members(source)
            except OSError as err:
                problems.append(f'{obj}: unified source bundle unreadable ({err.__class__.__name__}: {source})')
                continue
            for line in lines:
                m = INCLUDE_RE.match(line)
                if m and Path(m.group(1)).suffix in {'.cpp', '.mm', '.c'}:
                    members.append(m.group(1))
            lower = sorted(m for m in set(members) if lower_source(m))
        else:
            name = resolve(source)
            lower = [name] if name and lower_source(name) else []
        if lower:
            expected[obj] = lower
    return expected, problems


def evaluate(build, expected, records, active, allow, resolve, exists):
    """Apply the include rules to the records of the expected objects.

    Returns (checked, violations, boundary, problems). `problems` makes the gate fail with status 2: it means the
    input cannot prove the absence of violations, whatever the violation counts say.
    """
    problems = []
    if not expected:
        problems.append('the build graph holds no lower-layer object; configure and build WebCore first')
    violations, boundary, checked = set(), set(), 0
    for obj, lower in sorted(expected.items()):
        if not exists(obj):
            problems.append(f'{obj}: expected lower-layer object is not built')
            continue
        if obj not in records:
            problems.append(f'{obj}: no dependency record for an expected lower-layer object')
            continue
        state, deps = records[obj]
        if state != 'VALID':
            problems.append(f'{obj}: dependency record is {state}; rebuild before running the gate')
            continue
        missing_deps = [dep for dep in deps if not exists(dep)]
        if missing_deps:
            problems.append(f'{obj}: {len(missing_deps)} recorded dependencies do not exist '
                            f'(stale record; first: {missing_deps[0]})')
            continue
        names = {name for dep in deps if (name := resolve(dep))}
        missing_sources = [s for s in lower if s not in names]
        if missing_sources:
            problems.append(f'{obj}: {len(missing_sources)} lower-layer sources missing from its dependency record '
                            f'(first: {missing_sources[0]})')
            continue
        checked += 1
        # UnifiedSource bundles include their .cpp members in -MD output. Single-file objects list the
        # original source in Ninja's dependency record.
        sources = sorted(name for name in names if lower_source(name))
        for name in names:
            if forbidden(name, allow):
                (boundary if name in G2_BOUNDARY else violations).add((obj, name, ', '.join(sources)))
    return checked, violations, boundary, problems


def report(checked, violations, boundary, problems, report_only):
    for problem in problems:
        print(f'ERROR: {problem}', file=sys.stderr)
    for obj, header, sources in sorted(violations):
        print(f'{obj}: {header} (sources: {sources})')
    for obj, header, sources in sorted(boundary):
        print(f'G2 boundary: {obj}: {header} (sources: {sources})')
    print(f'G1 includes: {checked} lower-layer objects, {len(violations)} violations; '
          f'G2 boundary: {len(boundary)} pairs into {len({h for _, h, _ in boundary})} headers '
          f'(reported for G2, not counted)')
    if problems:
        print(f'G1 includes: INCOMPLETE INPUT ({len(problems)} problems); failing closed', file=sys.stderr)
        return 2
    return 0 if report_only or not violations else 1


def self_test():
    """Fixtures for the fail-closed rules. The first case is the reviewer's PR #30 scenario."""
    build = Path('/fixture/build')
    allow = ['page/Settings*.h']
    clean, dirty = 'WebCore.dir/UnifiedSource-dom-1.cpp.o', 'WebCore.dir/UnifiedSource-dom-2.cpp.o'
    members = {'WebCore.dir/UnifiedSource-dom-1.cpp.o': ['dom/Node.cpp', 'dom/Text.cpp'],
               'WebCore.dir/UnifiedSource-dom-2.cpp.o': ['dom/Element.cpp']}
    bundles = {'/fixture/build/' + UNIFIED + '1.cpp': ['#include "dom/Node.cpp"', '#include "dom/Text.cpp"'],
               '/fixture/build/' + UNIFIED + '2.cpp': ['#include "dom/Element.cpp"']}
    compdb = [{'output': clean, 'file': '/fixture/build/' + UNIFIED + '1.cpp'},
              {'output': dirty, 'file': '/fixture/build/' + UNIFIED + '2.cpp'},
              {'output': 'WebCore.dir/single.cpp.o', 'file': '/fixture/core/page/Chrome.cpp'}]
    present = {clean, dirty, 'WebCore.dir/single.cpp.o'} | {'dom/Node.cpp', 'dom/Text.cpp', 'dom/Element.cpp',
                                                     'dom/Node.h', 'page/Page.h', 'page/SettingsBase.h'}
    fixtures = {
        'clean': ({clean: ('VALID', ['dom/Node.cpp', 'dom/Text.cpp', 'dom/Node.h']),
                   dirty: ('VALID', ['dom/Element.cpp', 'dom/Node.h'])}, 0),
        # One clean record present, the object that includes Page.h has no record at all.
        'omitted object': ({clean: ('VALID', ['dom/Node.cpp', 'dom/Text.cpp', 'dom/Node.h'])}, 2),
        'page header recorded': ({clean: ('VALID', ['dom/Node.cpp', 'dom/Text.cpp']),
                                  dirty: ('VALID', ['dom/Element.cpp', 'page/Page.h'])}, 1),
        'allowed header': ({clean: ('VALID', ['dom/Node.cpp', 'dom/Text.cpp']),
                            dirty: ('VALID', ['dom/Element.cpp', 'page/SettingsBase.h'])}, 0),
        'member missing from record': ({clean: ('VALID', ['dom/Node.cpp', 'dom/Node.h']),
                                        dirty: ('VALID', ['dom/Element.cpp'])}, 2),
        'recorded dependency missing on disk': ({clean: ('VALID', ['dom/Node.cpp', 'dom/Text.cpp']),
                                                 dirty: ('VALID', ['dom/Element.cpp', 'dom/Gone.h'])}, 2),
        'stale record': ({clean: ('VALID', ['dom/Node.cpp', 'dom/Text.cpp']),
                          dirty: ('STALE', ['dom/Element.cpp'])}, 2),
        'no records': ({}, 2),
        'obsolete record ignored': ({clean: ('VALID', ['dom/Node.cpp', 'dom/Text.cpp']),
                                     dirty: ('VALID', ['dom/Element.cpp']),
                                     'WebCore.dir/Gone.cpp.o': ('VALID', ['dom/Gone.cpp', 'page/Page.h'])}, 0),
    }
    # Single-file object of a non-lower source is not expected (page/Chrome.cpp), so it needs no record.
    failures = []
    for name, (records, want) in fixtures.items():
        exists = lambda p: p in present or p.startswith('/fixture')
        resolve = lambda p: p.removeprefix('/fixture/core/') if p.startswith('/fixture/core/') else (
            p if '/' in p and not p.startswith('WebCore.dir') else None)
        expect, problems = expected_objects(build, compdb, {clean, dirty, 'WebCore.dir/single.cpp.o'},
                                            lambda f: bundles[f], resolve)
        checked, violations, boundary, more = evaluate(build, expect, records, {clean, dirty}, allow, resolve, exists)
        problems += more
        rc = 2 if problems else (1 if violations else 0)
        if rc != want or (name == 'clean' and checked != 2):
            failures.append(f'{name}: want status {want}, got {rc} (checked {checked}; {problems or violations})')
    # Empty build graph (no expected object) must also fail, whatever the records say.
    _, _, _, problems = evaluate(build, {}, {clean: ('VALID', [])}, set(), allow, lambda p: p, lambda p: True)
    if not problems:
        failures.append('empty build graph: want a problem, got none')
    if failures:
        for f in failures:
            print(f'SELF-TEST FAIL: {f}', file=sys.stderr)
        return 1
    print(f'G1 includes self-test: {len(fixtures) + 1} fail-closed fixtures OK')
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--build', default='build/cut')
    ap.add_argument('--allow', default=str(ROOT / 'scripts/layer-includes-allow.txt'))
    ap.add_argument('--report-only', action='store_true')
    ap.add_argument('--self-test', action='store_true', help='run the fail-closed fixtures and exit')
    args = ap.parse_args()
    if args.self_test:
        return self_test()
    build = (ROOT / args.build).resolve()
    allow = load_allow(args.allow)

    def ninja(*tool):
        return subprocess.run(['ninja', '-C', str(build), '-t', *tool], capture_output=True, text=True, check=True).stdout

    # Ninja retains obsolete dependency records after source moves/rebundling.
    # Only objects still in the configured build graph count toward this gate.
    active = {line.rsplit(': ', 1)[0] for line in ninja('targets', 'all').splitlines()}
    compdb = json.loads(ninja('compdb') or '[]')
    records = parse_deps(ninja('deps'))

    def resolve(path):
        return core_path(path, build)

    def exists(path):
        p = Path(path)
        return (p if p.is_absolute() else build / p).exists()

    def read_members(path):
        return Path(path).read_text(errors='replace').splitlines()

    expected, problems = expected_objects(build, compdb, active, read_members, resolve)
    # A unified-source member that no longer exists is a stale bundle, not coverage.
    for obj, lower in expected.items():
        gone = [m for m in lower if not (CORE / m).exists()]
        if gone:
            problems.append(f'{obj}: unified-source member does not exist: {gone[0]}')
    checked, violations, boundary, more = evaluate(build, expected, records, active, allow, resolve, exists)
    return report(checked, violations, boundary, problems + more, args.report_only)


if __name__ == '__main__':
    sys.exit(main())
