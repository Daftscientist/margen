#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""One TU, one owner: every upstream translation unit is compiled by exactly one crate.

Each crate's native/sources.txt lists the vendored files its build script compiles; its native/MANIFEST.tsv
maps each vendored path to the upstream (webkit/) path it was copied from. Two crates compiling the same
upstream TU define the same symbols twice, so the workspace cannot link them together.

Fails (exit 1) when
  - an upstream TU is owned by two crates (or listed twice in one crate's sources.txt), or
  - a sources.txt line has no MANIFEST.tsv row (or the crate has sources.txt but no MANIFEST.tsv).
On a clean tree the per-crate mapping is cross-checked against scripts/g7-partition.py's crate_sources()
(the G7 partition check, part a), so the two scripts cannot drift apart.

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


def read_manifest(path):
    """MANIFEST.tsv: header row, then `vendored<TAB>upstream<TAB>sha256` (same parsing as g7-partition.py)."""
    rows = {}
    for line in path.read_text().splitlines()[1:]:
        parts = line.split('\t')
        if len(parts) >= 2:
            rows[parts[0]] = parts[1]
    return rows


def crate_tus(root):
    """crate -> [upstream TU], plus a list of error strings for unmapped sources.txt lines."""
    out, errors = {}, []
    crates_dir = root / 'crates'
    for crate in sorted(p for p in crates_dir.iterdir() if p.is_dir()):
        sources, manifest = crate / 'native/sources.txt', crate / 'native/MANIFEST.tsv'
        if not sources.is_file():
            continue
        if not manifest.is_file():
            errors.append(f'{crate.name}: native/sources.txt exists but native/MANIFEST.tsv is missing')
            continue
        rows = read_manifest(manifest)
        tus = []
        for number, line in enumerate(sources.read_text().splitlines(), 1):
            line = line.strip()
            if not line:
                continue
            if line not in rows:
                errors.append(f'{crate.name}: native/sources.txt:{number}: {line} has no MANIFEST.tsv row')
                continue
            tus.append(rows[line])
        out[crate.name] = tus
    return out, errors


def g7_crate_sources(root):
    """scripts/g7-partition.py's crate_sources() evaluated on `root` (its module ROOT pointed there)."""
    path = ROOT / 'scripts/g7-partition.py'
    spec = importlib.util.spec_from_file_location('g7_partition', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    module.ROOT = root
    return module.crate_sources()


def check(root):
    crates, errors = crate_tus(root)
    owners = collections.defaultdict(list)
    for crate, tus in crates.items():
        for tu in tus:
            owners[tu].append(crate)
    duplicates = {tu: names for tu, names in owners.items() if len(names) > 1}
    for tu in sorted(duplicates):
        errors.append(f'{tu} is owned more than once: {", ".join(duplicates[tu])}')
    total = sum(len(tus) for tus in crates.values())
    print(f'check-one-owner: {total} TUs in {len(crates)} crates, {len(owners)} distinct, {len(duplicates)} duplicates')
    for crate, tus in crates.items():
        print(f'  {crate}: {len(tus)}')
    if not errors:
        # Only on a clean tree: g7-partition.py's crate_sources() exits on the first unmapped line.
        g7 = g7_crate_sources(root)
        g7_total = sum(len(tus) for tus in g7.values())
        if g7 != crates:
            errors.append(f'mapping differs from g7-partition.py crate_sources() ({g7_total} TUs in {len(g7)} crates)')
        else:
            print(f'check-one-owner: matches g7-partition.py crate_sources() ({g7_total} TUs in {len(g7)} crates)')
    for error in errors:
        print(f'check-one-owner: ERROR: {error}', file=sys.stderr)
    return 1 if errors else 0


def selftest():
    def write_crate(root, name, mapping, sources):
        native = root / 'crates' / name / 'native'
        native.mkdir(parents=True)
        (root / 'crates' / name / 'Cargo.toml').write_text(f'[package]\nname = "{name}"\n')
        if mapping is not None:
            rows = ''.join(f'{vendored}\t{upstream}\t0\n' for vendored, upstream in mapping.items())
            (native / 'MANIFEST.tsv').write_text('vendored\tupstream\tsha256\n' + rows)
        (native / 'sources.txt').write_text(''.join(f'{s}\n' for s in sources))

    clean = {
        'a': ({'native/Source/WTF/wtf/A.cpp': 'Source/WTF/wtf/A.cpp'}, ['native/Source/WTF/wtf/A.cpp']),
        'b': ({'native/Source/WebCore/B.cpp': 'Source/WebCore/B.cpp'}, ['native/Source/WebCore/B.cpp']),
    }
    cases = {
        'clean tree': (clean, 0),
        'TU in two crates': ({
            **clean,
            'c': ({'native/Source/WTF/wtf/A.cpp': 'Source/WTF/wtf/A.cpp'}, ['native/Source/WTF/wtf/A.cpp']),
        }, 1),
        'TU twice in one crate': ({
            **clean,
            'c': ({'native/C.cpp': 'Source/WebCore/C.cpp'}, ['native/C.cpp', 'native/C.cpp']),
        }, 1),
        'sources.txt line without MANIFEST row': ({
            **clean,
            'c': ({'native/C.cpp': 'Source/WebCore/C.cpp'}, ['native/C.cpp', 'native/Unlisted.cpp']),
        }, 1),
        'sources.txt without MANIFEST.tsv': ({**clean, 'c': (None, ['native/C.cpp'])}, 1),
    }
    failed = 0
    for name, (crates, expected) in cases.items():
        with tempfile.TemporaryDirectory(prefix='check-one-owner.') as tmp:
            root = Path(tmp)
            for crate, (mapping, sources) in crates.items():
                write_crate(root, crate, mapping, sources)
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
