#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""G5 per-TU compiler dependency/ownership audit and private link-graph driver.

Mixed P0 candidates are measured as unfinished, never accepted as native stages.
Report mode tolerates measured wrong edges; malformed, stale or empty input fails.
"""
import argparse
import collections
import concurrent.futures
import csv
import fnmatch
import functools
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import pickle
import re
import shlex
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parent.parent
# WebCore's files live once each: in a crate's native/Source/WebCore when a crate owns them, else in webkit/Source/WebCore
# (scripts/engine_tree.py). CORE is webkit/'s copy, which is also the whole tree where scripts/margen-engine reassembles it
# (there the crates' files are in both places, so webkit/ comes first and wins); CORE_DIRS lists every directory that holds
# WebCore files, and the helpers below (core_path, core_files, source_name) look through all of them.
CORE = ROOT / 'webkit/Source/WebCore'


def engine_core_dirs(root=ROOT):
    spec = importlib.util.spec_from_file_location('g5_engine_tree', root / 'scripts/engine_tree.py')
    engine_tree = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(engine_tree)
    dirs = engine_tree.upstream_dirs(root, 'Source/WebCore')
    webkit = root / 'webkit/Source/WebCore'
    return [webkit] + [d for d in dirs if d != webkit]


CORE_DIRS = engine_core_dirs()
DOC = ROOT / 'docs/cut'
OUT = ROOT / 'build/closure/g5'
SOURCES = {s: DOC / f'G5-native-{s}.sources' for s in ('rendertree', 'boxlayout')}
CPP = {'.cpp', '.mm', '.c'}
PAINT_HEADER = re.compile(r'^(?:PaintInfo|.*Painter|.*PaintScope|GraphicsContext.*|ImageBuffer.*|GraphicsLayer.*|NativeImage.*|PlatformDisplay.*|RenderLayerBacking|RenderLayerCompositor|GlyphDisplayListCache|AccessibilityRegionContext|TextShapingResultAndDisplayList)\.h$')
COMPOSE = re.compile(r'WebCore::(?:Style::(?:TreeResolver|Resolver|Builder|BuilderState)|RenderTreeUpdater|StyleImageRenderer)::|(?:vtable for|typeinfo (?:name )?for|VTT for) WebCore::(?:Style::(?:TreeResolver|Resolver|Builder|BuilderState)|RenderTreeUpdater|StyleImageRenderer)(?:$|[ <])')
LAYOUT = re.compile(r'WebCore::(?:Layout|LayoutIntegration|InlineDisplay)::')


def run(cmd, **kwargs):
    p = subprocess.run([str(x) for x in cmd], text=True, capture_output=True, **kwargs)
    if p.returncode:
        raise ValueError(f'command failed ({p.returncode}): {shlex.join([str(x) for x in cmd])}: {p.stderr[-1800:]}')
    return p.stdout


def core_path(rel):
    """The file for a WebCore-relative path (e.g. 'rendering/RenderBlock.cpp') in the first of CORE_DIRS that has it, or None."""
    for d in CORE_DIRS:
        if (d / rel).is_file():
            return d / rel
    return None


def core_files(top, suffixes):
    """WebCore-relative paths of the files with one of `suffixes` below `top` in any of CORE_DIRS."""
    return {p.relative_to(d).as_posix() for d in CORE_DIRS for p in (d / top).rglob('*')
            if p.is_file() and p.suffix in suffixes}


def write_json(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix + '.tmp')
    tmp.write_text(json.dumps(value, indent=2, sort_keys=True) + '\n')
    tmp.replace(path)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def load_module(path, name):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def manifests():
    result = {}
    for stage, path in SOURCES.items():
        lines = [l.split('#', 1)[0].strip() for l in path.read_text().splitlines()]
        entries = [l for l in lines if l]
        if not entries or not any(Path(p).suffix in CPP for p in entries):
            raise ValueError(f'empty native source manifest: {path}')
        if len(set(entries)) != len(entries):
            raise ValueError(f'duplicate entries: {path}')
        for entry in entries:
            p = Path(entry)
            if p.is_absolute() or '..' in p.parts or not core_path(entry):
                raise ValueError(f'invalid/missing native input: {entry}')
            if entry.startswith(('paint/', 'compose/')) or p.name == 'G5IntegratedStageRegistration.cpp':
                raise ValueError(f'upper implementation in native manifest: {entry}')
        result[stage] = entries
    overlap = set(result['rendertree']) & set(result['boxlayout'])
    if any(Path(p).suffix in CPP for p in overlap):
        raise ValueError(f'duplicate native implementation owner: {sorted(overlap)}')
    return result


def reservation_patterns():
    data = json.loads((DOC / 'g5/p0-reservations.json').read_text())
    result = []
    for gate, patterns in data.items():
        if gate.startswith('_'):
            continue
        for pattern in patterns:
            m = re.search(r'\{([^}]*)\}', pattern)
            expanded = [pattern[:m.start()] + alt + pattern[m.end():] for alt in m[1].split(',')] if m else [pattern]
            result += [(gate, x) for x in expanded]
    if not result:
        raise ValueError('empty cross-gate reservation list')
    return result


def reserved_owner(path, patterns=None):
    for gate, pattern in patterns or reservation_patterns():
        if pattern.endswith('/') and path.startswith(pattern) or fnmatch.fnmatchcase(path, pattern):
            return gate
    return None


def declared_outputs(owners, doc=DOC):
    """Packages add only their own namespaced outputs; base rows stay exclusive."""
    result = {}
    packages = {owner.lower() for owner in owners.values()}
    for manifest in sorted((doc / 'g5/owned').glob('*.txt')):
        package = manifest.stem
        if package not in packages or package != package.lower():
            raise ValueError('unknown output package: ' + package)
        entries = [line.split('#', 1)[0].strip() for line in manifest.read_text().splitlines()]
        entries = [line for line in entries if line]
        if not entries:
            raise ValueError('empty package output manifest: ' + str(manifest))
        prefixes = (f'rendering/stage/{package}/', f'layout/algorithms/g5/{package}/',
                    f'paint/g5/{package}/')
        for entry in entries:
            path = Path(entry)
            if (path.is_absolute() or '..' in path.parts or path.as_posix() != entry
                    or not entry.startswith(prefixes) or not core_path(entry)
                    or not any(core_path(entry).resolve().is_relative_to(d.resolve()) for d in CORE_DIRS)):
                raise ValueError(f'invalid/foreign package output: {package}: {entry}')
            if entry in owners or entry in result:
                raise ValueError('duplicate output ownership: ' + entry)
            result[entry] = package
    return result


def ownership():
    rows = list(csv.DictReader((DOC / 'G5-ownership.tsv').open(), delimiter='\t'))
    owners = {}
    for row in rows:
        if row['path'] in owners:
            raise ValueError('duplicate ownership: ' + row['path'])
        owners[row['path']] = row['owner']
    outputs = declared_outputs(owners, DOC)
    owners.update(outputs)
    stages = {}
    for path in sorted((DOC / 'g5').glob('*-stages.tsv')):
        fragment = path.name.removesuffix('-stages.tsv')
        seen = set()
        for row in csv.DictReader(path.open(), delimiter='\t'):
            p = row['path']
            owner = row['package'].lower()
            if p not in owners or owners[p].lower() != owner:
                raise ValueError(f'unowned/foreign stage row: {p}: {owner}')
            if fragment != 'p0' and fragment != owner or p in outputs and fragment != owner:
                raise ValueError(f'foreign stage fragment: {path.name}: {p}')
            if p in seen:
                raise ValueError('duplicate stage claim: ' + p)
            seen.add(p)
            if row['stage'] not in {'rendertree', 'boxlayout', 'paint', 'compose', 'support', 'mixed'}:
                raise ValueError(f'invalid stage: {row}')
            re.compile(row['symbol_regex'])
            if p not in stages or fragment != 'p0':
                # Only the exclusive owner's fragment can replace the baseline.
                stages[p] = row
    current = {p for top in ('rendering', 'layout', 'paint/g5') for p in core_files(top, CPP | {'.h'})}
    missing = {p for p in current - owners.keys() if not reserved_owner(p)}
    if missing:
        raise ValueError('unclassified rendering/layout files: ' + ', '.join(sorted(missing)))
    if set(owners) - stages.keys():
        raise ValueError('ownership without stage: ' + ', '.join(sorted(set(owners) - stages.keys())))
    return owners, stages


def include_inputs(manifests, owners, stages, package=None):
    files = {(stage, path) for stage, paths in manifests.items() for path in paths}
    declared = {path for _, path in files}
    for path, row in stages.items():
        if path not in declared and row['stage'] in {'rendertree', 'boxlayout'}:
            files.add((row['stage'], path))
    files = sorted((stage, path) for stage, path in files
                   if not package or owners[path].lower() == package.lower())
    if not files:
        raise ValueError('empty package/source selection: ' + str(package))
    return files


def ninja_records(build):
    if not (build / 'build.ninja').is_file():
        raise ValueError('missing configured build graph: ' + str(build))
    targets = {line.rsplit(': ', 1)[0] for line in run(['ninja', '-C', build, '-t', 'targets', 'all']).splitlines()}
    records = {}
    resolved = {}  # One canonical mapping per dependency in this Ninja snapshot.
    obj = None
    for line in run(['ninja', '-C', build, '-t', 'deps']).splitlines():
        if line and not line[0].isspace():
            obj = line.split(': #deps', 1)[0]
            if obj in targets:
                records[obj] = []
        elif line.startswith('    ') and obj in records:
            raw = line.strip()
            if raw not in resolved:
                p = Path(raw)
                resolved[raw] = (p if p.is_absolute() else build / p).resolve()
            records[obj].append(resolved[raw])
    if not records:
        raise ValueError('empty active Ninja dependency records')
    return records


def configured_records(build):
    """Like ninja_records, for a tree that scripts/configure.sh configured and that was never built: Ninja's dependency log is
    empty there, so each object's C++ inputs come from the compile commands instead (records_from_compdb). Headers are not
    recorded; only the C++ inputs matter to compiled_ownership."""
    if not (build / 'build.ninja').is_file():
        raise ValueError('missing configured build graph: ' + str(build))
    return records_from_compdb(json.loads(run(['ninja', '-C', build, '-t', 'compdb'])))


def records_from_compdb(entries):
    """{object: [C++ inputs]} from compile-database entries: the compiled file, and for one of WebCore's unified bundles
    (WebCore/DerivedSources/unified-sources/UnifiedSource-*.cpp) every source it includes: a WebCore source from CORE_DIRS,
    or a generated one from the bundle's DerivedSources directory. A member in neither is an error, as is a missing bundle
    or an empty database."""
    records = {}
    for entry in entries:
        obj = entry.get('output', '')
        if not obj.endswith('.o'):
            continue
        source = Path(entry['file'])
        source = (source if source.is_absolute() else Path(entry['directory']) / source).resolve()
        inputs = [source]
        if source.name.startswith('UnifiedSource-') and source.parent.match('WebCore/DerivedSources/unified-sources'):
            if not source.is_file():
                raise ValueError('missing generated unified bundle (run the generate step first): ' + str(source))
            for line in source.read_text().splitlines():
                member = re.match(r'\s*#include\s+"([^"]+)"', line)
                if member:
                    path = core_path(member[1])
                    if path is None and (source.parent.parent / member[1]).is_file():
                        path = source.parent.parent / member[1]
                    if path is None:
                        raise ValueError(f'unresolved unified bundle member: {source.name}: {member[1]}')
                    inputs.append(path.resolve())
        records[obj] = inputs
    if not records:
        raise ValueError('empty compile commands')
    return records


def source_name(path):
    return resolved_source_name(path, tuple(CORE_DIRS))


@functools.lru_cache(maxsize=None)
def resolved_source_name(path, cores):
    resolved = path.resolve()
    for core in cores:
        try:
            return resolved.relative_to(core.resolve()).as_posix()
        except ValueError:
            pass
    return None


def compiled_ownership(build, owners, stages, records):
    problems = []
    bundles = []
    seen = set()
    for obj, deps in records.items():
        inputs = sorted({n for d in deps if (n := source_name(d)) and Path(n).suffix in CPP})
        relevant = [n for n in inputs if n.startswith(('rendering/', 'layout/', 'paint/g5/'))]
        if not relevant:
            continue
        foreign = [n for n in relevant if n not in owners and reserved_owner(n)]
        relevant = [n for n in relevant if n not in foreign]
        for name in relevant:
            if name not in owners or name not in stages:
                raise ValueError(f'compiled source lacks exclusive package/stage: {name}')
            seen.add(name)
        assigned = {stages[n]['stage'] for n in relevant} | ({'foreign'} if foreign else set())
        # The actual bundle is inspected, not attributed to every neighbor.
        if len(assigned) > 1 or 'mixed' in assigned:
            problems.append({'object': obj, 'inputs': inputs, 'stages': sorted(assigned)})
        bundles.append({'object': obj, 'inputs': inputs})
    if not seen:
        raise ValueError('no active compiled rendering/layout source inputs')
    return {'compiled_sources': len(seen), 'bundles': bundles, 'mixed_unified_inputs': problems}


def compiler_flags(build):
    # Use the configured tree's actual command, with no PCH/bundle inheritance.
    data = json.loads(run(['ninja', '-C', build, '-t', 'compdb']))
    candidates = [x for x in data if 'WebCore.dir/' in x.get('output', '') and str(x.get('file', '')).endswith('.cpp')]
    if not candidates:
        raise ValueError('no actual WebCore C++ compile command')
    cmd = shlex.split(candidates[0]['command'])
    if Path(cmd[0]).name == 'ccache': cmd.pop(0)
    result = [cmd[0]]
    i = 1
    while i < len(cmd):
        token = cmd[i]
        if token in {'-o', '-c', '-MF', '-MT', '-MQ', '-include-pch'}:
            i += 2; continue
        if token in {'-MD', '-MMD', '-MP'}:
            i += 1; continue
        if token == '-Xclang' and i + 1 < len(cmd) and cmd[i+1] == '-include-pch':
            i += 4; continue
        result.append(token); i += 1
    return result


def header_mapper(build):
    by_base = collections.defaultdict(list)
    for d in CORE_DIRS:
        for p in d.rglob('*.h'): by_base[p.name].append((p, p.relative_to(d).as_posix()))
    cache = {}
    def mapped(path):
        path = (path if path.is_absolute() else build / path).resolve()
        if not path.is_file():
            raise ValueError('unresolved compiler dependency: ' + str(path))
        direct = source_name(path)
        if direct: return [direct]
        if path.is_relative_to(build / 'WebCore/PrivateHeaders'):
            if path not in cache:
                matches = sorted({rel for p, rel in by_base[path.name] if digest(p) == digest(path)})
                if not matches: raise ValueError('unmapped copied forwarding header: ' + str(path))
                cache[path] = matches
            return cache[path]
        return []
    return mapped


def includes(args, mf=None, own=None, records=None):
    mf = mf or manifests()
    owners, stages = own or ownership()
    build = (ROOT / args.build).resolve()
    records = records or (configured_records(build) if args.configured else ninja_records(build))
    coverage = compiled_ownership(build, owners, stages, records)
    flags = compiler_flags(build)
    mapper = header_mapper(build)
    g1 = load_module(ROOT / 'scripts/check-layer-includes.py', 'g5_g1_data_policy')
    data_policy = g1.load_allow(ROOT / 'scripts/layer-includes-allow.txt')
    files = include_inputs(mf, owners, stages, args.package)
    def classify(path, stage):
        categories = []
        if g1.forbidden(path, data_policy): categories.append('P')
        p = Path(path)
        if PAINT_HEADER.match(p.name) or any(t in p.parts for t in ('skia','displaylists','texmap','coordinated')) or stages.get(path,{}).get('stage')=='paint': categories.append('B')
        if path.startswith('compose/') or 'RenderTreeUpdater' in p.name or p.name in {'StyleTreeResolver.h','StyleResolver.h','StyleBuilder.h','StyleBuilderState.h','StyleImageRenderer.h'}: categories.append('compose')
        if stage == 'rendertree' and (path.startswith('layout/') or stages.get(path,{}).get('stage')=='boxlayout'): categories.append('L')
        return categories
    def scan(item):
        stage, file = item
        extra = ['-include','config.h'] if Path(file).suffix not in CPP else []
        output = run(flags + extra + ['-MM','-MG','-w','-x','c++',core_path(file)], cwd=build)
        if ':' not in output: raise ValueError('incomplete dependency scan: '+file)
        deps = shlex.split(output.replace('\\\n',' ').split(':',1)[1])
        if not deps: raise ValueError('empty dependency scan: '+file)
        names = {name for dep in deps for name in mapper(Path(dep))}
        hidden_cpp = sorted(n for n in names if Path(n).suffix in CPP and n != file)
        violations = {n:classify(n,stage) for n in sorted(names) if n != file and classify(n,stage)}
        # Account for the entire vendored header closure, not just owned files.
        return {'path':file, 'stage':stage, 'package':owners[file], 'mixed':stages[file]['stage']=='mixed', 'violations':violations, 'hidden_cpp_inputs':hidden_cpp, 'dependencies':sorted(names)}
    result = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=int(os.environ.get('JOBS','3'))) as pool:
        for row in pool.map(scan, files):
            result.append(row)
    counts = collections.Counter(cat for row in result for cats in row['violations'].values() for cat in cats)
    package_counts = {}
    for package in sorted({row['package'] for row in result}):
        subset = [row for row in result if row['package']==package]
        package_counts[package] = {'files':len(subset),'mixed':sum(row['mixed'] for row in subset),'pairs':sum(len(row['violations']) for row in subset)}
    summary = {'files':result, 'scanned':len(result), 'violating_files':sum(bool(row['violations']) for row in result), 'pairs':sum(len(row['violations']) for row in result), 'categories':dict(counts), 'mixed_sources':sum(row['mixed'] for row in result), 'hidden_cpp_inputs':sum(len(row['hidden_cpp_inputs']) for row in result), 'packages':package_counts, 'coverage':coverage, 'compiler_flags_sha256':hashlib.sha256(shlex.join(flags).encode()).hexdigest()}
    write_json(OUT / ('includes-'+(args.package or 'all')+'.json'), summary)
    print(f"G5 per-TU includes: {summary['scanned']} files; {summary['pairs']} forbidden file/header pairs; {dict(counts)}; {summary['mixed_sources']} mixed inventory inputs",flush=True)
    print('G5 package inventory: ' + json.dumps(package_counts, sort_keys=True),flush=True)
    failed = bool(summary['pairs'] or summary['mixed_sources'] or summary['hidden_cpp_inputs'] or coverage['mixed_unified_inputs'])
    return summary, failed


def symbol_helpers():
    # Existing tool has an unconditional main(). Load its helper definitions
    # without invoking that CLI; no G1/G2 file/cache is changed.
    source = (ROOT / 'scripts/symbol-closure.py').read_text()
    head, sep, tail = source.rpartition('\nmain()')
    if not sep or tail.strip(): raise ValueError('unsupported symbol-closure helper version')
    module = {'__name__':'g5_symbol_helpers'}
    exec(compile(head, str(ROOT/'scripts/symbol-closure.py'), 'exec'), module)
    return module


def graph_fingerprint(build, archives, paths):
    return {'build':str(build), 'source':str(CORE.resolve()), 'scripts':{p.name:digest(p) for p in [Path(__file__), ROOT/'scripts/symbol-closure.py']}, 'archives':[[str(p),p.stat().st_size,p.stat().st_mtime_ns] for p in archives], 'objects':[[str(p),p.stat().st_size,p.stat().st_mtime_ns] for p in paths]}


def validate_fresh(build, paths, records):
    by_path = {(build / obj).resolve(): deps for obj, deps in records.items()}
    dependencies = {}
    for path in paths:
        if path not in by_path:
            raise ValueError('archive member missing active deps: ' + str(path))
        object_time = path.stat().st_mtime_ns
        for dep in by_path[path]:
            if dep not in dependencies:
                if not dep.is_file():
                    raise ValueError('missing object dependency: ' + str(dep))
                dependencies[dep] = dep.stat().st_mtime_ns
            if dependencies[dep] > object_time:
                raise ValueError(f'stale object {path}: newer dependency {dep}; rebuild first')


def graph(build, records, helpers):
    archives = [build/'lib'/name for name in ('libWebCore.a','libWTFGTK.a','libPAL.a','libbmalloc.a')]
    paths = []
    for archive in archives:
        if not archive.is_file() or archive.stat().st_size == 0: raise ValueError('missing/empty archive: '+str(archive))
        members = run(['ar','t',archive]).splitlines()
        if not members: raise ValueError('empty archive members: '+str(archive))
        for member in members:
            options = [Path(member), archive.parent/member, build/member]
            found = next((p.resolve() for p in options if p.is_file()),None)
            if not found: raise ValueError(f'missing archive member {archive}: {member}')
            paths.append(found)
    validate_fresh(build, paths, records)
    fingerprint = graph_fingerprint(build,archives,paths)
    OUT.mkdir(parents=True,exist_ok=True)
    provenance = OUT/'graph-provenance.json'; cache = OUT/'graph.pkl'
    if not cache.is_file() or not provenance.is_file() or json.loads(provenance.read_text()) != fingerprint:
        print(f'G5 graph: parsing {len(paths)} current objects',flush=True)
        g = helpers['parse_objects']([str(p) for p in paths])
        with cache.open('wb') as f: pickle.dump(g,f)
        write_json(provenance,fingerprint)
    else:
        with cache.open('rb') as f: g=pickle.load(f)
    if [str(p) for p in paths] != g['paths'] or not len(g['node_size']): raise ValueError('stale/empty graph cache')
    return g, fingerprint


def isolation_evidence(crate):
    path = OUT / f'isolation-{crate}.json'
    if not path.is_file():
        raise ValueError('native crate exists without current isolation audit: ' + crate)
    audit = json.loads(path.read_text())
    if audit.get('head') != run(['git', '-C', ROOT, 'rev-parse', 'HEAD']).strip() or not audit.get('passed'):
        raise ValueError('stale/failed isolation audit: ' + crate)
    if not audit.get('artifact_sha256') or not audit.get('archive_sha256'):
        raise ValueError('missing inspected binary/native archive evidence: ' + crate)
    for artifact, expected in (audit['artifact_sha256'] | audit['archive_sha256']).items():
        if not Path(artifact).is_file() or digest(Path(artifact)) != expected:
            raise ValueError('stale isolation artifact: ' + artifact)
    module = load_module(ROOT / 'scripts/g5-audit-isolation.py', 'g5_current_isolation')
    if audit.get('inputs') != module.input_fingerprint([crate] + audit['dependencies']):
        raise ValueError('stale isolation input provenance: ' + crate)
    return audit


def rust_runtime_members(members):
    """Prove shared support objects by exact membership in this Rust sysroot."""
    cargo_home, rustup_home = isolation_module().rust_toolchain(ROOT)
    env = dict(os.environ, CARGO_HOME=str(cargo_home), RUSTUP_HOME=str(rustup_home),
               PATH=str(cargo_home / 'bin') + os.pathsep + os.environ.get('PATH', ''))
    directory = Path(run([cargo_home / 'bin/rustc', '--print', 'target-libdir'], env=env).strip())
    result = {}
    for archive in sorted(directory.glob('*.rlib')):
        names = set(run(['ar', 't', archive]).splitlines()) & members
        if not names:
            continue
        before = digest(archive)
        for member in sorted(names):
            data = subprocess.run(['ar', 'p', str(archive), member], capture_output=True, check=True).stdout
            sha = hashlib.sha256(data).hexdigest()
            result.setdefault(sha, []).append({'archive': str(archive), 'archive_sha256': before,
                                              'member': member, 'object_sha256': sha})
        if digest(archive) != before:
            raise ValueError('Rust runtime archive changed during inspection: ' + str(archive))
    return result


def validate_runtime_provenance(provenance):
    archives = {record['archive']: record['archive_sha256']
                for records in provenance['runtime_objects'].values() for record in records}
    for path, expected in archives.items():
        if digest(Path(path)) != expected:
            raise ValueError('stale Rust runtime ownership evidence: ' + path)


def native_graph(crate, helpers, audit):
    """Use only the current Cargo archives, never the parity-build libraries."""
    archives = audit['archive_sha256']
    owners = audit['archive_owners']
    kinds = audit['archive_kinds']
    if set(kinds) != set(archives) or set(kinds.values()) - {'native', 'staticlib', 'rlib'}:
        raise ValueError('missing/invalid Cargo archive kinds: ' + crate)
    if not archives or set(archives) != set(owners) or crate not in owners.values():
        raise ValueError('missing/extraneous native archive ownership: ' + crate)
    directory = OUT / ('native-' + crate)
    directory.mkdir(parents=True, exist_ok=True)
    objects = {}
    for archive, expected in sorted(archives.items()):
        archive = Path(archive)
        if digest(archive) != expected:
            raise ValueError('stale Cargo archive: ' + str(archive))
        members = run(['ar', 't', archive]).splitlines()
        if not members or len(members) != len(set(members)):
            raise ValueError('empty/ambiguous native archive: ' + str(archive))
        for member in members:
            data = subprocess.run(['ar', 'p', str(archive), member], capture_output=True, check=True).stdout
            if not data.startswith(b'\x7fELF'):
                if member.endswith('.rmeta'):
                    continue  # Rust metadata is not linked machine code.
                raise ValueError(f'non-ELF Cargo archive input: {archive}: {member}')
            if data[4:6] != b'\x02\x01' or int.from_bytes(data[16:18], 'little') != 1:
                raise ValueError(f'unsupported native object format: {archive}: {member}')
            sha = hashlib.sha256(data).hexdigest()
            path = directory / (sha + '.o')
            if not path.is_file() or digest(path) != sha:
                path.write_bytes(data)
            record = {'archive': str(archive), 'member': member, 'package': owners[str(archive)], 'kind': kinds[str(archive)]}
            objects.setdefault(str(path), []).append(record)
    if not objects:
        raise ValueError('empty native object graph: ' + crate)
    object_owners, runtime_objects = {}, {}
    runtime = None
    for path, records in objects.items():
        # A staticlib/rlib can embed a dependency's objects. Its exact build-script
        # archive takes precedence over that aggregate; all origins are retained.
        precise = [r for r in records if r['kind'] == 'native']
        candidates = precise or [r for r in records if r['kind'] == 'rlib'] or records
        claims = {r['package'] for r in candidates}
        if len(claims) == 1:
            object_owners[path] = claims.pop()
        elif not precise and all(r['kind'] == 'staticlib' for r in records):
            if runtime is None:
                runtime = rust_runtime_members({r['member'] for origins in objects.values()
                                                for r in origins if r['kind'] == 'staticlib'})
            sha = Path(path).stem
            if sha not in runtime:
                raise ValueError('shared aggregate object is not in the Rust sysroot: ' + str(records))
            # Every body remains in the graph and is still symbol/edge audited.
            object_owners[path] = 'cargo-runtime'
            runtime_objects[path] = runtime[sha]
        else:
            raise ValueError('ambiguous native body ownership: ' + path + ': ' + str(claims) + ': ' + str(records))
    paths = sorted(objects)
    provenance = {'crate': crate, 'archives': archives, 'archive_owners': owners, 'archive_kinds': kinds,
                  'objects': objects, 'object_owners': object_owners, 'runtime_objects': runtime_objects,
                  'driver_sha256': digest(Path(__file__)),
                  'parser_sha256': digest(ROOT / 'scripts/symbol-closure.py')}
    cache, proof = directory / 'graph.pkl', directory / 'provenance.json'
    if cache.is_file() and proof.is_file() and json.loads(proof.read_text()) == provenance:
        with cache.open('rb') as stream:
            graph = pickle.load(stream)
    else:
        graph = helpers['parse_objects'](paths)
        with cache.open('wb') as stream:
            pickle.dump(graph, stream)
        write_json(proof, provenance)
    if graph['paths'] != paths or not len(graph['node_size']):
        raise ValueError('stale/empty native graph: ' + crate)
    for archive, expected in archives.items():
        if digest(Path(archive)) != expected:
            raise ValueError('Cargo archive changed during graph extraction: ' + archive)
    validate_runtime_provenance(provenance)
    return graph, provenance


def native_exports(crate):
    prefix = 'margen_render_tree_' if crate == 'rendertree' else 'margen_box_layout_'
    required = ['create', 'update_style', 'inspect', 'release'] if crate == 'rendertree' else ['attach', 'run', 'read_result', 'detach']
    return ['^' + prefix + name + '$' for name in required] + ['^' + prefix]


def node_names(g, helpers):
    names = {}
    sections = []
    ids = []
    for n,name in enumerate(g['node_name']):
        m = re.match(r'\.(?:text|rodata|data\.rel\.ro|data|bss|tbss|tdata)\.(?:unlikely\.|hot\.|startup\.)?(.+)',name)
        if m:
            sections.append(m[1]);ids.append(n)
    names.update(zip(ids,helpers['demangle'](sections)))
    all_globals = helpers['demangle'](g['name_list'])
    for i,n in g['defs'].items(): names.setdefault(n,all_globals[i])
    return names,all_globals


def traverse(g, roots, init=False, forbidden=None, cap=6000):
    forbidden = forbidden or (lambda n:False)
    if not roots: raise ValueError('empty root selection')
    if any(forbidden(n) for n in roots): raise ValueError('forbidden root (never silently discarded)')
    seen=set(); pulled=set(); seams=set(); unresolved=set(); stack=list(roots)
    while stack:
        n=stack.pop()
        if n in seen: continue
        seen.add(n); obj=int(g['node_obj'][n])
        if init and obj not in pulled:
            pulled.add(obj)
            for target in g['obj_init'].get(obj,[]):
                if forbidden(target): seams.add((n,int(target)))
                else: stack.append(int(target))
        for ref in g['edges'].get(n,[]):
            ref=int(ref); target=ref if ref>=0 else g['defs'].get(~ref)
            if target is None: unresolved.add(~ref);continue
            if forbidden(target): seams.add((n,target))
            elif target not in seen: stack.append(target)
        if len(seams)>=cap: raise ValueError('6000 seam cap reached; incomplete report')
    return {'seen':seen,'seams':seams,'unresolved':unresolved,'bytes':sum(int(g['node_size'][n]) for n in seen)}


def root_nodes(g, names, expressions, forbidden):
    counts={}; roots=set()
    for expression in expressions:
        matches=[n for i,n in g['defs'].items() if re.search(expression,names[i])]
        counts[expression]=len(matches)
        if not matches: raise ValueError('required root has no matches: '+expression)
        bad=[n for n in matches if forbidden(n)]
        if bad: raise ValueError('forbidden root: '+expression)
        roots.update(matches)
    return sorted(roots),counts


def link_gate(args):
    build=(ROOT/args.build).resolve();mf=manifests();own=ownership();owners,stages=own
    records=ninja_records(build); coverage=compiled_ownership(build,owners,stages,records)
    h=symbol_helpers();g,provenance=graph(build,records,h);names,globals_=node_names(g,h)
    p_rx=re.compile((DOC/'g5/p0-baseline-page-rx.txt').read_text().strip())
    b_rx=re.compile((DOC/'g5/p0-baseline-paint-rx.txt').read_text().strip())
    roots=json.loads((DOC/'g5/p0-baseline-roots.json').read_text())
    stage_roots=json.loads((DOC/'g5/p0-roots.json').read_text())
    # Exact per-object .cpp membership; never use basename group_of as an
    # ownership proof. For unified objects, retain all candidate source owners.
    inputs={}
    for obj,deps in records.items():
        inputs[str((build/obj).resolve())]=[n for p in deps if (n:=source_name(p)) and Path(n).suffix in CPP]
    patterns=[(path,re.compile(row['symbol_regex']),row['stage']) for path,row in stages.items() if row['symbol_regex']!='.*']
    def category(n, core=False):
        name=names.get(n,g['node_name'][n]);cats=[]
        if p_rx.search(name):cats.append('P')
        if b_rx.search(name):cats.append('B')
        if COMPOSE.search(name):cats.append('compose')
        if core and LAYOUT.search(name):cats.append('L')
        candidates=inputs.get(str(Path(g['paths'][int(g['node_obj'][n])]).resolve()),[])
        for path,rx,stage in patterns:
            if path in candidates and rx.search(name) and (stage in {'paint','compose'} or core and stage=='boxlayout'):
                cats.append({'paint':'B','compose':'compose','boxlayout':'L'}[stage])
        # A non-unified object has exact body ownership. A unified object is
        # accepted only if every input has the same declared stage; mixed
        # bundles remain explicit failures in coverage and include inventory.
        assigned={stages[p]['stage'] for p in candidates if p in stages}
        if len(assigned)==1 and all(p in stages for p in candidates):
            stage=next(iter(assigned))
            if stage in {'paint','compose'} or core and stage=='boxlayout':cats.append({'paint':'B','compose':'compose','boxlayout':'L'}[stage])
        return tuple(sorted(set(cats)))
    category=functools.lru_cache(maxsize=None)(category)
    results={};failed=False
    for stage,legacy in [('rendertree','core'),('boxlayout','layout')]:
        expr=list(stage_roots[stage])
        native=ROOT/'crates'/stage
        roots_n,matches=root_nodes(g,globals_,expr,lambda n:bool(category(n,stage=='rendertree')))
        plain=traverse(g,roots_n);initialized=traverse(g,roots_n,True)
        cut=traverse(g,roots_n,True,lambda n:bool(category(n,stage=='rendertree')))
        counts=collections.Counter(cat for _,n in cut['seams'] for cat in category(n,stage=='rendertree'))
        undefined=sorted(globals_[i] for i in initialized['unresolved'] if p_rx.search(globals_[i]) or b_rx.search(globals_[i]) or COMPOSE.search(globals_[i]) or stage=='rendertree' and LAYOUT.search(globals_[i]))
        results[stage]={'root_matches':matches,'plain_bytes':plain['bytes'],'init_plain_bytes':initialized['bytes'],'initializer_delta_bytes':initialized['bytes']-plain['bytes'],'after_cut_bytes':cut['bytes'],'seams':len(cut['seams']),'categories':dict(counts),'unresolved_upper':undefined,'native_present':native.exists(),'edges':[[names.get(s,g['node_name'][s]),names.get(t,g['node_name'][t]),category(t,stage=='rendertree')] for s,t in sorted(cut['seams'])]}
        print(f"G5 {stage}: {plain['bytes']} plain bytes; {initialized['bytes']} init-aware bytes; {len(cut['seams'])} init-aware seams {dict(counts)}; native {'present' if native.exists() else 'not extracted'}",flush=True)
        failed |= bool(cut['seams'] or undefined or not native.exists())

    native_results, isolation = {}, {}
    for crate in ('rendertree', 'boxlayout'):
        if not (ROOT / 'crates' / crate).exists():
            isolation[crate] = {'status': 'pending N1/N2; strict RED'}
            continue
        audit = isolation_evidence(crate)
        isolation[crate] = audit
        ng, native_provenance = native_graph(crate, h, audit)
        native_names, native_globals = node_names(ng, h)
        def native_category(n):
            name = native_names.get(n, ng['node_name'][n])
            categories = []
            if p_rx.search(name): categories.append('P')
            if b_rx.search(name): categories.append('B')
            if COMPOSE.search(name): categories.append('compose')
            if crate == 'rendertree' and LAYOUT.search(name): categories.append('L')
            path = ng['paths'][int(ng['node_obj'][n])]
            if crate == 'rendertree' and native_provenance['object_owners'][path] == 'boxlayout':
                categories.append('L')
            return tuple(sorted(set(categories)))
        native_roots, matches = root_nodes(ng, native_globals, native_exports(crate), native_category)
        plain = traverse(ng, native_roots)
        initialized = traverse(ng, native_roots, True)
        cut = traverse(ng, native_roots, True, native_category)
        undefined = sorted(native_globals[i] for i in initialized['unresolved']
                           if p_rx.search(native_globals[i]) or b_rx.search(native_globals[i])
                           or COMPOSE.search(native_globals[i])
                           or crate == 'rendertree' and LAYOUT.search(native_globals[i]))
        native_results[crate] = {'root_matches': matches, 'plain_bytes': plain['bytes'],
            'init_plain_bytes': initialized['bytes'], 'after_cut_bytes': cut['bytes'],
            'seams': len(cut['seams']), 'unresolved_upper': undefined, 'provenance': native_provenance,
            'edges': [[native_names.get(s, ng['node_name'][s]), native_names.get(t, ng['node_name'][t]), native_category(t)]
                      for s, t in sorted(cut['seams'])]}
        failed |= bool(cut['seams'] or undefined)
        print(f"G5 native {crate}: {plain['bytes']} plain bytes; {len(cut['seams'])} init-aware seams; "
              f"{len(matches)} export expressions; {len(native_provenance['archives'])} current Cargo archives", flush=True)
    # Reproduce original numerical diagnostics alongside the stronger ownership
    # audit. These are measurements, never a proof that simulated cuts exist.
    legacy={}
    for stage in ('core','layout'):
        for label,forbidden,dirs in [('plain',None,None),('page',p_rx.pattern,None),('backend','('+p_rx.pattern+')|('+b_rx.pattern+')',None)]+([('layoutcut','('+p_rx.pattern+')|('+b_rx.pattern+')|WebCore::(Layout|LayoutIntegration|InlineDisplay)::','WebCore/layout')] if stage=='core' else []):
            cmd=[sys.executable,ROOT/'scripts/symbol-closure.py','--build',build,'--src',ROOT/'webkit','--cache',OUT/'graph.pkl']
            if forbidden:cmd+=['--seams',forbidden]
            if dirs:cmd+=['--forbid-dirs',dirs]
            output=run(cmd+[roots[stage]])
            (OUT/f'{stage}-{label}.txt').write_text(output)
            if re.search(r'6000 seams cut',output):raise ValueError('legacy seams exhausted cap')
            if forbidden:
                match=re.search(r'(\d+) seams cut;.*? ([0-9.]+) MB',output)
                if not match:raise ValueError('incomplete legacy seam report')
                legacy[stage+'-'+label]={'seams':int(match[1]),'after_cut_mb':float(match[2])}
            else:
                match=re.search(r'roots: (\d+) symbols; reachable:.*? ([0-9.]+) MB',output)
                if not match or int(match[1])==0:raise ValueError('incomplete legacy plain report')
                legacy[stage+'-'+label]={'root_matches':int(match[1]),'plain_mb':float(match[2])}
    print('G5 original diagnostics: '+json.dumps(legacy,sort_keys=True),flush=True)
    inc,inc_failed=includes(args,mf,own,records);failed |= inc_failed
    # Prove no input changed while reports were produced.
    if provenance != graph_fingerprint(build,[Path(x[0]) for x in provenance['archives']],[Path(x[0]) for x in provenance['objects']]):raise ValueError('graph changed during gate')
    # Revalidate dependencies with a fresh stat snapshot after all reports.
    validate_fresh(build, [Path(x[0]) for x in provenance['objects']], records)
    for crate in native_results:
        validate_runtime_provenance(native_results[crate]['provenance'])
        if isolation_evidence(crate) != isolation[crate]:
            raise ValueError('native isolation inputs changed during gate: ' + crate)
    counts={'head':run(['git','-C',ROOT,'rev-parse','HEAD']).strip(),'provenance':provenance,'stages':results,'native_stages':native_results,'legacy':legacy,'includes':{k:v for k,v in inc.items() if k not in {'files','coverage'}},'coverage':coverage,'isolation':isolation,'passed':not failed}
    write_json(OUT/'counts.json',counts)
    print('G5 gate: '+('RED (measured unfinished cuts)' if failed else 'GREEN'),flush=True)
    return 1 if failed and not args.report_only else 0


def isolation_module():
    return load_module(ROOT / 'scripts/g5-audit-isolation.py', 'g5_isolation_tools')


def self_test():
    global DOC, CORE, OUT, CORE_DIRS
    # Critical fail-closed paths use tiny graphs and real compiler-owned shapes.
    g={'node_obj':[0,1,1], 'node_size':[4,8,16], 'edges':{0:[1]}, 'defs':{}, 'obj_init':{1:[2]}}
    assert traverse(g,[0])['bytes']==12
    assert traverse(g,[0],True)['bytes']==28
    assert traverse(g,[0],True,lambda n:n==2)['seams']=={(1,2)}
    for roots,forbidden in [([],lambda n:False),([0],lambda n:n==0)]:
        try:traverse(g,roots,True,forbidden)
        except ValueError:pass
        else:raise AssertionError('empty/forbidden roots accepted')
    try:traverse(g,[0],True,lambda n:n==1,cap=1)
    except ValueError:pass
    else:raise AssertionError('incomplete seam cap accepted')
    try:root_nodes(g,['unrelated'],['missing'],lambda n:False)
    except ValueError:pass
    else:raise AssertionError('missing root accepted')
    import tempfile
    def expect_error(fn, what):
        try: fn()
        except ValueError: return
        raise AssertionError(what + ' accepted')
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        # Stale graph: an object older than one of its recorded dependencies.
        obj, dep = tmp / 'a.o', tmp / 'a.cpp'
        obj.write_text('o'); dep.write_text('c')
        os.utime(obj, ns=(1_000_000_000, 1_000_000_000))
        expect_error(lambda: validate_fresh(tmp, [obj.resolve()], {'a.o': [dep.resolve()]}), 'stale object')
        expect_error(lambda: validate_fresh(tmp, [obj.resolve()], {}), 'archive member without deps')
        os.utime(obj, ns=(time.time_ns(), time.time_ns()))
        validate_fresh(tmp, [obj.resolve()], {'a.o': [dep.resolve()]})
        # Mixed unified inputs: one bundle with two stages, or an unsplit file.
        owners = {'rendering/A.cpp': 'a1', 'rendering/B.cpp': 'b1', 'rendering/C.cpp': 'b1'}
        stages = {'rendering/A.cpp': {'stage': 'rendertree'}, 'rendering/B.cpp': {'stage': 'boxlayout'}, 'rendering/C.cpp': {'stage': 'mixed'}}
        rec = lambda *names: [CORE / n for n in names]
        cov = compiled_ownership(tmp, owners, stages, {'u1.o': rec('rendering/A.cpp', 'rendering/B.cpp'), 'u2.o': rec('rendering/C.cpp'), 'u3.o': rec('rendering/A.cpp')})
        assert [p['object'] for p in cov['mixed_unified_inputs']] == ['u1.o', 'u2.o'], cov['mixed_unified_inputs']
        expect_error(lambda: compiled_ownership(tmp, owners, stages, {'u.o': rec('rendering/Unowned.cpp')}), 'unowned compiled source')
        expect_error(lambda: compiled_ownership(tmp, owners, stages, {'u.o': rec('dom/Node.cpp')}), 'no rendering/layout input')
        cov = compiled_ownership(tmp, owners, stages, {'u.o': rec('rendering/A.cpp', 'rendering/updating/ElementRendererFactory+Element.cpp')})
        assert cov['mixed_unified_inputs'], 'foreign reserved file hidden in a stage bundle'
        # Manifests: empty, upper implementation, duplicate native owner.
        global SOURCES
        saved = SOURCES
        try:
            for rt, bl in [('# empty\n', 'rendering/stage/RenderStageServices.cpp\n'),
                           ('paint/g5/p0/G5IntegratedStageRegistration.cpp\nrendering/stage/RenderStageServices.cpp\n', 'rendering/RenderView.cpp\n'),
                           ('rendering/stage/RenderStageServices.cpp\n', 'rendering/stage/RenderStageServices.cpp\n'),
                           ('../escape.cpp\n', 'rendering/RenderView.cpp\n')]:
                (tmp / 'rt').write_text(rt); (tmp / 'bl').write_text(bl)
                SOURCES = {'rendertree': tmp / 'rt', 'boxlayout': tmp / 'bl'}
                expect_error(manifests, 'bad manifest ' + repr(rt))
        finally:
            SOURCES = saved

    # Real package-owned declarations work without changing the central table.
    with tempfile.TemporaryDirectory(prefix='g5-owned-test-') as tmp:
        tmp = Path(tmp)
        saved_doc, saved_core, saved_dirs = DOC, CORE, CORE_DIRS
        try:
            DOC, CORE = tmp / 'docs', tmp / 'WebCore'
            # A second directory stands for a crate's native/Source/WebCore: its files count as WebCore's too.
            crate_core = tmp / 'crate/native/Source/WebCore'
            CORE_DIRS = [CORE, crate_core]
            (DOC / 'g5/owned').mkdir(parents=True)
            (CORE / 'rendering').mkdir(parents=True)
            (CORE / 'rendering/A.cpp').write_text('int a;')
            (crate_core / 'rendering').mkdir(parents=True)
            (crate_core / 'rendering/A.h').write_text('int a();')
            new = 'layout/algorithms/g5/b1/RenderBoxLayout.cpp'
            (CORE / new).parent.mkdir(parents=True)
            (CORE / new).write_text('int b;')
            (DOC / 'G5-ownership.tsv').write_text('owner\tpath\nb1\trendering/A.cpp\nb1\trendering/A.h\n')
            (DOC / 'g5/p0-reservations.json').write_text('{"G3": ["dom/"]}')
            header = 'package\tpath\tstage\tsymbol_regex\tevidence\n'
            (DOC / 'g5/p0-stages.tsv').write_text(header + 'b1\trendering/A.cpp\tmixed\t.*\tbaseline\n'
                                                  + 'b1\trendering/A.h\tmixed\t.*\tbaseline\n')
            manifest = DOC / 'g5/owned/b1.txt'
            fragment = DOC / 'g5/b1-stages.tsv'
            manifest.write_text(new + '\n')
            fragment.write_text(header + f'b1\t{new}\tboxlayout\t.*\tpackage output\n')
            owners, stages = ownership()
            assert owners[new] == 'b1' and stages[new]['stage'] == 'boxlayout'
            assert include_inputs({'rendertree': ['rendering/A.cpp']}, owners, stages, 'b1') == [
                ('boxlayout', new), ('rendertree', 'rendering/A.cpp')]
            assert compiled_ownership(tmp, owners, stages, {'new.o': [CORE / new]})['compiled_sources'] == 1
            assert source_name(crate_core / 'rendering/A.h') == 'rendering/A.h' and core_path('rendering/A.h') == crate_core / 'rendering/A.h'
            (crate_core / 'rendering/Unclassified.h').write_text('')
            expect_error(ownership, 'unclassified file in a crate directory')
            (crate_core / 'rendering/Unclassified.h').unlink()
            # A configured, never built tree: inputs from the compile commands and the unified bundles' includes.
            bundle = tmp / 'build/WebCore/DerivedSources/unified-sources/UnifiedSource-rendering-1.cpp'
            bundle.parent.mkdir(parents=True)
            bundle.write_text('#include "rendering/A.cpp"\n#include "' + new + '"\n#include "Generated.cpp"\n')
            (bundle.parent.parent / 'Generated.cpp').write_text('int g;')
            entries = [{'directory': str(tmp / 'build'), 'file': str(bundle), 'output': 'u1.o'},
                       {'directory': str(tmp / 'build'), 'file': str(CORE / new), 'output': 'n.o'},
                       {'directory': str(tmp / 'build'), 'file': 'gen.cpp', 'output': 'gen.h'}]
            records = records_from_compdb(entries)
            assert sorted(records) == ['n.o', 'u1.o'] and records['u1.o'][1:] == [
                (CORE / 'rendering/A.cpp').resolve(), (CORE / new).resolve(), (bundle.parent.parent / 'Generated.cpp').resolve()]
            assert compiled_ownership(tmp, owners, stages, records)['compiled_sources'] == 2
            bundle.write_text('#include "rendering/Missing.cpp"\n')
            expect_error(lambda: records_from_compdb(entries), 'unresolved unified bundle member')
            bundle.unlink()
            expect_error(lambda: records_from_compdb(entries), 'missing unified bundle')
            expect_error(lambda: records_from_compdb([]), 'empty compile commands')
            fragment.unlink()
            expect_error(ownership, 'declared output without family stage')
            fragment.write_text(header + f'b1\t{new}\tboxlayout\t.*\toutput\n' * 2)
            expect_error(ownership, 'duplicate stage claim')
            fragment.write_text(header + f'b1\t{new}\tboxlayout\t.*\toutput\n')
            manifest.write_text(new + '\n' + new + '\n')
            expect_error(ownership, 'duplicate output claim')
            manifest.write_text('layout/algorithms/g5/f/Foreign.cpp\n')
            expect_error(ownership, 'foreign output namespace')
            manifest.write_text('../escape.cpp\n')
            expect_error(ownership, 'escaping output')
            manifest.write_text('rendering/A.cpp\n')
            expect_error(ownership, 'central ownership override')
        finally:
            DOC, CORE, CORE_DIRS = saved_doc, saved_core, saved_dirs

    # Native-present path: these C ABI exports exist only in a Cargo-style
    # native archive, never in the integrated libWebCore graph.
    with tempfile.TemporaryDirectory(prefix='g5-native-export-test-') as tmp:
        tmp = Path(tmp)
        saved_out = OUT
        try:
            OUT = tmp / 'reports'
            archive = tmp / 'target/release/build/rendertree-fixture/out/libmargen_rendertree.a'
            archive.parent.mkdir(parents=True)
            source, obj = tmp / 'abi.cpp', tmp / 'abi.o'
            source.write_text('\n'.join('extern "C" int margen_render_tree_' + name
                                         + '() { return 7; }'
                                         for name in ('create', 'update_style', 'inspect', 'release', 'extra')))
            run([isolation_module().clang_cxx(), '-ffunction-sections', '-fdata-sections', '-c', source, '-o', obj])
            run(['ar', 'rcs', archive, obj])
            audit = {'archive_sha256': {str(archive): digest(archive)},
                     'archive_owners': {str(archive): 'rendertree'},
                     'archive_kinds': {str(archive): 'native'}}
            helpers = symbol_helpers()
            native, provenance = native_graph('rendertree', helpers, audit)
            names, globals_ = node_names(native, helpers)
            roots, matches = root_nodes(native, globals_, native_exports('rendertree'), lambda n: False)
            assert all(matches.values()) and matches['^margen_render_tree_'] == 5, matches
            assert traverse(native, roots, True)['bytes'] > 0
            assert set(provenance['object_owners'].values()) == {'rendertree'}
            assert all(record['archive'] == str(archive)
                       for records in provenance['objects'].values() for record in records)
            cached, _ = native_graph('rendertree', helpers, audit)
            assert cached['paths'] == native['paths']

            # Also exercise a real Cargo staticlib, not a parity archive or an
            # assumed filename under target/release.
            fixture = tmp / 'fixture'
            crate = fixture / 'crates/rendertree'
            (crate / 'src').mkdir(parents=True)
            (fixture / 'Cargo.toml').write_text('[workspace]\nresolver = "2"\nmembers = ["crates/rendertree"]\n')
            (crate / 'Cargo.toml').write_text('[package]\nname = "rendertree"\nversion = "0.0.1"\nedition = "2021"\n'
                                             '[lib]\ncrate-type = ["staticlib", "rlib"]\n')
            (crate / 'src/lib.rs').write_text('\n'.join(
                '#[no_mangle] pub extern "C" fn margen_render_tree_' + name + '() -> u32 { 7 }'
                for name in ('create', 'update_style', 'inspect', 'release', 'extra'))
                + '\n#[test] fn exports_work() { assert_eq!(margen_render_tree_create(), 7); }\n')
            isolation = load_module(ROOT / 'scripts/g5-audit-isolation.py', 'g5_native_export_fixture')
            cargo_kinds = {}
            bins, archive_owners, metadata, output = isolation.isolated_build(
                'rendertree', ['rendertree'], fixture, tmp / 'isolated', tmp / 'cargo-target', ROOT,
                archive_kinds=cargo_kinds)
            assert any(p.endswith('.a') for p in archive_owners), archive_owners
            cargo_audit = {'archive_sha256': {p: digest(Path(p)) for p in archive_owners},
                           'archive_owners': archive_owners, 'archive_kinds': cargo_kinds}
            cg, cp = native_graph('rendertree', helpers, cargo_audit)
            _, globals_ = node_names(cg, helpers)
            cr, cm = root_nodes(cg, globals_, native_exports('rendertree'), lambda n: False)
            assert cm['^margen_render_tree_'] == 5 and traverse(cg, cr, True)['bytes'] > 0
            assert 'test result: ok. 1 passed' in output

            # Both dependency and consumer emit aggregate staticlibs in Cargo's
            # newer per-package .../build/<crate>/<hash>/out layout.
            box = fixture / 'crates/boxlayout'
            (box / 'src').mkdir(parents=True)
            (fixture / 'Cargo.toml').write_text('[workspace]\nresolver = "2"\nmembers = ["crates/rendertree", "crates/boxlayout"]\n')
            (box / 'Cargo.toml').write_text('[package]\nname="boxlayout"\nversion="0.0.1"\nedition="2021"\n'
                                           '[lib]\ncrate-type=["staticlib","rlib"]\n'
                                           '[dependencies]\nrendertree={path="../rendertree"}\n')
            (box / 'src/lib.rs').write_text('\n'.join(
                '#[no_mangle] pub extern "C" fn margen_box_layout_' + name
                + '() -> u32 { rendertree::margen_render_tree_create() }'
                for name in ('attach', 'run', 'read_result', 'detach'))
                + '\n#[test] fn dep_exports_work() { assert_eq!(margen_box_layout_attach(),7); }\n')
            dependency_kinds = {}
            _, dependency_owners, _, _ = isolation.isolated_build('boxlayout', ['boxlayout','rendertree'],
                fixture, tmp / 'isolated', tmp / 'cargo-target', ROOT, archive_kinds=dependency_kinds)
            dependency_audit = {'archive_sha256': {p: digest(Path(p)) for p in dependency_owners},
                                'archive_owners': dependency_owners, 'archive_kinds': dependency_kinds}
            dg, dp = native_graph('boxlayout', helpers, dependency_audit)
            _, dep_globals = node_names(dg, helpers)
            dr, dm = root_nodes(dg, dep_globals, native_exports('boxlayout'), lambda n: False)
            assert all(dm.values()) and traverse(dg, dr, True)['bytes'] > 0
            assert 'cargo-runtime' in set(dp['object_owners'].values())
            assert set(dp['archive_kinds'].values()) == {'staticlib','rlib'}

            # Identical custom objects in two aggregate archives are NOT
            # treated as runtime unless their bytes occur in the Rust sysroot.
            other = tmp / 'not-runtime.a'
            run(['ar', 'rcs', other, obj])
            forged = {'archive_sha256': {str(p): digest(p) for p in (archive, other)},
                      'archive_owners': {str(archive): 'rendertree', str(other): 'boxlayout'},
                      'archive_kinds': {str(archive): 'staticlib', str(other): 'staticlib'}}
            expect_error(lambda: native_graph('boxlayout', helpers, forged), 'unproven shared native object')
            runtime_proof = {'runtime_objects': {'object': [{'archive': str(archive),
                                                            'archive_sha256': digest(archive)}]}}
            validate_runtime_provenance(runtime_proof)
            archive.write_bytes(archive.read_bytes() + b'changed')
            expect_error(lambda: native_graph('rendertree', helpers, audit), 'stale Cargo archive')
            expect_error(lambda: validate_runtime_provenance(runtime_proof), 'stale runtime ownership proof')
        finally:
            OUT = saved_out
    assert reserved_owner('rendering/updating/ElementRendererFactory+Element.cpp') == 'G3'
    assert reserved_owner('rendering/RenderObject.cpp') is None
    print('G5 tooling unit checks GREEN: empty/missing/forbidden roots, init-only upper edge, cap exhaustion, '
          'stale graph, mixed unified inputs, foreign file in a stage bundle, empty/upper/duplicate/escaping manifests, '
          'package output declarations, include/compiled coverage, foreign/duplicate/missing-stage claims, '
          'files in crate directories, configured-tree compile records, '
          'native Cargo-archive exports outside libWebCore, native ownership/cache/stale evidence, dependent Cargo staticlibs in per-package output layout')


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--build',default=os.environ.get('BUILD_DIR','build/g1'))
    ap.add_argument('--package')
    ap.add_argument('--report-only',action='store_true')
    ap.add_argument('--configured',action='store_true',
                    help='per-TU scan of a configured tree that was never built (no Ninja dependency log); not for the link gate')
    ap.add_argument('--link-gate',action='store_true',help=argparse.SUPPRESS)
    ap.add_argument('--self-test',action='store_true')
    args=ap.parse_args()
    try:
        if args.self_test:self_test();return 0
        if args.link_gate and args.configured:raise ValueError('the link gate needs a built tree, not --configured')
        if args.link_gate:return link_gate(args)
        _,failed=includes(args)
        return 1 if failed and not args.report_only else 0
    except (ValueError,OSError,KeyError,json.JSONDecodeError,pickle.UnpicklingError) as error:
        print('ERROR: '+str(error),file=sys.stderr);return 2


if __name__=='__main__':sys.exit(main())
