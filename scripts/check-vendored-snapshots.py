#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Vendored-snapshot freshness gate (lead-requested, PR62 M1).

Every crates/*/native/MANIFEST.tsv row says: this vendored file is the copy of that upstream path of the engine tree, with this sha256. UPSTREAM.md says the
snapshot is regenerated with scripts/vendor-crates.sh after a vendored file changes. Nothing checked that, so a change to a vendored engine file left a stale
snapshot unnoticed (PR #62: StyleExtractor.h, StyleExtractorState.h, SVGElement.cpp). This check fails unless, for every row,
  - the vendored copy still has the recorded sha256 (nobody edited the snapshot by hand), and
  - the engine-tree file (webkit/<upstream>, or scripts/native/config for margen-config rows) has the recorded sha256 (the snapshot is current).
Rows whose upstream is a build output (build:...) are derived from a build tree that is not committed: they are counted, not compared.

  check-vendored-snapshots.py              check the tree
  check-vendored-snapshots.py --self-test  fail-closed proof: a temp copy with one hash corrupted, one engine file changed and one vendored file changed must each fail
"""
import csv
import hashlib
import shutil
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check(root):
    """Return (problems, compared, skipped)."""
    problems, compared, skipped = [], 0, 0
    manifests = sorted((root / 'crates').glob('*/native/MANIFEST.tsv'))
    if not manifests:
        problems.append('no crates/*/native/MANIFEST.tsv found')
    for manifest in manifests:
        crate = manifest.parent.parent.name
        rows = list(csv.reader(manifest.open(), delimiter='\t'))
        if not rows or rows[0] != ['vendored', 'upstream', 'sha256'] or len(rows) < 2:
            problems.append(f'{crate}: MANIFEST.tsv is empty or has an unexpected header')
            continue
        for vendored, upstream, want in rows[1:]:
            copy = manifest.parent.parent / vendored
            if not copy.is_file():
                problems.append(f'{crate}: {vendored}: vendored file missing')
                continue
            if sha(copy) != want:
                problems.append(f'{crate}: {vendored}: vendored copy differs from MANIFEST sha256 (edited by hand?)')
            if upstream.startswith('build:'):
                skipped += 1
                continue
            if upstream.startswith('margen-config:'):
                engine = root / 'scripts/native' / vendored.split('native/', 1)[1]
            else:
                engine = root / 'webkit' / upstream
            if not engine.is_file():
                problems.append(f'{crate}: {vendored}: engine file {engine.relative_to(root)} is missing')
                continue
            compared += 1
            if sha(engine) != want:
                problems.append(f'{crate}: {vendored}: STALE, engine tree {engine.relative_to(root)} no longer matches MANIFEST sha256 (run scripts/vendor-crates.sh {crate})')
    return problems, compared, skipped


def report(root):
    problems, compared, skipped = check(root)
    for p in problems[:40]:
        print('ERROR:', p)
    if len(problems) > 40:
        print(f'ERROR: ... and {len(problems) - 40} more')
    print(f'vendored snapshots: {compared} engine files compared, {skipped} build-derived rows not compared, {len(problems)} problems')
    return not problems


def self_test():
    ok = True
    with tempfile.TemporaryDirectory() as tmp:
        copy = Path(tmp) / 'repo'
        copy.mkdir()
        # a one-crate miniature of the real layout, built from the first Source/ row of the svgdom manifest
        manifest = ROOT / 'crates/svgdom/native/MANIFEST.tsv'
        rows = [r for r in csv.reader(manifest.open(), delimiter='\t')][1:]
        picked = [r for r in rows if r[1].startswith('Source/')][:3]
        assert len(picked) == 3, 'self-test needs three Source rows'

        def build(name):
            base = Path(tmp) / name
            (base / 'crates/x/native').mkdir(parents=True)
            with (base / 'crates/x/native/MANIFEST.tsv').open('w') as f:
                f.write('vendored\tupstream\tsha256\n')
                for v, u, h in picked:
                    f.write(f'{v}\t{u}\t{h}\n')
                    (base / 'crates/x' / v).parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(ROOT / 'crates/svgdom' / v, base / 'crates/x' / v)
                    (base / 'webkit' / u).parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(ROOT / 'webkit' / u, base / 'webkit' / u)
            return base

        def expect(label, root, fail):
            nonlocal ok
            problems, _, _ = check(root)
            good = bool(problems) == fail
            print(f'self-test {label}: {"ok" if good else "WRONG"} ({len(problems)} problems)')
            ok &= good

        expect('pristine miniature passes', build('clean'), fail=False)
        root = build('hash')
        mf = root / 'crates/x/native/MANIFEST.tsv'
        mf.write_text(mf.read_text().replace(picked[0][2], '0' * 64, 1))
        expect('corrupted MANIFEST hash fails', root, fail=True)
        root = build('engine')
        with (root / 'webkit' / picked[1][1]).open('a') as f:
            f.write('\n// changed in the engine tree\n')
        expect('engine file changed after vendoring fails', root, fail=True)
        root = build('vendored')
        with (root / 'crates/x' / picked[2][0]).open('a') as f:
            f.write('\n// edited by hand\n')
        expect('hand-edited vendored copy fails', root, fail=True)
        root = build('empty')
        (root / 'crates/x/native/MANIFEST.tsv').write_text('vendored\tupstream\tsha256\n')
        expect('empty manifest fails', root, fail=True)
    return ok


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == '--self-test':
        sys.exit(0 if self_test() else 1)
    sys.exit(0 if report(ROOT) else 1)
