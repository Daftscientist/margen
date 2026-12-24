#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Print the core crates, each after the crates it uses, on one line: what the Platforms workflow builds and tests.

Which crates are core is decided in one place, scripts/check-core-portable.py.

Usage: core-crates.py                  every core crate
       core-crates.py --changed BASE   only those that the changes from the commit BASE to the working tree can affect:
                                       the crates with a changed file and every crate that uses one of them, directly or
                                       not. Every core crate when what all of them are built with changed.
       core-crates.py --selftest       check the selection on a small example
"""
import argparse
import graphlib
import importlib.util
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
# What every crate is built with. A trailing slash means the whole directory. margen-build is a crate too, but a build
# dependency of every other, so the dependency graph covers it.
SHARED = ('Cargo.toml', 'Cargo.lock', '.cargo/', '.depot/cargo.Dockerfile', 'scripts/gha-build/crates.sh',
          'scripts/gha-build/runner.sh', 'scripts/gha-build/system.sh', 'scripts/gha-build/core-crates.py',
          '.github/workflows/platforms.yml', '.github/workflows/remote-build.yml')


def core_names():
    path = ROOT / 'scripts/check-core-portable.py'
    spec = importlib.util.spec_from_file_location('check_core_portable', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return {name for name, directory in module.crates(ROOT).items() if module.is_core(ROOT, name, directory)}


def workspace():
    """Each package's directory, and the workspace packages it uses for building or testing."""
    metadata = json.loads(subprocess.check_output(
        ['cargo', 'metadata', '--locked', '--no-deps', '--format-version', '1'], cwd=ROOT))
    packages = {p['name']: p for p in metadata['packages']}
    directories = {name: Path(p['manifest_path']).parent.relative_to(ROOT).as_posix() for name, p in packages.items()}
    uses = {name: {(d['name'], d['kind']) for d in p['dependencies'] if d['name'] in packages and d.get('path')}
            for name, p in packages.items()}
    return directories, uses


def ordered(names, uses):
    # A crate's tests may use a crate above it, so test-only dependencies do not order the crates.
    graph = {name: sorted(d for d, kind in uses[name] if kind != 'dev') for name in sorted(uses)}
    return [name for name in graphlib.TopologicalSorter(graph).static_order() if name in names]


def affected(files, directories, uses):
    """The packages the changed files can affect, or None for all of them."""
    changed = set()
    for file in files:
        if any(file == s or (s.endswith('/') and file.startswith(s)) for s in SHARED):
            return None
        # The innermost package that holds the file.
        owners = [name for name, directory in directories.items() if file.startswith(directory + '/')]
        if owners:
            changed.add(max(owners, key=lambda name: len(directories[name])))
    while True:
        more = {name for name, used in uses.items() if changed & {d for d, _ in used}} - changed
        if not more:
            return changed
        changed |= more


def selftest():
    directories = {'low': 'crates/low', 'mid': 'crates/mid', 'top': 'crates/top', 'other': 'crates/other',
                   'inner': 'crates/low/inner'}
    uses = {'low': {('top', 'dev')}, 'mid': {('low', None)}, 'top': {('mid', 'build')}, 'other': set(), 'inner': set()}
    for files, want in (
            (['docs/STATUS.md'], set()),
            (['crates/other/src/lib.rs'], {'other'}),
            (['crates/low/inner/build.rs'], {'inner'}),
            # The test-only dependency counts for what is affected (low's tests use top) but not for the order.
            (['crates/mid/build.rs'], {'low', 'mid', 'top'}),
            (['crates/other/build.rs', 'Cargo.lock'], None),
            (['scripts/gha-build/runner.sh'], None),
            (['.cargo/config.toml'], None)):
        got = affected(files, directories, uses)
        assert got == want, (files, got, want)
    assert ordered({'top', 'low', 'mid'}, uses) == ['low', 'mid', 'top']
    print('core-crates self-test passed')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--changed', metavar='BASE')
    parser.add_argument('--selftest', action='store_true')
    args = parser.parse_args()
    if args.selftest:
        return selftest()
    directories, uses = workspace()
    names = core_names()
    if args.changed:
        files = subprocess.check_output(['git', 'diff', '--name-only', '--no-renames', args.changed], cwd=ROOT, text=True).splitlines()
        selected = affected(files, directories, uses)
        if selected is not None:
            names &= selected
    print(*ordered(names, uses))


if __name__ == '__main__':
    sys.exit(main())
