#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Each crate depends only on the crates docs/ARCHITECTURE.md allows it.

docs/ARCHITECTURE.md ("Crate dependencies") has one row per workspace crate: the crates it may depend on, the crates it must never
reach (directly or through the crates it uses) and the dependencies it has today that are not yet cut. This script reads that table and
the workspace's manifests (`cargo metadata --no-deps`, so it needs no network and no registry) and compares them.

The programs in examples/ are workspace packages but not crates: they are hosts, which may use any crate, so they have no row and
are not checked.

Only normal dependencies count: build dependencies run at build time and development dependencies are for a crate's own tests. fontconfig
is an operating system library, not a crate; a crate whose build.rs names "fontconfig" as a string (the pkg-config probe) counts as
depending on `fontconfig`.

Fails (exit 1) when
  - a workspace crate has no row, or a row names a crate that is not in the workspace,
  - a crate depends on a crate that its row neither allows nor lists as not yet cut,
  - a dependency listed as not yet cut is gone (remove it from the row, so the list only shrinks) or is also allowed,
  - a crate reaches something in its "never reaches" column, through any of its dependencies: a dependency not yet cut counts
    with everything it brings in, so the column states what the crate reaches today.
It also prints, for every crate with dependencies not yet cut, what those still bring in.

Usage: check-deps.py [--root DIR]                    check the workspace at DIR (default: this repository)
       check-deps.py --metadata FILE --doc FILE      check a saved `cargo metadata` output against a document
       check-deps.py --self-test                     assert that each failure class is caught
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
BEGIN = '<!-- check-deps: the table starts here -->'
END = '<!-- check-deps: the table ends here -->'
# System libraries that count as dependencies when a build script asks pkg-config for them.
SYSTEM_LIBRARIES = ('fontconfig',)


def parse_table(text):
    """The rows between the markers: {crate: (allowed, never, not_yet_cut)}, each a set of names."""
    if BEGIN not in text or END not in text:
        raise SystemExit(f'check-deps: the dependency table markers are missing ({BEGIN!r} ... {END!r})')
    body = text.split(BEGIN, 1)[1].split(END, 1)[0]
    rows = {}
    for line in body.splitlines():
        line = line.strip()
        if not line.startswith('|') or set(line) <= set('|-: '):
            continue
        cells = [c.strip() for c in line.strip('|').split('|')]
        if cells[0] == 'Crate':
            continue
        if len(cells) != 4:
            raise SystemExit(f'check-deps: a table row needs four cells: {line}')
        names = [set(re.findall(r'`([^`]+)`', c)) for c in cells]
        if len(names[0]) != 1:
            raise SystemExit(f'check-deps: the first cell names one crate: {line}')
        crate = names[0].pop()
        if crate in rows:
            raise SystemExit(f'check-deps: {crate} has two rows')
        rows[crate] = tuple(names[1:])
    return rows


def is_example(package):
    """A program in examples/ (a host), not a crate."""
    return Path(package['manifest_path']).parent.parent.name == 'examples'


def workspace_graph(metadata, system_libraries_of):
    """{crate: set of normal dependencies inside the workspace, plus the system libraries its build script links}."""
    members = set(metadata['workspace_members'])
    packages = {p['name']: p for p in metadata['packages'] if p['id'] in members and not is_example(p)}
    graph = {}
    for name, package in packages.items():
        deps = {d['name'] for d in package['dependencies'] if d.get('kind') is None and d['name'] in packages}
        deps |= system_libraries_of(package)
        graph[name] = deps
    return graph


def build_script_libraries(package):
    build = Path(package['manifest_path']).parent / 'build.rs'
    if not build.is_file():
        return set()
    text = build.read_text(encoding='utf-8')
    return {lib for lib in SYSTEM_LIBRARIES if f'"{lib}"' in text}


def reach(graph, start, skip_edges=frozenset()):
    """Everything start reaches, with the path to each: {name: [start, ..., name]}. Edges in skip_edges are not followed."""
    paths = {start: [start]}
    todo = [start]
    while todo:
        node = todo.pop()
        for dep in sorted(graph.get(node, ())):
            if (node, dep) in skip_edges or dep in paths:
                continue
            paths[dep] = paths[node] + [dep]
            todo.append(dep)
    del paths[start]
    return paths


