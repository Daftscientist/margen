#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""G7 partition check (docs/cut/G7-design.md 5.4).

(a) Every crate's native TU list (crates/*/native/sources.txt, each line named by its upstream path, see native_upstream()):
    each TU in exactly one crate.
(b) With --crate-archive (repeatable): `nm --defined-only` over the crates' native static archives; no global
    symbol defined in two archives (weak and COMDAT template instances excepted, as the linker accepts them).
    The driver discovers selected integrated static archives and Cargo native outputs, recording provenance.
    Missing native owners are unavailable evidence in report mode and a strict failure.
(c) The integrated tools' link inputs (ninja -t query of margen_drive, margen_features, margen_reftest,
    margen_snapshot, margen_render, margen_smoke, margen_view where configured), mapped to source TUs (unified
    sources expanded): each linked TU in exactly one crate, or in docs/cut/G7-unlinked.txt with a reason.
    Until the crates exist the owners are the draft manifests: docs/cut/G7-*-sources.txt, the G2 cssmodel
    manifest (crate cssparse) and the vendored crates' sources. Unmapped TUs are listed.

Usage: g7-partition.py [--report-only] [--crate-archive A.a ...]   (BUILD_DIR selects the build, default build/cut)
Writes build/closure/g7/g7-partition.{json,txt}. Exit 2 on missing inputs, 1 on a failed check unless --report-only.
"""
import argparse
import collections
import fnmatch
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tomllib

ROOT = Path(__file__).resolve().parent.parent
WEBKIT = ROOT / 'webkit'
TOOLS = ['margen_drive', 'margen_features', 'margen_reftest', 'margen_snapshot', 'margen_render', 'margen_smoke', 'margen_view']
G7 = ['pagerun', 'axtree', 'docshot', 'paintcompose', 'stylecompose', 'margen', 'pageview']
UNIFIED_ROOTS = {'WebCore': 'Source/WebCore', 'PAL': 'Source/WebCore/PAL/pal', 'WTF': 'Source/WTF/wtf',
                 'JavaScriptCore': 'Source/JavaScriptCore', 'bmalloc': 'Source/bmalloc/bmalloc'}


def die(message):
    print(f'g7-partition: ERROR: {message}', file=sys.stderr)
    sys.exit(2)


def manifest_entries(path):
    out = []
    for line in path.read_text().splitlines():
        fields = line.split('#', 1)[0].split()
        if fields:
            out.append((fields[0], fields[1] if len(fields) > 1 else ''))
    return out


def upstream(entry):
    """Manifest notation (WebCore-relative or Source/...) to a webkit/-relative upstream path."""
    return entry if entry.startswith(('Source/', 'build:')) else 'Source/WebCore/' + entry


def native_upstream(line):
    """A crate file (native/Source/..., native/generated/...) named the way the engine build names it: its path under webkit/
    (Source/...), or build:<path> for a file the engine build generates. A crate keeps the upstream layout, so the name is the path."""
    if not line.startswith('native/'):
        return None
    rel = line[len('native/'):]
    if rel.startswith('generated/'):
        return 'build:' + rel[len('generated/'):]
    return rel if rel.startswith('Source/') else None


def crate_sources():
    """crate -> [upstream TU] from crates/*/native/sources.txt."""
    out = {}
    groups = [ROOT / 'crates', ROOT / 'crates' / 'support', ROOT / 'crates' / 'internal']
    for crate in sorted((p for g in groups if g.is_dir() for p in g.iterdir()), key=lambda p: p.name):
        sources = crate / 'native/sources.txt'
        if not sources.is_file():
            continue
        tus = []
        for line in sources.read_text().splitlines():
            line = line.strip()
            if line:
                name = native_upstream(line)
                if name is None:
                    die(f'{crate.name}: native/sources.txt: {line} is not a native/Source/ or native/generated/ path')
                tus.append(name)
        out[crate.name] = tus
    return out


class Owners:
    """Upstream TU -> owners, from the draft manifests (patterns allowed) and the crates' sources."""

    def __init__(self, crates):
        self.exact = collections.defaultdict(set)
        self.patterns = []
        for component in G7:
            path = ROOT / f'docs/cut/G7-{component}-sources.txt'
            if not path.is_file():
                die(f'missing manifest {path.relative_to(ROOT)}')
            for entry, tag in manifest_entries(path):
                owner = tag if tag in ('margen-tools', 'hostbridge') else component
                self.add(upstream(entry), owner)
        g2 = ROOT / 'docs/cut/G2-cssmodel-sources.txt'
        if not g2.is_file():
            die(f'missing manifest {g2.relative_to(ROOT)}')
        for entry, _ in manifest_entries(g2):
            self.add(upstream(entry), 'cssparse')
        for crate, tus in crates.items():
            for tu in tus:
                self.add(tu, crate)
        unlinked = ROOT / 'docs/cut/G7-unlinked.txt'
        if not unlinked.is_file():
            die('missing docs/cut/G7-unlinked.txt')
        self.unlinked = {}
        for line in unlinked.read_text().splitlines():
            if line.strip() and not line.startswith('#'):
                path, _, reason = line.partition('\t')
                if not reason.strip():
                    die(f'G7-unlinked.txt: {path} has no reason')
                self.unlinked[upstream(path.strip())] = reason.strip()

    def add(self, name, owner):
        if any(c in name for c in '*?['):
            self.patterns.append((name, owner))
        else:
            self.exact[name].add(owner)

    def of(self, name):
        owners = set(self.exact.get(name, ()))
        owners.update(owner for pattern, owner in self.patterns if fnmatch.fnmatchcase(name, pattern))
        if name in self.unlinked:
            owners.add('unlinked')
        return owners


def ninja_query(build, targets):
    """target -> list of explicit and implicit inputs."""
    out = {}
    for i in range(0, len(targets), 400):
        res = subprocess.run(['ninja', '-C', str(build), '-t', 'query'] + targets[i:i + 400], capture_output=True, text=True)
        if res.returncode:
            die(f'ninja -t query failed: {res.stderr.strip()[-500:]}')
        current, section = None, None
        for line in res.stdout.splitlines():
            if line and not line.startswith(' '):
                current = line.rstrip(':')
                out[current] = []
                section = None
            elif line.startswith('  ') and not line.startswith('    '):
                section = line.strip().split(':', 1)[0]
            elif line.startswith('    ') and section == 'input':
                item = line.strip()
                if item.startswith('||'):
                    continue
                out[current].append(item[2:] if item.startswith('| ') else item)
    return out


def source_tus(build, source):
    """Upstream TU names compiled by one source file (a unified source expands to its members)."""
    path = Path(source) if os.path.isabs(source) else build / source
    path = Path(os.path.normpath(path))
    try:
        return [path.resolve().relative_to(WEBKIT).as_posix()]
    except ValueError:
        pass
    rel = path.relative_to(build).as_posix() if path.is_relative_to(build) else str(path)
    m = re.match(r'([^/]+)/DerivedSources/unified-sources/UnifiedSource-.*\.(cpp|c|mm)$', rel)
    if m:
        root = UNIFIED_ROOTS.get(m.group(1))
        if not root:
            die(f'unified source of an unknown library: {rel}')
        members = re.findall(r'^#include "([^"]+)"', path.read_text(), re.M)
        out = []
        for member in members:
            candidate = WEBKIT / root / member
            if candidate.is_file():
                out.append((Path(root) / member).as_posix())
            elif (build / m.group(1) / 'DerivedSources' / member).is_file():
                out.append(f'build:{m.group(1)}/DerivedSources/{member}')
            else:
                die(f'{rel}: cannot resolve unified member {member}')
        return out
    return ['build:' + rel]


def duplicate_symbols(archives):
    defined = collections.defaultdict(set)
    for archive in archives:
        if not Path(archive).is_file():
            die(f'missing crate/static archive {archive}')
        res = subprocess.run(['nm', '--defined-only', '--extern-only', '-A', archive], capture_output=True, text=True)
        if res.returncode:
            die(f'nm failed on {archive}: {res.stderr.strip()[-300:]}')
        for line in res.stdout.splitlines():
            parts = line.split()
            if len(parts) >= 3 and parts[-2] not in ('W', 'V', 'u', 'w', 'v'):
                defined[parts[-1]].add(str(archive))
    return {symbol: sorted(paths) for symbol, paths in defined.items() if len(paths) > 1}


def discover_archives(build, crates, cargo_roots=None):
    """Record integrated link archives and native Cargo archives with ownership/provenance.

    Multiple Cargo build variants require an explicit G7_ARCHIVE_INVENTORY JSON mapping
    crate names to archive paths. We never choose a newer stale build by timestamp.
    Missing native owners are reported as unavailable evidence, never a strict pass.
    """
    found = {}
    targets = [f'bin/{"margen-view" if t == "margen_view" else t}' for t in TOOLS]
    configured = [t for t in targets if subprocess.run(
        ['ninja', '-C', str(build), '-t', 'query', t], capture_output=True).returncode == 0]
    if not configured:
        die(f'no configured tools for archive discovery in {build}')
    for target, items in ninja_query(build, configured).items():
        for item in items:
            if item.endswith('.a'):
                path = (build / item).resolve()
                if not path.is_file():
                    die(f'missing linked static archive {path} (from {target})')
                evidence = found.setdefault(str(path), {'owner': 'integrated:' + path.name, 'provenance': []})
                evidence['provenance'].append(target)
    inventory_path = os.environ.get('G7_ARCHIVE_INVENTORY')
    inventory = json.loads(Path(inventory_path).read_text()) if inventory_path else None
    packages = [tomllib.loads(p.read_text())['package'] for p in (ROOT / 'crates').glob('*/Cargo.toml')]
    workspace = {package['name'] for package in packages}
    required_native = set(crates) | {package['name'] for package in packages if 'links' in package}
    if inventory is not None and (not required_native <= set(inventory) or not set(inventory) <= workspace | set(crates)):
        die('G7_ARCHIVE_INVENTORY must cover every native crate and only workspace crate owners')
    roots = cargo_roots if cargo_roots is not None else [Path(os.environ.get('CARGO_TARGET_DIR', ROOT / 'target')), ROOT / 'build/cargo']
    missing = []
    for crate in sorted(set(crates) | workspace):
        if inventory is not None:
            paths = [Path(p).resolve() for p in inventory.get(crate, [])]
        else:
            paths = sorted({p.resolve() for root in roots for p in Path(root).glob(f'**/build/{crate}-*/out/*.a')
                            if re.fullmatch(re.escape(crate) + r'-[0-9a-f]+', p.parent.parent.name)})
            if len({p.parent for p in paths}) > 1:
                die(f'ambiguous native archive variants for {crate}; set G7_ARCHIVE_INVENTORY')
        if not paths and crate in required_native:
            missing.append(crate)
        for path in paths:
            if not path.is_file():
                die(f'missing native archive for {crate}: {path}')
            provenance = inventory_path or 'Cargo native build out directory'
            if str(path) in found:
                previous = found[str(path)]
                if not previous['owner'].startswith('integrated:') and previous['owner'] != crate:
                    die(f'archive has conflicting ownership: {path}')
                previous['owner'] = crate
                previous['provenance'].append(provenance)
            else:
                found[str(path)] = {'owner': crate, 'provenance': [provenance]}
    return found, missing


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--report-only', action='store_true')
    ap.add_argument('--crate-archive', action='append', default=[])
    ap.add_argument('--discover-archives', action='store_true')
    args = ap.parse_args()
    build = (ROOT / os.environ.get('BUILD_DIR', 'build/cut')).resolve()
    if not (build / 'build.ninja').is_file():
        die(f'{build} is not a configured build tree')
    report = {}
    lines = []

    # (a) crate TU partition
    crates = crate_sources()
    seen = collections.defaultdict(list)
    for crate, tus in crates.items():
        for tu in tus:
            seen[tu].append(crate)
    dup_crate = {tu: c for tu, c in seen.items() if len(c) > 1}
    report['a'] = {'crates': {c: len(t) for c, t in crates.items()}, 'duplicates': dup_crate}
    lines.append(f'(a) crate native TUs: {sum(len(t) for t in crates.values())} in {len(crates)} crates '
                 f'({", ".join(f"{c} {len(t)}" for c, t in crates.items())}); duplicates {len(dup_crate)}')
    lines += [f'    duplicate {tu}: {", ".join(c)}' for tu, c in sorted(dup_crate.items())]

    # (b) all selected native/static archives, with provenance and missing-owner evidence.
    archive_evidence, missing_owners = discover_archives(build, crates) if args.discover_archives else ({}, list(crates))
    for archive in args.crate_archive:
        path = str(Path(archive).resolve())
        archive_evidence.setdefault(path, {'owner': 'explicit', 'provenance': '--crate-archive'})
    dup_sym = duplicate_symbols(archive_evidence)
    complete = bool(archive_evidence) and not missing_owners
    report['b'] = {'archives': archive_evidence, 'complete': complete, 'missing_native_owners': missing_owners,
                   'duplicate_symbols': len(dup_sym), 'examples': dict(list(dup_sym.items())[:50])}
    lines.append(f'(b) native/static archives {len(archive_evidence)}: duplicate strong global definitions {len(dup_sym)}; '
                 f'evidence {"complete" if complete else "UNAVAILABLE (missing native owners: " + ", ".join(missing_owners) + ")"}')

    # (c) integrated link inputs
    # The tools configured in this build (margen_view needs SDL2; core trees have fewer).
    tool_targets = [f'bin/{"margen-view" if t == "margen_view" else t}' for t in TOOLS]
    tool_targets = [t for t in tool_targets
                    if subprocess.run(['ninja', '-C', str(build), '-t', 'query', t], capture_output=True).returncode == 0]
    if not tool_targets:
        die(f'no Margen tool targets in {build}')
    inputs = ninja_query(build, tool_targets)
    objects, archives = set(), set()
    for target, items in inputs.items():
        for item in items:
            if item.endswith('.o'):
                objects.add(item)
            elif item.endswith('.a') and not os.path.isabs(item):
                archives.add(item)
    missing = [a for a in archives if not (build / a).is_file()]
    if missing:
        die(f'missing archives (build the tools first): {", ".join(sorted(missing))}')
    for archive, items in ninja_query(build, sorted(archives)).items():
        objects.update(i for i in items if i.endswith('.o'))
    sources = ninja_query(build, sorted(objects))
    owners = Owners(crates)
    linked = collections.defaultdict(set)  # TU -> objects
    for obj, items in sources.items():
        srcs = [i for i in items if i.endswith(('.cpp', '.c', '.mm', '.cc', '.S', '.s'))]
        if not srcs:
            die(f'no source for {obj}')
        for tu in source_tus(build, srcs[0]):
            linked[tu].add(obj)
    mapped, unmapped, multi = collections.Counter(), [], {}
    for tu in sorted(linked):
        o = owners.of(tu)
        if not o:
            unmapped.append(tu)
        elif len(o) > 1:
            multi[tu] = sorted(o)
        else:
            mapped[next(iter(o))] += 1

    def group(tu):
        parts = tu.split('/')
        if tu.startswith('build:'):
            return 'build:' + '/'.join(parts[:2])[6:]
        if parts[:2] == ['Source', 'ThirdParty']:
            return '/'.join(parts[:3])
        if parts[:2] == ['Source', 'WebCore'] and len(parts) > 4 and parts[2] in ('platform', 'rendering', 'css', 'html', 'layout'):
            return '/'.join(parts[:4])
        return '/'.join(parts[:3])
    by_group = collections.Counter(group(tu) for tu in unmapped)
    report['c'] = {'tools': tool_targets, 'objects': len(objects), 'linked_tus': len(linked), 'mapped': dict(mapped),
                   'unmapped': len(unmapped), 'unmapped_by_dir': dict(by_group.most_common()), 'unmapped_list': unmapped,
                   'multiple_owners': multi}
    lines.append(f'(c) integrated link inputs of {", ".join(t.split("/")[-1] for t in tool_targets)}: {len(objects)} objects, '
                 f'{len(linked)} TUs; mapped {sum(mapped.values())} ({", ".join(f"{k} {v}" for k, v in mapped.most_common())}); '
                 f'unmapped {len(unmapped)}; in more than one manifest {len(multi)}')
    lines.append('    unmapped by directory: ' + ', '.join(f'{k} {v}' for k, v in by_group.most_common()))
    lines += [f'    multiple owners {tu}: {", ".join(o)}' for tu, o in sorted(multi.items())]
    failed = bool(dup_crate) or not report['b']['complete'] or bool(report['b']['duplicate_symbols']) or bool(unmapped) or bool(multi)
    lines.append('G7 partition: ' + ('RED' if failed else 'GREEN'))
    dest = ROOT / 'build/closure/g7'
    dest.mkdir(parents=True, exist_ok=True)
    (dest / 'g7-partition.json').write_text(json.dumps(report, indent=1) + '\n')
    (dest / 'g7-partition.txt').write_text('\n'.join(lines) + '\n\nunmapped TUs:\n' + ''.join(f'  {tu}\n' for tu in unmapped))
    print('\n'.join(lines))
    return 1 if failed and not args.report_only else 0


if __name__ == '__main__':
    sys.exit(main())
