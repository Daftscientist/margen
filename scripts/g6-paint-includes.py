#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Per-TU G6 paint dependency scan, using extract-native.py's -MM -MG scan and engine flags.

FILE arguments must be manifest entries; with no arguments scan every gated manifest file.
BUILD_DIR selects the configured parity build (default build/g1, the full profile).
G6_CORE_BUILD_DIR names the configured core-profile build (default build/profile-core);
when it is configured, each file is also scanned with its defines and the violations of
both profiles are united, so USE(MARGEN_GPU) and !USE(MARGEN_GPU) branches are covered.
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

import engine_tree

ROOT = Path(__file__).resolve().parent.parent
# Every file lives once, in its crate or in webkit/ (engine_tree.py); WebCore and Skia are spread over several directories.
CORE_DIRS = engine_tree.upstream_dirs(ROOT, 'Source/WebCore')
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
        if path not in manifest or engine_tree.locate(ROOT, 'WebCore/' + path) is None:
            ap.error(f'not an existing manifest file: {path}')
    # Use each configured engine's compiler command, including the selected profile's
    # cmakeconfig.h and defines. The native cssparse flags intentionally use a fixed
    # configuration and cannot represent full/core engine conditional includes.
    def engine_flags(build):
        target = 'Source/WebCore/CMakeFiles/WebCore.dir/__/__/WebCore/DerivedSources/unified-sources/UnifiedSource-dom-1.cpp.o'
        try:
            if not (build / 'cmakeconfig.h').is_file():
                raise ValueError(f'not a configured engine build: {build}')
            commands = subprocess.run(['ninja', '-C', str(build), '-t', 'commands', target],
                                      capture_output=True, text=True, check=True).stdout.splitlines()
            flags = shlex.split(commands[-1])
            if Path(flags[0]).name == 'ccache':
                flags.pop(0)
            # Keep the compiler, defines, include paths and language options; remove
            # only the original source/object and dependency-file output arguments.
            cleaned = []
            tokens = iter(flags)
            for token in tokens:
                if token in {'-o', '-c', '-MT', '-MF', '-MQ'}:
                    next(tokens)
                elif token not in {'-MD', '-MMD', '-MP'}:
                    cleaned.append(token)
            return cleaned
        except (OSError, ValueError, IndexError, StopIteration, subprocess.CalledProcessError) as error:
            ap.error(f'cannot read configured engine flags: {error}')

    def profile(build):
        text = (build / 'cmakeconfig.h').read_text()
        return 'full' if '#define USE_MARGEN_GPU 1' in text else 'core'

    builds = {build: engine_flags(build)}
    core_build = (ROOT / os.environ.get('G6_CORE_BUILD_DIR', 'build/profile-core')).resolve()
    if core_build != build and (core_build / 'cmakeconfig.h').is_file():
        builds[core_build] = engine_flags(core_build)
    profiles = [f'{profile(b)} ({b.relative_to(ROOT) if b.is_relative_to(ROOT) else b})' for b in builds]
    print('G6 include profiles: ' + ', '.join(profiles))
    if {profile(b) for b in builds} != {'full', 'core'}:
        print('  note: only one engine profile is configured; configure the other (scripts/configure.sh --profile core) to scan both')
    # Forwarding headers are copies in this build. Resolve ambiguous basenames by content,
    # as extract-native.py does, rather than confusing Style::Image with platform Image.
    by_base = collections.defaultdict(list)
    for core in CORE_DIRS:
        for path in core.rglob('*.h'):
            by_base[path.name].append(path)
    digest_cache = {}

    def digest(path):
        if path not in digest_cache:
            digest_cache[path] = hashlib.sha256(path.read_bytes()).digest()
        return digest_cache[path]

    def core_relative(path):
        return engine_tree.upstream_path(ROOT, path)[len('WebCore/'):]

    def source_path(path, build):
        if not path.is_absolute() and len(path.parts) == 1 and not (build / path).exists():
            # -MG names a header the engine flags cannot resolve by its bare name; attribute it to
            # every source header with that basename (conservative, like the forwarding case).
            candidates = by_base[path.name]
            if not candidates:
                raise ValueError(f"unresolved dependency: {path}")
            return [core_relative(p) for p in candidates]
        path = (build / path).resolve()
        upstream = engine_tree.upstream_path(ROOT, path)
        if upstream and upstream.startswith('WebCore/'):
            return upstream[len('WebCore/'):]
        forward = build / 'WebCore/PrivateHeaders'
        if path.is_relative_to(forward):
            candidates = by_base[path.name]
            matches = [p for p in candidates if digest(p) == digest(path)]
            if not matches:
                raise ValueError(f'cannot map forwarding header {path}')
            # Include every matching source location conservatively; relocation removes duplicates.
            return [core_relative(p) for p in matches]
        if upstream and upstream.startswith('ThirdParty/skia/'):
            return upstream
        if not path.exists():
            raise ValueError(f'unresolved dependency: {path}')
        return None

    def scan(file):
        prefix = ['-include', 'config.h'] if not file.endswith('.cpp') else []
        violations = set()
        for build, flags in builds.items():
            violations |= scan_profile(file, build, flags + prefix)
        return file, sorted(violations)

    def scan_profile(file, build, flags):
        res = subprocess.run(flags + ['-MM', '-MG', '-w', '-x', 'c++', str(engine_tree.locate(ROOT, 'WebCore/' + file))],
                             capture_output=True, text=True, cwd=build)
        if res.returncode or ':' not in res.stdout:
            raise ValueError(f'scan failed: {file} ({build}): {res.stderr[-1000:]}')
        deps = shlex.split(res.stdout.replace('\\\n', ' ').split(':', 1)[1])
        violations = set()
        for dep in deps:
            mapped = source_path(Path(dep), build)
            for path in mapped if isinstance(mapped, list) else ([mapped] if mapped else []):
                if path != file and forbidden(path, manifest[file], manifest):
                    violations.add(path)
        return violations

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
