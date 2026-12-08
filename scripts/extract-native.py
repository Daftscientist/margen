#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Vendor the exact upstream files a native component needs into a crate directory.

For each translation unit it runs the compiler's dependency scan (-MM) with the engine's real flags,
then copies the sources and every non-system header they reach into DEST/native/, mirroring the
upstream layout (Source/WTF/wtf/..., Source/WebCore/css/parser/..., ...). Build-tree copies of headers
(WTF/Headers, WebCore/PrivateHeaders, bmalloc/Headers) are mapped back to their upstream source path,
and the content is checked to be identical. Headers that only exist in the build tree (generated) go to
native/generated/<path relative to the build dir>. A MANIFEST.tsv records upstream path and sha256 of
every file so the vendored copy can be verified and re-derived.

Usage: extract-native.py --repo REPO --build BUILD --flags FLAGSFILE --dest DIR [--exclude REGEX] SOURCE.cpp [...]
       (SOURCE paths relative to REPO/webkit/ or absolute; @file reads a list)
"""
import argparse
import concurrent.futures
import hashlib
import os
import re
import shlex
import shutil
import subprocess
import sys


def sha(path):
    return hashlib.sha256(open(path, 'rb').read()).hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--repo', required=True)
    ap.add_argument('--build', required=True)
    ap.add_argument('--flags', required=True)
    ap.add_argument('--dest', required=True)
    ap.add_argument('--exclude', default=None)
    ap.add_argument('--map', action='append', default=[], help='SRC=DEST: vendor a specific (hand-adjusted) file to native/DEST')
    ap.add_argument('--extra-glob', action='append', default=[], help='glob relative to webkit/ of extra files to vendor (public header set)')
    ap.add_argument('--extra', action='append', default=[], help='extra upstream file (relative to webkit/) to vendor as is')
    ap.add_argument('sources', nargs='+')
    a = ap.parse_args()

    repo, build = os.path.realpath(a.repo), os.path.realpath(a.build)
    webkit = os.path.join(repo, 'webkit')
    flags = shlex.split(open(a.flags).read())
    sources = []
    for s in a.sources:
        if s.startswith('@'):
            sources += [l.strip() for l in open(s[1:]) if l.strip()]
        else:
            sources.append(s)
    sources = [os.path.join(build, s[6:]) if s.startswith('build:') else (s if os.path.isabs(s) else os.path.join(webkit, s)) for s in sources]
    exclude = re.compile(a.exclude) if a.exclude else None

    def scan(src):
        cmd = flags + ['-MM', '-MG', '-w', src]
        # -MM output: "target: dep dep \ ..." ; run in the build dir (flags may contain relative paths)
        res = subprocess.run(cmd, capture_output=True, text=True, cwd=build)
        if res.returncode != 0:
            return src, None, res.stderr[-400:]
        text = res.stdout.replace('\\\n', ' ')
        deps = text.split(':', 1)[1].split()
        return src, deps, None

    deps_all = {}
    with concurrent.futures.ThreadPoolExecutor(max_workers=int(os.environ.get('JOBS', '3'))) as ex:
        for src, deps, err in ex.map(scan, sources):
            if deps is None:
                print('scan failed:', src, err, file=sys.stderr)
                sys.exit(1)
            deps_all[src] = deps

    # index of upstream headers by basename for mapping build-tree copies back to source paths
    needed = set()
    for deps in deps_all.values():
        needed.update(os.path.normpath(d if os.path.isabs(d) else os.path.join(build, d)) for d in deps)
    for e in a.extra:
        needed.add(os.path.join(webkit, e))
    import glob
    for g in a.extra_glob:
        for f in glob.glob(os.path.join(webkit, g), recursive=True):
            needed.add(os.path.normpath(f))

    forwarding_roots = [os.path.join(build, p) for p in ('WTF/Headers', 'WebCore/PrivateHeaders', 'bmalloc/Headers',
                                                         'bmalloc/PrivateHeaders', 'PAL/Headers')]
    by_base = {}
    for top in ('WebCore', 'WTF', 'bmalloc', 'PAL'):
        for root, _, files in os.walk(os.path.join(webkit, 'Source', top)):
            for f in files:
                if f.endswith(('.h', '.hpp', '.inc')):
                    by_base.setdefault(f, []).append(os.path.join(root, f))

    dest = os.path.join(a.dest, 'native')
    special = {os.path.normpath(m.split('=', 1)[0]): m.split('=', 1)[1] for m in a.map}
    manifest = []
    forwarding = []
    problems = []
    for path in sorted(needed):
        if exclude and exclude.search(path):
            continue
        if path.startswith(('/usr/', '/opt/')):
            continue
        if path in special:
            pass
        if path in special:
            target = os.path.join(dest, special[path])
            origin = 'margen-config:' + special[path]
        elif path.startswith(webkit + os.sep):
            rel = os.path.relpath(path, webkit)
            target = os.path.join(dest, rel)
            origin = rel
        elif path.startswith(build + os.sep):
            brel = os.path.relpath(path, build)
            if any(path.startswith(r + os.sep) for r in forwarding_roots):
                base = os.path.basename(path)
                real = os.path.realpath(path)
                if real.startswith(webkit + os.sep):
                    same = [real]  # forwarding header is a symlink to the upstream file
                else:
                    same = [c for c in by_base.get(base, []) if os.path.getsize(c) == os.path.getsize(path) and sha(c) == sha(path)]
                if not same:
                    # generated header that happens to be exported through the forwarding directory
                    twin = os.path.join(build, 'WebCore', 'DerivedSources', base)
                    if os.path.isfile(twin) and sha(twin) == sha(path) and brel.startswith('WebCore/PrivateHeaders/'):
                        # The export is a byte-identical copy of the DerivedSources header. Vendor the original once and forward to it, so a
                        # translation unit that includes both spellings sees one file (the headers use #pragma once, which keys on the file).
                        twin_rel = os.path.join('generated', 'WebCore', 'DerivedSources', base)
                        target = os.path.join(dest, twin_rel)
                        os.makedirs(os.path.dirname(target), exist_ok=True)
                        if not os.path.exists(target):
                            shutil.copy2(twin, target)
                        manifest.append((os.path.relpath(target, a.dest), 'build:WebCore/DerivedSources/' + base, sha(twin)))
                        forwarding.append(('WebCore/' + os.path.relpath(path, os.path.join(build, 'WebCore', 'PrivateHeaders', 'WebCore')), twin_rel))
                        continue
                    target = os.path.join(dest, 'generated', brel)
                    origin = 'build:' + brel
                    os.makedirs(os.path.dirname(target), exist_ok=True)
                    if not os.path.exists(target):
                        shutil.copy2(path, target)
                    manifest.append((os.path.relpath(target, a.dest), origin, sha(path)))
                    continue
                fwd_root = next(r for r in forwarding_roots if path.startswith(r + os.sep))
                fwd_name = os.path.relpath(path, os.path.dirname(fwd_root)) if False else None
                if len(same) > 1:
                    # prefer the twin whose directory matches the forwarding path (wtf/text/X.h -> Source/WTF/wtf/text/X.h)
                    tail = brel.split('/', 2)[2] if brel.count('/') >= 2 else base
                    pref = [c for c in same if c.endswith('/' + tail)]
                    same = pref or same
                fwd_name = os.path.relpath(path, fwd_root)
                fwd_prefix = {'WebCore/PrivateHeaders': 'WebCore', 'WTF/Headers': 'wtf', 'bmalloc/Headers': 'bmalloc',
                              'bmalloc/PrivateHeaders': 'bmalloc', 'PAL/Headers': 'pal'}[os.path.relpath(fwd_root, build)]
                fwd_name = fwd_prefix + '/' + fwd_name if not fwd_name.startswith(fwd_prefix + '/') else fwd_name
                path = same[0]
                rel = os.path.relpath(path, webkit)
                forwarding.append((fwd_name, rel))
                target = os.path.join(dest, rel)
                origin = rel
            else:
                target = os.path.join(dest, 'generated', brel)
                origin = 'build:' + brel
        else:
            problems.append('outside tree: ' + path)
            continue
        if not os.path.exists(path):
            problems.append('missing ' + path)
            continue
        os.makedirs(os.path.dirname(target), exist_ok=True)
        if not os.path.exists(target):
            shutil.copy2(path, target)
        manifest.append((os.path.relpath(target, a.dest), origin, sha(path)))

    # the sources themselves (generated ones come from the build tree)
    def vend(src):
        if src.startswith(build + os.sep):
            brel = os.path.relpath(src, build)
            return os.path.join(dest, 'generated', brel), 'build:' + brel
        rel = os.path.relpath(src, webkit)
        return os.path.join(dest, rel), rel

    for src in sources:
        target, origin = vend(src)
        os.makedirs(os.path.dirname(target), exist_ok=True)
        shutil.copy2(src, target)
        manifest.append((os.path.relpath(target, a.dest), origin, sha(src)))

    manifest = sorted(set(manifest))
    with open(os.path.join(a.dest, 'native', 'MANIFEST.tsv'), 'w') as f:
        f.write('vendored\tupstream\tsha256\n')
        for row in manifest:
            f.write('\t'.join(row) + '\n')
    with open(os.path.join(a.dest, 'native', 'forwarding.tsv'), 'w') as f:
        for name, rel in sorted(set(forwarding)):
            f.write('%s\t%s\n' % (name, rel))
    with open(os.path.join(a.dest, 'native', 'UPSTREAM.md'), 'w') as f:
        f.write("# Vendored upstream sources\n\n"
                "Everything under `Source/` in this directory is an unmodified copy of files from WebKit "
                "(WebKitGTK 2.54.3, tag `webkitgtk-2.54.3-pristine` in the Margen repository), kept at its upstream path with its original "
                "copyright and licence headers (BSD-2-Clause or LGPL-2.1-or-later per file). `MANIFEST.tsv` lists every file with its "
                "upstream path and sha256; files under `generated/` were produced by the WebKit build from upstream inputs; files under "
                "`config/` are Margen-maintained configuration. Regenerate with `scripts/extract-native.py` (do not edit by hand).\n")
    # sources list (relative to the crate) for build.rs
    with open(os.path.join(a.dest, 'native', 'sources.txt'), 'w') as f:
        for src in sorted(sources):
            f.write(os.path.relpath(vend(src)[0], a.dest) + '\n')
    total = sum(os.path.getsize(os.path.join(a.dest, m[0])) for m in manifest)
    print('vendored %d files (%.1f MB), %d sources' % (len(manifest), total / 1e6, len(sources)))
    for p in problems:
        print('PROBLEM', p, file=sys.stderr)
    sys.exit(1 if problems else 0)


main()