def check(graph, rows):
    problems = []
    nodes = set(graph) | {d for deps in graph.values() for d in deps}
    for crate in sorted(set(graph) - set(rows)):
        problems.append(f'{crate}: no row in the dependency table of docs/ARCHITECTURE.md')
    for crate in sorted(set(rows) - set(graph)):
        problems.append(f'{crate}: has a row in the dependency table but is not a workspace crate')
    known = nodes | set(SYSTEM_LIBRARIES)
    for crate, (allowed, never, pending) in sorted(rows.items()):
        for name in sorted((allowed | never | pending) - known):
            problems.append(f'{crate}: its row names {name}, which is neither a workspace crate nor a known system library')
    not_yet_cut = {(crate, dep) for crate, (_, _, pending) in rows.items() for dep in pending}
    notes = []
    for crate in sorted(set(graph) & set(rows)):
        allowed, never, pending = rows[crate]
        deps = graph[crate]
        for dep in sorted(deps - allowed - pending):
            problems.append(f'{crate} depends on {dep}, which its row does not allow')
        for dep in sorted(pending - deps):
            problems.append(f'{crate} no longer depends on {dep}: remove it from the "Not yet cut" cell')
        for dep in sorted(pending & allowed):
            problems.append(f'{crate}: {dep} is both allowed and not yet cut')
        for target, path in sorted(reach(graph, crate).items()):
            if target in never:
                problems.append(f'{crate} reaches {target}, which it must never reach: {" -> ".join(path)}')
        if pending & deps:
            extra = sorted(set(reach(graph, crate)) - set(reach(graph, crate, not_yet_cut)))
            notes.append(f'{crate}: not yet cut {", ".join(sorted(pending & deps))}; they bring in {", ".join(extra)}')
    return problems, notes


def cargo_metadata(root):
    run = subprocess.run(['cargo', 'metadata', '--format-version', '1', '--no-deps', '--offline'], cwd=root, capture_output=True, text=True)
    if run.returncode != 0:
        raise SystemExit(f'check-deps: cargo metadata failed:\n{run.stderr}')
    return json.loads(run.stdout)


def run_check(metadata, doc_text, label):
    graph = workspace_graph(metadata, build_script_libraries)
    problems, notes = check(graph, parse_table(doc_text))
    for note in notes:
        print(f'check-deps: {note}')
    for problem in problems:
        print(f'check-deps: FAIL {problem}')
    if problems:
        print(f'check-deps: {len(problems)} problem(s) in {label}')
        return 1
    print(f'check-deps: {len(graph)} crates depend only on what docs/ARCHITECTURE.md allows them')
    return 0


