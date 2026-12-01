#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Per-TU G6 paint dependency scan, using extract-native.py's -MM -MG scan and engine flags.

FILE arguments must be manifest entries; with no arguments scan every manifest .cpp.
BUILD_DIR selects the configured parity build (default build/g1).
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
             'history', 'rendering', 'layout', 'animation', 'css', 'style'}


GPU_HEADERS = {'PlatformDisplay.h', 'GLContext.h', 'GLFence.h', 'GLDisplay.h', 'SkiaGPUTypes.h',
               'SkiaGLContext.h', 'SkiaGPUAtlas.h', 'SkiaPaintingEngine.h', 'SkiaRecordingResult.h',
               'SkiaReplayCanvas.h', 'SkiaSerializedImageBuffer.h', 'ImageBufferSkiaAcceleratedBackend.h'}


def forbidden(path, owner, manifest):
    if owner not in {'gfxtypes', 'paintlist', 'pixpaint'}:
        return False
    parts = Path(path).parts
    if path.startswith('ThirdParty/skia/'):
        return owner in {'gfxtypes', 'paintlist'} or (owner == 'pixpaint' and '/gpu/' in path)
    if parts[0] in FORBIDDEN:
        return True
    component = manifest.get(path)
    if owner in {'gfxtypes', 'paintlist'}:
        higher = {'pixpaint', 'pixpaint-gpu', 'textshape', 'imgcodec'}
        if owner == 'gfxtypes':
            higher.add('paintlist')
        return component in higher
    return owner == 'pixpaint' and (component == 'pixpaint-gpu' or Path(path).name in GPU_HEADERS or '/skia/gpu/' in path)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--report-only', action='store_true')
    ap.add_argument('files', nargs='*')
    args = ap.parse_args()
    build = (ROOT / os.environ.get('BUILD_DIR', 'build/g1')).resolve()
    manifest = {}
    for number, line in enumerate((ROOT / 'docs/cut/G6-paint-sources.txt').read_text().splitlines(), 1):
        line = line.split('#', 1)[0].strip()
        if not line:
            continue
        owner, path = line.split()
        if owner not in {'gfxtypes', 'paintlist', 'pixpaint', 'pixpaint-gpu', 'textshape', 'imgcodec'} or path in manifest:
            ap.error(f'invalid or duplicate manifest row {number}: {line}')
        manifest[path] = owner
    # Include the headers too: unused declarations can otherwise conceal an upward edge.
    files = args.files or sorted(p for p, owner in manifest.items() if owner in {'gfxtypes', 'paintlist', 'pixpaint'})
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
        if not path.is_absolute() and len(path.parts) == 1 and not (build / path).exists():
            # -MG names a header the engine flags cannot resolve by its bare name; attribute it to
            # every source header with that basename (conservative, like the forwarding case).
            candidates = by_base[path.name]
            if not candidates:
                raise ValueError(f"unresolved dependency: {path}")
            return [p.relative_to(CORE).as_posix() for p in candidates]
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
        skia = ROOT / 'webkit/Source/ThirdParty/skia'
        if path.is_relative_to(skia):
            return 'ThirdParty/skia/' + path.relative_to(skia).as_posix()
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
                if path != file and forbidden(path, manifest[file], manifest):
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
    print(f'G6 includes: {bad}/{len(files)} files; {total} file/header violations; {distinct} distinct forbidden headers')
    for owner in ['gfxtypes', 'paintlist', 'pixpaint', 'pixpaint-gpu', 'textshape', 'imgcodec']:
        subset = [v for file, v in results.items() if manifest[file] == owner]
        if subset:
            print(f'  {owner}: {sum(bool(v) for v in subset)}/{len(subset)} files; {sum(map(len, subset))} file/header violations')
    dest = ROOT / 'build/closure'
    dest.mkdir(parents=True, exist_ok=True)
    (dest / 'g6-includes.json').write_text(json.dumps({'files': results, 'violating_files': bad, 'violations': total, 'distinct_headers': distinct}, indent=2)+'\n')
    return 1 if bad and not args.report_only else 0


if __name__ == '__main__':
    sys.exit(main())
