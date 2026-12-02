#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""G1 include closure gate, using actual Ninja dependencies (including unified sources).

Run after a successful build. --report-only measures the unfinished P1-P8 cut.
The allowlist contains data/model headers, never runtime service implementations.
"""
import argparse
import fnmatch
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
    'loader/LinkPreloadResourceClients.h',  # CachedRawResource/CachedScript/CachedTextTrack clients; G2 R step 5
    'loader/LoaderStrategy.h',              # STOP LoaderStrategy:: (entry platform/PlatformStrategies.cpp:30)
    'loader/cache/CachedRawResource.h',     # STOP CachedRawResource::
    'loader/cache/CachedRawResourceClient.h',
    'loader/cache/CachedResourceSlot.h',    # STOP CachedResourceSlot<>:: (G2 P0 resload adapter)
    'loader/cache/CachedScript.h',
    'loader/cache/CachedTextTrack.h',
    'loader/cache/MemoryCache.h',           # STOP MemoryCache::
)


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


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--build', default='build/cut')
    ap.add_argument('--allow', default=str(ROOT / 'scripts/layer-includes-allow.txt'))
    ap.add_argument('--report-only', action='store_true')
    args = ap.parse_args()
    build = (ROOT / args.build).resolve()
    allow = load_allow(args.allow)
    run = subprocess.run(['ninja', '-C', str(build), '-t', 'deps'], capture_output=True, text=True, check=True)
    # Ninja retains obsolete dependency records after source moves/rebundling.
    # Only objects still in the configured build graph count toward this gate.
    targets = subprocess.run(['ninja', '-C', str(build), '-t', 'targets', 'all'],
                             capture_output=True, text=True, check=True)
    active = {line.rsplit(': ', 1)[0] for line in targets.stdout.splitlines()}
    records, obj, deps = [], None, []
    for line in run.stdout.splitlines():
        if line and not line[0].isspace():
            if obj is not None:
                records.append((obj, deps))
            obj, deps = line.split(': #deps', 1)[0], []
        elif line.startswith('    '):
            deps.append(line.strip())
    if obj is not None:
        records.append((obj, deps))
    checked, violations, boundary = 0, set(), set()
    for obj, deps in records:
        if obj not in active:
            continue
        names = {name for dep in deps if (name := core_path(dep, build))}
        sources = sorted(name for name in names if lower_source(name))
        # UnifiedSource bundles include their .cpp inputs in -MD output. Single-file
        # objects also list the original source in Ninja's dependency record.
        if not sources:
            continue
        checked += 1
        for name in names:
            if forbidden(name, allow):
                (boundary if name in G2_BOUNDARY else violations).add((obj, name, ', '.join(sources)))
    if not checked:
        print('ERROR: no lower-layer object dependencies found; build WebCore first', file=sys.stderr)
        return 2
    for obj, header, sources in sorted(violations):
        print(f'{obj}: {header} (sources: {sources})')
    for obj, header, sources in sorted(boundary):
        print(f'G2 boundary: {obj}: {header} (sources: {sources})')
    print(f'G1 includes: {checked} lower-layer objects, {len(violations)} violations; '
          f'G2 boundary: {len(boundary)} pairs into {len({h for _, h, _ in boundary})} headers (reported for G2, not counted)')
    return 0 if args.report_only or not violations else 1


if __name__ == '__main__':
    sys.exit(main())
