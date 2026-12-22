#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Per-TU cssmodel dependency scan, using extract-native.py's -MM -MG scan and cssparse flags.

FILE arguments must be manifest entries; with no arguments scan every manifest .cpp.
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
FORBIDDEN = {'dom', 'html', 'svg', 'xml', 'page', 'loader', 'editing', 'accessibility',
             'history', 'rendering', 'layout', 'animation'}


# G2 R step 6: the model is a set of directories now that the CSSOM, font runtime, selector matching and query evaluation
# left css/. css/ (without the generator fixtures), style/values/ and style/calc/ are the model, except the style images
# (style/values/images/kinds/, renderer-free image descriptions that belong to style) and the style-only value files that
# the manifest records as "# style-only:" comments. The manifest remains the record (and the vendoring list); the scan
# fails when it differs from the directory-derived set.
MODEL_DIRS = ('css/', 'style/values/', 'style/calc/')
EXCLUDED_DIRS = ('css/scripts/', 'style/values/images/kinds/')
RELOCATED = ('dom/cssom/', 'style/fonts/', 'style/selectors/', 'style/query/')


def model_from_directories(manifest_lines):
    style_only = set()
    for line in manifest_lines:
        if line.startswith('# style-only:'):
            style_only.add(line.split(':', 1)[1].split('(')[0].strip())
    found = set()
    for path in CORE.rglob('*'):
        if path.suffix in {'.h', '.cpp'} and path.is_file():
            rel = path.relative_to(CORE).as_posix()
            if rel.startswith(MODEL_DIRS) and not rel.startswith(EXCLUDED_DIRS) and rel not in style_only:
                found.add(rel)
    return found


def forbidden(path):
    parts = Path(path).parts
    return parts[0] in FORBIDDEN or (parts[0] == 'style' and (len(parts) < 2 or parts[1] not in {'values', 'calc'}))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--report-only', action='store_true')
    ap.add_argument('files', nargs='*')
    args = ap.parse_args()
    build = (ROOT / os.environ.get('BUILD_DIR', 'build/cut')).resolve()
    manifest_lines = (ROOT / 'docs/cut/G2-cssmodel-sources.txt').read_text().splitlines()
    manifest = {line for line in (line.split('#', 1)[0].strip() for line in manifest_lines) if line}
    derived = model_from_directories(manifest_lines)
    if derived != manifest:
        extra, missing = sorted(derived - manifest), sorted(manifest - derived)
        raise SystemExit('ERROR: docs/cut/G2-cssmodel-sources.txt differs from the directory-derived model set: '
                         f'{len(extra)} in directories only {extra[:5]}, {len(missing)} in the manifest only {missing[:5]}')
    files = args.files or sorted(p for p in manifest if p.endswith('.cpp'))
    for path in files:
        if path not in manifest or not (CORE / path).is_file():
            ap.error(f'not an existing manifest file: {path}')
    flag_text = (ROOT / 'scripts/native/cssparse.flags').read_text()
    flag_text = flag_text.replace('@REPO@/build/htmlcss', str(build)).replace('@REPO@', str(ROOT))
    flags = shlex.split(flag_text)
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
    print(f'G2 includes: {bad}/{len(files)} files; {total} file/header violations; {distinct} distinct forbidden headers')
    into = [h for values in results.values() for h in values if h.startswith(RELOCATED)]
    print(f'  of which into the css components that G2 R relocated ({", ".join(d.rstrip("/") for d in RELOCATED)}): '
          f'{len(into)} file/header violations; {len(set(into))} distinct headers (before R these were css/ files and were not counted)')
    dest = ROOT / 'build/closure'
    dest.mkdir(parents=True, exist_ok=True)
    (dest / 'g2-includes.json').write_text(json.dumps({'files': results, 'violating_files': bad, 'violations': total, 'distinct_headers': distinct}, indent=2)+'\n')
    return 1 if bad and not args.report_only else 0


if __name__ == '__main__':
    sys.exit(main())
