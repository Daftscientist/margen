#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Per-TU G3 include scan of the domtree and markdom manifests (G3 design 5.2), using extract-native.py's
-MM -MG scan (one TU at a time, so unified bundles hide nothing) and the WebCore flags of scripts/native.

A dependency is a violation when it is a header of an upper layer: style/ outside style/values and style/calc,
rendering/, layout/, animation/, accessibility/, page/, loader/ outside loader/cache (resload), editing/ (the
editing runtime; G1 Z-D moves the DOM-level models into dom/), svg/ (domtree only), and html/parser/ and
xml/parser/ (domtree only). No allowlist.

FILE arguments must be manifest entries; with no arguments scan every .cpp of both manifests.
BUILD_DIR selects the configured parity build (default build/cut).
"""
import argparse
import collections
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
CORE = ROOT / 'webkit/Source/WebCore'
UPPER = {'rendering', 'layout', 'animation', 'accessibility', 'page', 'editing'}
MANIFESTS = {'domtree': 'docs/cut/G3-domtree-sources.txt', 'markdom': 'docs/cut/G3-markdom-sources.txt'}


def forbidden(path, component):
    parts = Path(path).parts
    if parts[0] in UPPER:
        return True
    if parts[0] == 'style':
        return len(parts) < 2 or parts[1] not in {'values', 'calc'}
    if parts[0] == 'loader':
        return len(parts) < 2 or parts[1] != 'cache'
    if component == 'domtree':
        return parts[0] == 'svg' or parts[:2] in (('html', 'parser'), ('xml', 'parser'))
    return False


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--report-only', action='store_true')
    ap.add_argument('files', nargs='*')
    args = ap.parse_args()
    build = (ROOT / os.environ.get('BUILD_DIR', 'build/cut')).resolve()
    component_of = {}
    for component, manifest_path in MANIFESTS.items():
        for line in (ROOT / manifest_path).read_text().splitlines():
            line = line.split('#', 1)[0].strip()
            if line:
                component_of[line] = component
    files = args.files or sorted(p for p in component_of if p.endswith('.cpp'))
    for path in files:
        if path not in component_of or not (CORE / path).is_file():
            ap.error(f'not an existing manifest file: {path}')
    flag_text = (ROOT / 'scripts/native/cssparse.flags').read_text()
    flag_text = flag_text.replace('@REPO@/build/htmlcss', str(build)).replace('@REPO@', str(ROOT))
    flags = shlex.split(flag_text)
    # G1 Z-D relocated editing models and CSP policy headers into dom/editing and dom/csp; the shared
    # cssparse flag file predates that move and is G2-owned, so add the two directories here.
    flags += [f'-I{CORE}/dom/editing', f'-I{CORE}/dom/csp']
    # Forwarding headers are copies in this build. Resolve ambiguous basenames by content,
    # as extract-native.py does, rather than confusing Style::Image with platform Image.
    by_base = collections.defaultdict(list)
    for path in CORE.rglob('*.h'):
        by_base[path.name].append(path)
    digest_cache = {}

    def digest(path):
        if path not in digest_cache:
            digest_cache[path] = hashlib.sha256(path.read_bytes()).digest()
        return digest_cache[path]

    def source_path(path):
        path = (build / path).resolve()
        if path.is_relative_to(CORE):
            return path.relative_to(CORE).as_posix()
        forward = build / 'WebCore/PrivateHeaders'
        if path.is_relative_to(forward):
            candidates = by_base[path.name]
            matches = [p for p in candidates if digest(p) == digest(path)]
            if not matches:
                raise ValueError(f'cannot map forwarding header {path}')
            # Include every matching source location conservatively; relocation removes duplicates.
            return [p.relative_to(CORE).as_posix() for p in matches]
        if not path.exists():
            raise ValueError(f'unresolved dependency: {path}')
        return None

    def scan(file):
        prefix = ['-include', 'config.h'] if not file.endswith('.cpp') else []
        res = subprocess.run(flags + prefix + ['-MM', '-MG', '-w', '-x', 'c++', str(CORE / file)],
                             capture_output=True, text=True, cwd=build)
        if res.returncode or ':' not in res.stdout:
            raise ValueError(f'scan failed: {file}: {res.stderr[-1000:]}')
        deps = shlex.split(res.stdout.replace('\\\n', ' ').split(':', 1)[1])
        violations = set()
        for dep in deps:
            mapped = source_path(Path(dep))
            for path in mapped if isinstance(mapped, list) else ([mapped] if mapped else []):
                if path != file and forbidden(path, component_of[file]):
                    violations.add(path)
        return file, sorted(violations)

    results = {}
    try:
        with concurrent.futures.ThreadPoolExecutor(max_workers=int(os.environ.get('JOBS', '3'))) as pool:
            for file, violations in pool.map(scan, files):
                results[file] = violations
                print(f'{file}: {len(violations)} violations' + (': ' + ', '.join(violations) if violations else ''))
    except (OSError, ValueError) as error:
        raise SystemExit(f'ERROR: {error}')
    summary = {}
    for component in MANIFESTS:
        mine = {f: v for f, v in results.items() if component_of[f] == component}
        if not mine:
            continue
        bad = sum(bool(v) for v in mine.values())
        total = sum(len(v) for v in mine.values())
        distinct = len({v for values in mine.values() for v in values})
        by_dir = collections.Counter(Path(v).parts[0] if Path(v).parts[0] != 'style' else 'style' for values in mine.values() for v in values)
        summary[component] = {'violating_files': bad, 'files': len(mine), 'violations': total, 'distinct_headers': distinct, 'by_dir': dict(by_dir)}
        print(f'G3 includes {component}: {bad}/{len(mine)} files; {total} file/header violations; {distinct} distinct forbidden headers; by layer {dict(by_dir.most_common())}')
    dest = ROOT / 'build/closure'
    dest.mkdir(parents=True, exist_ok=True)
    (dest / 'g3-includes.json').write_text(json.dumps({'files': results, 'summary': summary}, indent=2)+'\n')
    bad = sum(bool(v) for v in results.values())
    return 1 if bad and not args.report_only else 0


if __name__ == '__main__':
    sys.exit(main())
