#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""One file, one owner: every engine source file lives in exactly one crate.

The crates hold the engine's C++ under crates/<crate>/native/, in the upstream layout (native/Source/WebCore/..., native/Source/WTF/...,
native/generated/... for files the engine build generates). A crate that needs a file of a crate below it reaches it through that crate's
include root (margen-build publishes the roots through Cargo `links` metadata); it never keeps a copy. Two copies of a header drift apart,
and two crates compiling the same translation unit define the same symbols twice, so the workspace could not link them together.

Fails (exit 1) when
  - the same path exists under two crates' native/ (each crate's records, native/sources.txt, native/forwarding.tsv and
    native/PROVENANCE.tsv, are not engine code and are not compared),
  - a native/sources.txt line names a file that is not in that crate, or lists a translation unit twice,
  - a native/forwarding.tsv line forwards to a file that is not in that crate (each crate declares the <WebCore/X.h>-style names of its own
    headers; margen-build writes the forwarding headers of every crate on the include path), or two crates declare the same name,
  - a crate file under native/Source/ still has its original at the same path under webkit/ (webkit/ holds only the code no crate owns yet).
On a clean tree the per-crate translation units are cross-checked against scripts/g7-partition.py's crate_sources() (the G7 partition
check, part a), so the two scripts cannot drift apart. A crate that has no native/sources.txt (margen-skia reads Skia's list from the
CMakeLists.txt it holds) lists no translation units there and is left out of the comparison.

Usage: check-one-owner.py [--root DIR]   check the tree at DIR (default: this repository)
       check-one-owner.py --selftest     build a temporary tree per failure class and assert each fails
"""
import argparse
import collections
import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
# Per-crate records under native/: what the crate compiles, the header names it exports, where its files came from. Not engine code.
RECORDS = {'sources.txt', 'forwarding.tsv', 'PROVENANCE.tsv'}


def native_crates(root):
    """The crates that have a native/ directory, sorted by name."""
    groups = [root / 'crates', root / 'crates' / 'support', root / 'crates' / 'internal']
    found = [p for g in groups if g.is_dir() for p in g.iterdir() if (p / 'native').is_dir()]
    return sorted(found, key=lambda p: p.name)


def native_files(crate):
    """Paths of the crate's engine files, relative to its native/ directory (records excluded)."""
    native = crate / 'native'
    paths = (p.relative_to(native).as_posix() for p in native.rglob('*') if p.is_file())
    return {rel for rel in paths if rel not in RECORDS}


def lines(path):
    return [line.strip() for line in path.read_text().splitlines() if line.strip()] if path.is_file() else []


def check_crate_records(crate, files, errors):
    """sources.txt and forwarding.tsv of one crate: every entry names a file of this crate. Returns (TU paths, forwarding names)."""
    tus, seen = [], set()
    for number, line in enumerate(lines(crate / 'native/sources.txt'), 1):
        rel = line[len('native/'):] if line.startswith('native/') else None
        if rel is None or rel not in files:
            errors.append(f'{crate.name}: native/sources.txt:{number}: {line} is not a file of this crate')
            continue
        if rel in seen:
            errors.append(f'{crate.name}: native/sources.txt:{number}: {line} is listed twice')
            continue
        seen.add(rel)
        tus.append(rel)
    names = []
    for number, line in enumerate(lines(crate / 'native/forwarding.tsv'), 1):
        name, _, rel = line.partition('\t')
        if rel not in files:
            errors.append(f'{crate.name}: native/forwarding.tsv:{number}: {name} forwards to {rel or "nothing"}, which is not a file of this crate')
            continue
        names.append(name)
    return tus, names


def g7_name(rel):
    """The upstream name g7-partition.py gives a crate file: Source/... as it is, generated/<path> as build:<path>."""
    return 'build:' + rel[len('generated/'):] if rel.startswith('generated/') else rel