def self_test():
    """Small workspaces and tables, each with one mistake the check must catch, and one with none."""
    def fixture(tmp, crates):
        packages = []
        for name, (deps, dev, build_text) in crates.items():
            directory = tmp / name
            directory.mkdir()
            (directory / 'Cargo.toml').write_text('')
            if build_text is not None:
                (directory / 'build.rs').write_text(build_text)
            dependencies = [{'name': d, 'kind': None} for d in deps] + [{'name': d, 'kind': 'dev'} for d in dev]
            dependencies.append({'name': 'cc', 'kind': 'build'})
            packages.append({'name': name, 'id': f'{name}-id', 'manifest_path': str(directory / 'Cargo.toml'), 'dependencies': dependencies})
        return {'packages': packages, 'workspace_members': [p['id'] for p in packages]}

    def table(rows):
        lines = [BEGIN, '| Crate | May depend on | Never reaches | Not yet cut |', '|---|---|---|---|']
        for crate, cells in rows.items():
            lines.append('| `' + crate + '` | ' + ' | '.join(', '.join(f'`{n}`' for n in c) or '—' for c in cells) + ' |')
        return '\n'.join(lines + [END, ''])

    base = {
        'wtf': ([], [], None),
        'skia': ([], [], 'probe("fontconfig");'),
        'paint': (['wtf'], [], None),
        'fonts': (['wtf', 'paint', 'skia'], [], 'for lib in ["fontconfig"] {}'),
        'parse': (['wtf'], ['fonts'], '// no "font" library here; fontconfig is not probed'),
        'dom': (['wtf', 'parse', 'fonts'], [], None),
    }
    rows = {
        'wtf': ([], [], []),
        'skia': (['fontconfig'], [], []),
        'paint': (['wtf'], ['skia', 'fontconfig'], []),
        'fonts': (['wtf', 'paint', 'skia', 'fontconfig'], [], []),
        'parse': (['wtf'], ['skia', 'paint', 'fontconfig'], []),
        'dom': (['wtf', 'parse'], [], ['fonts']),
    }

    def variant(crates=None, table_rows=None):
        c = {k: v for k, v in base.items()}
        c.update(crates or {})
        r = {k: v for k, v in rows.items()}
        r.update(table_rows or {})
        return c, {k: v for k, v in r.items() if v is not None}

    cases = [
        ('the clean workspace passes', variant(), None),
        ('an unlisted dependency', variant({'parse': (['wtf', 'paint'], [], None)}), 'parse depends on paint, which its row does not allow'),
        ('a forbidden crate reached through an allowed one',
         variant({'paint': (['wtf', 'skia'], [], None)}, {'paint': (['wtf', 'skia'], ['fontconfig'], [])}),
         'paint reaches fontconfig, which it must never reach: paint -> skia -> fontconfig'),
        ('a system library linked by a crate that may not', variant({'parse': (['wtf'], [], 'probe("fontconfig")')}),
         'parse depends on fontconfig, which its row does not allow'),
        ('a not-yet-cut dependency that is gone', variant({'dom': (['wtf', 'parse'], [], None)}),
         'dom no longer depends on fonts: remove it from the "Not yet cut" cell'),
        ('a dependency both allowed and not yet cut', variant(table_rows={'dom': (['wtf', 'parse', 'fonts'], [], ['fonts'])}),
         'dom: fonts is both allowed and not yet cut'),
        ('a crate with no row', variant({'extra': (['wtf'], [], None)}), 'extra: no row in the dependency table'),
        ('a row for no crate', variant(table_rows={'ghost': (['wtf'], [], [])}), 'ghost: has a row in the dependency table but is not a workspace crate'),
        ('a row naming an unknown crate', variant(table_rows={'parse': (['wtf', 'nothing'], [], [])}), 'its row names nothing'),
        ('a forbidden crate reached through a not-yet-cut dependency',
         variant(table_rows={'dom': (['wtf', 'parse'], ['paint'], ['fonts'])}),
         'dom reaches paint, which it must never reach: dom -> fonts -> paint'),
        ('a forbidden crate reached through a not-yet-cut dependency and an allowed one',
         variant({'dom': (['wtf', 'parse', 'fonts', 'paint'], [], None)}, {'dom': (['wtf', 'parse', 'paint'], ['skia', 'paint', 'fontconfig'], ['fonts'])}),
         'dom reaches paint, which it must never reach: dom -> paint'),
    ]
    failed = 0
    for name, (crates, table_rows), expected in cases:
        with tempfile.TemporaryDirectory() as tmp:
            metadata = fixture(Path(tmp), crates)
            graph = workspace_graph(metadata, build_script_libraries)
            problems, _ = check(graph, parse_table(table(table_rows)))
        if expected is None:
            ok = not problems
        else:
            ok = any(expected in p for p in problems)
        failed += not ok
        print(f'self-test: {"ok  " if ok else "FAIL"} {name}' + ('' if ok else f': got {problems}'))
    print(f'self-test: {len(cases) - failed}/{len(cases)} passed')
    return 1 if failed else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--root', type=Path, default=ROOT, help='the workspace to check')
    parser.add_argument('--metadata', type=Path, help='a saved `cargo metadata --format-version 1` output, instead of running cargo')
    parser.add_argument('--doc', type=Path, help='the document with the table (default: ROOT/docs/ARCHITECTURE.md)')
    parser.add_argument('--self-test', action='store_true', help='assert that each failure class is caught')
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    root = args.root.resolve()
    doc = args.doc or root / 'docs' / 'ARCHITECTURE.md'
    metadata = json.loads(args.metadata.read_text()) if args.metadata else cargo_metadata(root)
    return run_check(metadata, doc.read_text(encoding='utf-8'), doc)


if __name__ == '__main__':
    sys.exit(main())
