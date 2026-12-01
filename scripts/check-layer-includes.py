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
MODEL = {'Position', 'PositionIterator', 'PositionInlines', 'VisiblePosition', 'VisibleSelection',
         'VisibleUnits', 'TextIterator', 'TextIteratorBehavior', 'Editing', 'markup',
         'EditingBoundary', 'EditingInlines',
         'EditingBehavior', 'EditingBehaviorType', 'TextAffinity', 'TextGranularity',
         'Affinity', 'SelectionDirection', 'SelectionRestorationMode', 'CompositionHighlight',
         'CompositionUnderline', 'WritingSuggestionData', 'CharacterRange'}
RECLASSIFIED = {'VisualViewport', 'Screen', 'UserStyleSheet'}
# Shared model definition for the include gate and decision-record validation.
MODEL_DIRECTORIES = {'editing': MODEL}
# Z-C: page-free DOM policy models; Z-D relocates this directory.
# page/csp/ is classified as a DOM model as a whole directory (Z-C, PR #20). Every file in it was checked
# page-free; Z-D moves it to dom/csp and drops this prefix. New page/csp headers need a decision row.
MODEL_PREFIXES = ('page/csp/',)


def is_model(name):
    p = Path(name)
    return (p.stem in MODEL_DIRECTORIES.get(p.parts[0], ()) or
            name.startswith(MODEL_PREFIXES))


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
    parts = p.parts
    return (parts[0] in LOWER or is_model(name) or
            (parts[0] == 'loader' and p.stem in {'ImageLoader', 'LinkLoader'}) or
            (parts[0] == 'page' and (p.stem in RECLASSIFIED or p.stem.startswith('SecurityOrigin'))))


def forbidden(name, allow):
    p = Path(name)
    if p.suffix != '.h' or p.parts[0] not in {'page', 'loader', 'editing', 'accessibility'}:
        return False
    if any(fnmatch.fnmatchcase(name, pattern) for pattern in allow):
        return False
    if is_model(name):
        return False
    return True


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
    checked, violations = 0, set()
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
                violations.add((obj, name, ', '.join(sources)))
    if not checked:
        print('ERROR: no lower-layer object dependencies found; build WebCore first', file=sys.stderr)
        return 2
    for obj, header, sources in sorted(violations):
        print(f'{obj}: {header} (sources: {sources})')
    print(f'G1 includes: {checked} lower-layer objects, {len(violations)} violations')
    return 0 if args.report_only or not violations else 1


if __name__ == '__main__':
    sys.exit(main())
