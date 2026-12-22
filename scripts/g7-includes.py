#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""G7 per-TU include scan (docs/cut/G7-design.md 5.2), modelled on g2-model-includes.py.

Every .cpp of the G7 manifests (docs/cut/G7-{pagerun,axtree,docshot,paintcompose,stylecompose,margen,
pageview}-sources.txt) is scanned on its own with the compiler's -MM and the engine's real flags (the
compile command of a WebCore unified TU, or of Engine.cpp in the profile-selected tool for Source/Margen), as
extract-native.py does. Each header it reaches is classified by manifest (or as pixpaint/gpu by directory);
a TU fails on the headers its component must not include:
  pagerun       accessibility, docshot, the facade (margen, margen-tools), pageview, pixpaint, GPU
  axtree        pagerun, docshot, the facade, pageview, pixpaint, GPU
  docshot       pagerun, accessibility, the facade, pageview, pixpaint, GPU
  stylecompose  pagerun, accessibility, docshot, the facade, pageview, pixpaint, GPU
  paintcompose  as stylecompose; GPU only for entries tagged `compositing`
  margen        (the facade's native shim) any WebCore/ header and any header of another crate that its
                manifest does not tag `api`
  margen-tools, pageview  any engine header: only margen `api` headers, hostbridge and their own
Shared build preludes (Source/Margen/config.h, platform/PlatformExportMacros.h) are neutral. No allowlist.

Usage: g7-includes.py [--report-only] [FILE...]   (FILE: manifest entries; default every manifest .cpp)
BUILD_DIR selects the configured build (default build/cut). Writes build/closure/g7/g7-includes.json.
"""
import argparse
import collections
import concurrent.futures
import fnmatch
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / 'webkit/Source'
CORE = SOURCE / 'WebCore'
MARGEN = SOURCE / 'Margen'
COMPONENTS = ['pagerun', 'axtree', 'docshot', 'paintcompose', 'stylecompose', 'margen', 'pageview']
WEBCORE_TU = 'Source/WebCore/CMakeFiles/WebCore.dir/__/__/WebCore/DerivedSources/unified-sources/UnifiedSource-dom-1.cpp.o'
from g7_build import tool_target, configured_webcore_sources

def margen_tu(build):
    return f'Source/Margen/CMakeFiles/{tool_target(build)}.dir/Engine.cpp.o'
NEUTRAL = {'Source/Margen/config.h', 'platform/PlatformExportMacros.h'}
GPU_DIRS = ('platform/graphics/texmap/', 'platform/graphics/egl/', 'platform/graphics/gbm/',
            'platform/graphics/opengl/', 'platform/graphics/dmabuf/', 'platform/graphics/gstreamer/')
GPU_SKIA = ('SkiaGPU', 'SkiaAccelerated', 'SkiaCompositing', 'SkiaPaintingEngine', 'SkiaReplayCanvas',
            'SkiaRecordingResult', 'SkiaBackingStore', 'SkiaSerializedImageBuffer', 'ImageBufferSkiaAccelerated',
            'GraphicsContextGL', 'PlatformDisplay', 'GLContext', 'GLFence', 'GLDisplay')
ENGINE_OTHER = {'axtree', 'docshot', 'pagerun', 'paintcompose', 'stylecompose', 'pixpaint', 'gpu'}
FORBID = {
    'pagerun': {'axtree', 'docshot', 'margen', 'margen-tools', 'pageview', 'pixpaint', 'gpu'},
    'axtree': {'pagerun', 'docshot', 'margen', 'margen-tools', 'pageview', 'pixpaint', 'gpu'},
    'docshot': {'pagerun', 'axtree', 'margen', 'margen-tools', 'pageview', 'pixpaint', 'gpu'},
    'stylecompose': {'pagerun', 'axtree', 'docshot', 'margen', 'margen-tools', 'pageview', 'pixpaint', 'gpu'},
    'paintcompose': {'pagerun', 'axtree', 'docshot', 'margen', 'margen-tools', 'pageview', 'pixpaint', 'gpu'},
}


def read_manifest(component):
    """[(pattern, tag)] of docs/cut/G7-<component>-sources.txt."""
    path = ROOT / f'docs/cut/G7-{component}-sources.txt'
    if not path.is_file():
        raise SystemExit(f'g7-includes: ERROR: missing manifest {path.relative_to(ROOT)}')
    entries = []
    for line in path.read_text().splitlines():
        fields = line.split('#', 1)[0].split()
        if fields:
            entries.append((fields[0], fields[1] if len(fields) > 1 else ''))
    return entries


class Classifier:
    def __init__(self):
        self.exact = {}
        self.patterns = []
        for component in COMPONENTS:
            for pattern, tag in read_manifest(component):
                sub = tag if tag in ('margen-tools', 'hostbridge') else component
                api = tag == 'api'
                compositing = tag == 'compositing'
                if any(c in pattern for c in '*?['):
                    self.patterns.append((pattern, sub, api, compositing))
                else:
                    value = (sub, api, compositing)
                    if pattern in self.exact and self.exact[pattern] != value:
                        raise ValueError(f'conflicting manifest classifications: {pattern}')
                    self.exact[pattern] = value

    def manifest(self, name):
        hit = self.exact.get(name)
        matches = [(pattern, (sub, api, compositing)) for pattern, sub, api, compositing in self.patterns
                   if fnmatch.fnmatchcase(name, pattern)]
        if hit:
            matches.append((name, hit))
        if not matches:
            return None
        if len({value[0] for _, value in matches}) > 1:
            raise ValueError(f'conflicting manifest owners: {name}: {matches}')
        # Longer literal prefix wins; ties must agree. Independent of file ordering.
        specificity = lambda pattern: len(pattern.split('*', 1)[0].split('?', 1)[0].split('[', 1)[0])
        best = max(specificity(pattern) for pattern, _ in matches)
        values = {value for pattern, value in matches if specificity(pattern) == best}
        if len(values) != 1:
            raise ValueError(f'conflicting manifest tags: {name}: {matches}')
        return values.pop()

    def layer(self, name):
        """(component or pixpaint/gpu/webcore/None, is_api) of a header name in manifest notation."""
        if name in NEUTRAL:
            return None, False
        hit = self.manifest(name)
        if hit:
            return hit[0], hit[1]
        if name.startswith('platform/graphics/skia/'):
            return ('gpu' if Path(name).name.startswith(GPU_SKIA) else 'pixpaint'), False
        if name.startswith(GPU_DIRS):
            return 'gpu', False
        if not name.startswith('Source/Margen/'):
            return 'webcore', False
        return None, False


def violation(component, tu_compositing, layer, api, name):
    if layer is None or layer == component:
        return False
    if component in FORBID:
        if layer == 'gpu' and component == 'paintcompose' and tu_compositing:
            return False
        return layer in FORBID[component]
    if component == 'margen':
        if layer in ('hostbridge', 'margen-tools'):
            return layer == 'margen-tools'
        return not api  # any WebCore header, any other crate's header unless it is that crate's API
    # margen-tools, pageview: only margen's API, hostbridge and their own headers.
    if layer == 'hostbridge':
        return False
    if layer == 'margen':
        return not api
    return True


def compile_template(build, target):
    res = subprocess.run(['ninja', '-C', str(build), '-t', 'commands', target], capture_output=True, text=True)
    lines = res.stdout.strip().splitlines()
    if res.returncode or not lines:
        raise SystemExit(f'g7-includes: ERROR: cannot read the compile command of {target} in {build} (configure and build it first)')
    args = shlex.split(lines[-1])
    out, skip = [], 0
    for i, arg in enumerate(args):
        if skip:
            skip -= 1
            continue
        if arg.endswith('ccache'):
            continue
        if arg in ('-MD', '-MMD'):
            continue
        if arg in ('-MT', '-MF', '-o', '-c'):
            skip = 1
            continue
        if arg.startswith(('-include-pch', '-Xclang')):
            if arg in ('-include-pch', '-Xclang'):
                skip = 1
            continue
        out.append(arg)
    return out


def dependency_path(build, dep):
    path = Path(os.path.normpath(build / dep))
    if not path.is_file():
        raise ValueError(f'missing include dependency: {dep} (resolved as {path})')
    return path


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--report-only', action='store_true')
    ap.add_argument('files', nargs='*')
    args = ap.parse_args()
    build = (ROOT / os.environ.get('BUILD_DIR', 'build/cut')).resolve()
    classifier = Classifier()

    def tu_component(name):
        hit = classifier.manifest(name)
        return (hit[0], hit[2]) if hit else (None, False)

    def manifest_files():
        found = {name for name in classifier.exact if name.endswith('.cpp')}
        everything = [p.relative_to(CORE).as_posix() for p in CORE.rglob('*.cpp')]
        everything += ['Source/Margen/' + p.relative_to(MARGEN).as_posix() for p in MARGEN.rglob('*.cpp')]
        for pattern, *_ in classifier.patterns:
            found.update(n for n in everything if fnmatch.fnmatchcase(n, pattern))
        return sorted(found)

    def disk(name):
        return SOURCE / name[len('Source/'):] if name.startswith('Source/') else CORE / name

    files = args.files or manifest_files()
    for name in files:
        if classifier.manifest(name) is None or not disk(name).is_file() or not name.endswith('.cpp'):
            ap.error(f'not an existing manifest .cpp: {name}')

    webcore_flags = compile_template(build, WEBCORE_TU)
    margen_flags = compile_template(build, margen_tu(build))
    # Viewer TUs need SDL flags; never substitute Engine.cpp's flags for those.
    # The configured object inventory also identifies full-only tools absent in core.
    targets = subprocess.run(['ninja', '-C', str(build), '-t', 'targets', 'all'], capture_output=True, text=True)
    if targets.returncode:
        raise SystemExit(f'g7-includes: ERROR: cannot enumerate configured objects: {targets.stderr}')
    margen_objects = collections.defaultdict(list)
    prefix = 'Source/Margen/CMakeFiles/'
    for line in targets.stdout.splitlines():
        target = line.split(': ', 1)[0]
        if target.startswith(prefix) and '.dir/' in target and target.endswith('.cpp.o'):
            name = 'Source/Margen/' + target.split('.dir/', 1)[1][:-2]
            margen_objects[name].append(target)
    selected = tool_target(build)
    webcore_sources = configured_webcore_sources(build, CORE, targets.stdout.splitlines())
    source_flags, skipped = {}, []
    for name in files:
        if not name.startswith('Source/Margen/'):
            if name not in webcore_sources:
                skipped.append(name)
            continue
        choices = margen_objects.get(name, [])
        if not choices:
            skipped.append(name)
            continue
        chosen = next((t for t in choices if f'/{selected}.dir/' in t), choices[0])
        source_flags[name] = (margen_flags if f'/{selected}.dir/' in chosen else compile_template(build, chosen))
    files = [name for name in files if name not in skipped]
    for name in skipped:
        print(f'{name}: profile/port-disabled (no object in configured build)')

    by_base = collections.defaultdict(list)
    for path in CORE.rglob('*.h'):
        by_base[path.name].append(path)
    digests = {}

    def digest(path):
        if path not in digests:
            digests[path] = hashlib.sha256(path.read_bytes()).digest()
        return digests[path]

    forward = (build / 'WebCore/PrivateHeaders').resolve()

    def names(dep):
        """Manifest-notation names of a dependency (several for an ambiguous forwarding copy), [] if outside."""
        path = dependency_path(build, dep)
        real = path.resolve()
        for base, prefix in ((CORE, ''), (MARGEN, 'Source/Margen/')):
            if real.is_relative_to(base):
                return [prefix + real.relative_to(base).as_posix()]
        if real.is_relative_to(forward):
            matches = [p for p in by_base[real.name] if digest(p) == digest(real)]
            if not matches:
                return []  # a generated header exported through the forwarding directory
            return [p.relative_to(CORE).as_posix() for p in matches]
        return []

    def scan(name):
        component, compositing = tu_component(name)
        flags = source_flags[name] if name.startswith('Source/Margen/') else webcore_flags
        res = subprocess.run(flags + ['-MM', '-w', '-x', 'c++', str(disk(name))],
                             capture_output=True, text=True, cwd=build)
        if res.returncode or ':' not in res.stdout:
            raise ValueError(f'scan failed: {name}: {res.stderr[-1000:]}')
        deps = shlex.split(res.stdout.replace('\\\n', ' ').split(':', 1)[1])
        bad = {}
        for dep in deps:
            for header in names(dep):
                if header == name:
                    continue
                layer, api = classifier.layer(header)
                if violation(component, compositing, layer, api, header):
                    bad[header] = layer
        return name, component, bad

    results = {}
    try:
        with concurrent.futures.ThreadPoolExecutor(max_workers=int(os.environ.get('JOBS', '3'))) as pool:
            for name, component, bad in pool.map(scan, files):
                results[name] = {'component': component, 'violations': dict(sorted(bad.items()))}
                print(f'{name} [{component}]: {len(bad)} violations' + (': ' + ', '.join(sorted(bad)) if bad else ''))
    except (OSError, ValueError) as error:
        raise SystemExit(f'g7-includes: ERROR: {error}')

    summary = {}
    for name, r in results.items():
        s = summary.setdefault(r['component'], {'files': 0, 'violating_files': 0, 'violations': 0,
                                                 'by_layer': collections.Counter(), 'headers': collections.Counter()})
        s['files'] += 1
        s['violating_files'] += bool(r['violations'])
        s['violations'] += len(r['violations'])
        for header, layer in r['violations'].items():
            s['by_layer'][layer] += 1
            s['headers'][header] += 1
    total = sum(s['violations'] for s in summary.values())
    bad_files = sum(s['violating_files'] for s in summary.values())
    for component in COMPONENTS + ['margen-tools', 'hostbridge']:
        s = summary.get(component)
        if not s:
            continue
        print(f'G7 includes {component}: {s["violating_files"]}/{s["files"]} files; {s["violations"]} file/header violations; '
              f'{len(s["headers"])} distinct headers; by layer {dict(s["by_layer"].most_common())}')
        if s['headers']:
            print('   top: ' + ', '.join(f'{h} {c}' for h, c in s['headers'].most_common(10)))
    print(f'G7 includes: {bad_files}/{len(files)} files; {total} file/header violations')
    dest = ROOT / 'build/closure/g7'
    dest.mkdir(parents=True, exist_ok=True)
    out = {'files': results, 'profile_disabled': skipped, 'violating_files': bad_files, 'violations': total,
           'components': {c: {k: (dict(v) if isinstance(v, collections.Counter) else v) for k, v in s.items()}
                          for c, s in summary.items()}}
    (dest / ('g7-includes.json' if not args.files else 'g7-includes-selection.json')).write_text(json.dumps(out, indent=1) + '\n')
    return 1 if bad_files and not args.report_only else 0


if __name__ == '__main__':
    sys.exit(main())