def g7_crate_sources(root):
    """scripts/g7-partition.py's crate_sources() evaluated on `root` (its module ROOT pointed there)."""
    path = ROOT / 'scripts/g7-partition.py'
    spec = importlib.util.spec_from_file_location('g7_partition', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    module.ROOT = root
    return module.crate_sources()


def check(root):
    errors = []
    holders = collections.defaultdict(list)
    exporters = collections.defaultdict(list)
    tus_by_crate, counts = {}, {}
    for crate in native_crates(root):
        files = native_files(crate)
        for rel in files:
            holders[rel].append(crate.name)
        tus, names = check_crate_records(crate, files, errors)
        # A crate without a sources.txt (margen-skia: Skia's own CMakeLists.txt lists what it compiles) has no list to compare.
        if (crate / 'native/sources.txt').is_file():
            tus_by_crate[crate.name] = tus
        for name in names:
            exporters[name].append(crate.name)
        counts[crate.name] = (len(files), len(tus))
        for rel in sorted(files):
            if rel.startswith('Source/') and (root / 'webkit' / rel).exists():
                errors.append(f'{crate.name}: native/{rel} still has its original webkit/{rel} (remove the webkit/ copy: the crate is the source)')
    shared = {rel: names for rel, names in holders.items() if len(names) > 1}
    for rel in sorted(shared):
        errors.append(f'native/{rel} is in more than one crate: {", ".join(shared[rel])} (keep it only in the lowest crate that needs it)')
    for name in sorted(n for n, crates in exporters.items() if len(crates) > 1):
        errors.append(f'forwarding name {name} is declared by more than one crate: {", ".join(exporters[name])}')
    print(f'check-one-owner: {sum(f for f, _ in counts.values())} files in {len(counts)} crates, {len(shared)} in more than one crate, '
          f'{sum(t for _, t in counts.values())} translation units')
    for name, (files, tus) in counts.items():
        print(f'  {name}: {files} files, {tus} translation units')
    if not errors:
        # Only on a clean tree: g7-partition.py's crate_sources() exits on the first malformed line.
        g7 = g7_crate_sources(root)
        ours = {name: [g7_name(rel) for rel in tus] for name, tus in tus_by_crate.items()}
        g7_total = sum(len(tus) for tus in g7.values())
        if g7 != ours:
            errors.append(f'translation units differ from g7-partition.py crate_sources() ({g7_total} TUs in {len(g7)} crates)')
        else:
            print(f'check-one-owner: matches g7-partition.py crate_sources() ({g7_total} TUs in {len(g7)} crates)')
    for error in errors:
        print(f'check-one-owner: ERROR: {error}', file=sys.stderr)
    return 1 if errors else 0


def selftest():
    def write_tree(root, crates, webkit):
        for name, (files, sources, forwarding) in crates.items():
            native = root / 'crates' / name / 'native'
            native.mkdir(parents=True)
            (root / 'crates' / name / 'Cargo.toml').write_text(f'[package]\nname = "{name}"\n')
            for rel in files:
                (native / rel).parent.mkdir(parents=True, exist_ok=True)
                (native / rel).write_text(f'// {rel}\n')
            if sources is not None:
                (native / 'sources.txt').write_text(''.join(f'native/{s}\n' for s in sources))
                (native / 'forwarding.tsv').write_text(''.join(f'{n}\t{rel}\n' for n, rel in forwarding))
            (native / 'PROVENANCE.tsv').write_text('file\tmoved_from\twebkitgtk_2_54_3\tpristine_path\tmargen_commits\n')
        for rel in webkit:
            (root / 'webkit' / rel).parent.mkdir(parents=True, exist_ok=True)
            (root / 'webkit' / rel).write_text('// original\n')

    # Two crates; every crate has the three records, which must not count as files in two crates.
    a = (['Source/WTF/wtf/A.cpp', 'Source/WTF/wtf/A.h'], ['Source/WTF/wtf/A.cpp'], [])
    b = (['Source/WebCore/b/B.cpp', 'Source/WebCore/b/B.h', 'generated/WebCore/DerivedSources/N.cpp'],
         ['Source/WebCore/b/B.cpp', 'generated/WebCore/DerivedSources/N.cpp'], [('WebCore/B.h', 'Source/WebCore/b/B.h')])
    clean = {'a': a, 'b': b}
    # A crate whose translation units come from a build-time list: files, and no sources.txt or forwarding.tsv.
    unlisted = (['Source/ThirdParty/t/T.cpp', 'Source/ThirdParty/t/T.h'], None, None)

    def plus(files, sources=(), forwarding=()):
        return {**clean, 'c': (list(files), list(sources), list(forwarding))}

    cases = {
        'clean tree': (clean, (), 0),
        'crate without a sources.txt': ({**clean, 't': unlisted}, (), 0),
        'unclaimed code left in webkit/': (clean, ('Source/WebCore/other/Other.cpp',), 0),
        'header in two crates': (plus(['Source/WTF/wtf/A.h']), (), 1),
        'translation unit in two crates': (plus(['Source/WebCore/b/B.cpp'], ['Source/WebCore/b/B.cpp']), (), 1),
        'translation unit twice in one crate': (plus(['Source/WebCore/c/C.cpp'], ['Source/WebCore/c/C.cpp'] * 2), (), 1),
        'sources.txt line without its file': (plus(['Source/WebCore/c/C.cpp'], ['Source/WebCore/c/C.cpp', 'Source/WebCore/c/Gone.cpp']), (), 1),
        'forwarding to a file of another crate': (plus(['Source/WebCore/c/C.h'], [], [('WebCore/B.h', 'Source/WebCore/b/B.h')]), (), 1),
        'forwarding name declared twice': (plus(['Source/WebCore/c/B.h'], [], [('WebCore/B.h', 'Source/WebCore/c/B.h')]), (), 1),
        'webkit/ original of a crate file still present': (clean, ('Source/WebCore/b/B.h',), 1),
    }
    failed = 0
    for name, (crates, webkit, expected) in cases.items():
        with tempfile.TemporaryDirectory(prefix='check-one-owner.') as tmp:
            root = Path(tmp)
            write_tree(root, crates, webkit)
            run = subprocess.run([sys.executable, __file__, '--root', str(root)], capture_output=True, text=True)
        ok = (run.returncode == 0) if expected == 0 else (run.returncode == 1)
        print(f'selftest: {"ok  " if ok else "FAIL"} {name}: exit {run.returncode} (expected {expected})')
        if not ok:
            failed += 1
            print(run.stdout + run.stderr, file=sys.stderr)
    print(f'selftest: {len(cases) - failed}/{len(cases)} passed')
    return 1 if failed else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n', 1)[0])
    parser.add_argument('--root', type=Path, default=ROOT, help='repository root to check (default: this repository)')
    parser.add_argument('--selftest', action='store_true', help='assert each failure class exits non-zero')
    args = parser.parse_args()
    return selftest() if args.selftest else check(args.root.resolve())


if __name__ == '__main__':
    sys.exit(main())
