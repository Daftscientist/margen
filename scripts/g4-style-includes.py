#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Per-TU cssstyle/public-header closure using the selected Ninja compiler and -MM.

FILE arguments must be manifest entries; with no arguments scan every manifest .cpp and public .h.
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
FORBIDDEN = {'rendering', 'layout', 'compose', 'stylecompose', 'page', 'editing',
             'accessibility', 'history', 'animation'}


def forbidden(path):
    parts = Path(path).parts
    # resload is a declared lower dependency; loading drivers remain forbidden.
    return parts[0] in FORBIDDEN or (parts[0] == 'loader' and (len(parts) < 2 or parts[1] != 'cache'))


def compiler_flags(build):
    targets = subprocess.run(['ninja', '-C', str(build), '-t', 'targets', 'all'],
                             capture_output=True, text=True, check=True).stdout.splitlines()
    candidates = [s.rsplit(': ', 1)[0] for s in targets
                  if 'WebCore.dir/' in s and s.split(': ', 1)[0].endswith('.cpp.o')]
    if not candidates:
        raise ValueError('no active WebCore compiler target')
    command = subprocess.run(['ninja', '-C', str(build), '-t', 'commands', candidates[0]],
                             capture_output=True, text=True, check=True).stdout.splitlines()[-1]
    tokens = shlex.split(command)
    # CMake may prefix the compiler with ccache. Preserve all real flags except
    # output/dependency/source/PCH arguments; each scan has one explicit input.
    if Path(tokens[0]).name == 'ccache':
        tokens.pop(0)
    flags = []
    i = 0
    while i < len(tokens):
        token = tokens[i]
        if token in {'-o', '-MF', '-MT', '-MQ', '-c', '-include-pch'}:
            i += 2
            continue
        if token in {'-MD', '-MMD', '-MP'}:
            i += 1
            continue
        flags.append(token)
        i += 1
    return flags


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--report-only', action='store_true')
    ap.add_argument('--manifest', default='docs/cut/G4-cssstyle-sources.txt')
    ap.add_argument('--output', default='build/closure/g4/includes.json')
    ap.add_argument('files', nargs='*')
    args = ap.parse_args()
    build = (ROOT / os.environ.get('BUILD_DIR', 'build/cut')).resolve()
    manifest = [line.split('#', 1)[0].strip() for line in (ROOT / args.manifest).read_text().splitlines()]
    manifest = {line for line in manifest if line}
    files = args.files or sorted(p for p in manifest if p.endswith(('.cpp', '.h')))
    for path in files:
        if path not in manifest or not (CORE / path).is_file():
            ap.error(f'not an existing manifest file: {path}')
    if not manifest or not files:
        ap.error('empty native manifest')
    flags = compiler_flags(build)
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
        if not path.is_file():
            raise ValueError(f'unresolved dependency: {path}')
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
        res = subprocess.run(flags + prefix + ['-MM', '-w', '-x', 'c++', str(CORE / file)],
                             capture_output=True, text=True, cwd=build)
        if res.returncode or ':' not in res.stdout:
            raise ValueError(f'scan failed: {file}: {res.stderr[-1000:]}')
        deps = shlex.split(res.stdout.replace('\\\n', ' ').split(':', 1)[1])
        violations = set()
        for dep in deps:
            mapped = source_path(Path(dep))
            for path in mapped if isinstance(mapped, list) else ([mapped] if mapped else []):
                if path != file and forbidden(path):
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
    bad = sum(bool(v) for v in results.values())
    total = sum(len(v) for v in results.values())
    distinct = len({v for values in results.values() for v in values})
    print(f'G4 includes: {bad}/{len(files)} files; {total} file/header violations; {distinct} distinct forbidden headers')
    dest = (ROOT / args.output).parent
    dest.mkdir(parents=True, exist_ok=True)
    (ROOT / args.output).write_text(json.dumps({'source': str(ROOT), 'build': str(build), 'compiler': flags, 'manifest': str(ROOT / args.manifest), 'files': results, 'violating_files': bad, 'violations': total, 'distinct_headers': distinct}, indent=2)+'\n')
    return 1 if bad and not args.report_only else 0


if __name__ == '__main__':
    sys.exit(main())
