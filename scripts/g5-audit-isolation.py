#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""G5 native-crate isolation audit (rendertree, boxlayout).

Builds/tests a copied workspace with no engine tree, under the isolation lock.
Cargo JSON identifies every current test executable, including fresh cached
artifacts. Direct scans cover defined and unresolved symbols in every binary,
require nonzero passing tests, and record input, binary and archive hashes so
g5-gate.sh rejects a stale or unrelated binary. It also checks the one-way
boxlayout -> rendertree dependency and that no build script reaches the
webkit tree, an engine build directory, libWebCore or a raster backend.

Usage: scripts/g5-audit-isolation.py {rendertree|boxlayout}
Writes build/closure/g5/isolation-<crate>.json. Exit 0 pass, 1 fail, 2 error.
"""
import fcntl
import hashlib
import json
import os
import shutil
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DOC = ROOT / 'docs/cut/g5'
OUT = ROOT / 'build/closure/g5'
TARGET = Path('/tmp/margen-isolation-target')
SOURCE = Path('/tmp/margen-isolation-src')
LOCK = Path('/tmp/margen-isolation.lock')
CRATES = {'rendertree', 'boxlayout'}
COMPOSE = r'WebCore::(Style::(TreeResolver|Resolver|Builder|BuilderState)|RenderTreeUpdater|StyleImageRenderer)'
LAYOUT = r'WebCore::(Layout|LayoutIntegration|InlineDisplay)::'
UPPER_BUILD = re.compile(r'webkit/|build/g1|libWebCore|WebCore\.a|rustc-link-lib=[^\n]*(skia|Skia|WebCore)')


def clang_cxx():
    """The C++ compiler for the self-test fixtures: the first of clang++-20, clang++-18, clang++ on PATH (the build container
    has clang++-20, a developer machine often only clang++-18 or an unversioned clang++)."""
    for name in ('clang++-20', 'clang++-18', 'clang++'):
        if shutil.which(name):
            return name
    raise ValueError('no clang++ (looked for clang++-20, clang++-18, clang++)')


def ere(python_rx):
    # check-isolation.sh greps with ERE: drop non-capturing group markers.
    return python_rx.replace('(?:', '(')


def crate_dir(crate, root=None):
    """A crate's directory, relative to the repo root: crates/NAME, crates/support/NAME or crates/internal/NAME."""
    root = root or ROOT
    for rel in (f'crates/{crate}', f'crates/support/{crate}', f'crates/internal/{crate}'):
        if (root / rel / 'Cargo.toml').is_file():
            return rel
    return f'crates/{crate}'


def path_deps(crate):
    here = ROOT / crate_dir(crate)
    text = (here / 'Cargo.toml').read_text()
    return sorted({(here / p).resolve().name for p in re.findall(r'path\s*=\s*"(\.\.[^"]+)"', text)})


def closure(crate):
    seen, stack = [], [crate]
    while stack:
        c = stack.pop()
        if c in seen:
            continue
        if not (ROOT / crate_dir(c) / 'Cargo.toml').is_file():
            raise ValueError('missing crate: ' + c)
        seen.append(c)
        stack.extend(path_deps(c))
    return seen


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def inspect_artifacts(binaries, forbidden):
    """Scan all selected artifacts, defined AND unresolved; never sample."""
    regex = re.compile(forbidden)
    artifacts, reports = {}, {}
    if not binaries:
        raise ValueError('no current test artifacts to inspect')
    for binary in binaries:
        before = sha(binary)
        symbols = []
        for mode in ('--defined-only', '--undefined-only'):
            result = subprocess.run(['nm', '-C', mode, str(binary)],
                                    text=True, capture_output=True)
            if result.returncode or result.stderr.strip():
                raise ValueError(f'nm inspection failed: {binary}: {result.stderr.strip()}')
            symbols.extend(result.stdout.splitlines())
        if not symbols:
            raise ValueError('empty symbol inspection: ' + str(binary))
        hits = [line for line in symbols if regex.search(line)]
        if hits:
            raise ValueError(f'forbidden symbols in {binary}: ' + '; '.join(hits[:12]))
        libraries = subprocess.run(['ldd', str(binary)], text=True, capture_output=True)
        library_text = libraries.stdout + libraries.stderr
        if libraries.returncode and not re.search(r'not a dynamic executable|statically linked', library_text):
            raise ValueError('library inspection failed: ' + str(binary))
        if re.search(r'libWebCore|lib[Ss]kia|not found', library_text):
            raise ValueError('forbidden/missing native library: ' + str(binary))
        after = sha(binary)
        if before != after:
            raise ValueError('artifact changed during inspection: ' + str(binary))
        artifacts[str(binary)] = after
        reports[str(binary)] = {'symbols_scanned': len(symbols), 'libraries': library_text}
    if set(artifacts) != {str(p) for p in binaries}:
        raise ValueError('present artifact was not inspected')
    return artifacts, reports


def input_fingerprint(deps, root=ROOT):
    files = [root / p for p in ('Cargo.toml', 'Cargo.lock', '.cargo/config.toml')]
    for crate in deps:
        files += sorted(p for p in (root / crate_dir(crate, root)).rglob('*')
                        if p.is_file() and not {'target', '.git'} & set(p.parts))
    return {str(p.relative_to(root)): sha(p) for p in files if p.is_file()}


def rust_toolchain(toolchain_root):
    """(CARGO_HOME, RUSTUP_HOME) chosen as scripts/rust-env.sh does: the project-local toolchain in third_party/rust,
    else the user's rustup install (~/.cargo, ~/.rustup)."""
    local = toolchain_root / 'third_party/rust'
    if (local / 'rustup/toolchains').is_dir() and os.access(local / 'cargo/bin/cargo', os.X_OK):
        return local / 'cargo', local / 'rustup'
    home = Path.home()
    if (home / '.rustup/toolchains').is_dir() and os.access(home / '.cargo/bin/cargo', os.X_OK):
        return home / '.cargo', home / '.rustup'
    raise ValueError('no Rust toolchain (third_party/rust or ~/.rustup)')


def isolated_build(crate, deps, root=ROOT, source=SOURCE, target=TARGET, toolchain_root=None, archive_kinds=None):
    """Cargo identifies the exact current binaries, including fresh cache hits."""
    toolchain_root = toolchain_root or root
    archive_kinds = archive_kinds if archive_kinds is not None else {}
    cargo_home, rustup_home = rust_toolchain(toolchain_root)
    cargo = cargo_home / 'bin/cargo'
    env = dict(os.environ, CARGO_HOME=str(cargo_home),
               PATH=str(cargo_home / 'bin') + os.pathsep + os.environ.get('PATH', ''),
               RUSTUP_HOME=str(rustup_home),
               CARGO_TARGET_DIR=str(target))
    shutil.rmtree(source, ignore_errors=True)
    (source / 'crates' / 'support').mkdir(parents=True)
    (source / 'crates' / 'internal').mkdir()
    (source / '.cargo').mkdir()
    try:
        for dep in deps:
            # Symbolic links are copied as links: vendored trees (margen-skia's Skia) hold links into parts
            # of their upstream that are not vendored, which Cargo never reads.
            shutil.copytree(root / crate_dir(dep, root), source / crate_dir(dep, root), symlinks=True,
                            ignore=shutil.ignore_patterns('target', '.git'))
        for name in ('Cargo.lock', '.cargo/config.toml'):
            if (root / name).is_file():
                shutil.copy2(root / name, source / name)
        workspace = (root / 'Cargo.toml').read_text()
        package = re.search(r'(?ms)^\[workspace.package\]\n.*?(?=^\[|\Z)', workspace)
        (source / 'Cargo.toml').write_text('[workspace]\nresolver = "2"\nmembers = '
            + json.dumps([crate_dir(dep, root) for dep in deps]) + '\n'
            + (package[0] if package else '') + '\n[profile.release]\ndebug = false\nlto = false\n')
        metadata = subprocess.run([cargo, 'metadata', '--format-version=1', '--no-deps'],
                                  cwd=source, env=env, text=True, capture_output=True, check=True)
        packages = json.loads(metadata.stdout)['packages']
        expected = (source / 'crates' / crate / 'Cargo.toml').resolve()
        package_id = next(p['id'] for p in packages if Path(p['manifest_path']).resolve() == expected)
        package_names = {p['id']: Path(p['manifest_path']).parent.name for p in packages}
        result = subprocess.run([cargo, 'test', '--release', '-p', crate,
                                 '-j', os.environ.get('JOBS', '3'), '--message-format=json'],
                                cwd=source, env=env, text=True, capture_output=True)
        messages, text_lines = [], []
        for line in result.stdout.splitlines():
            try:
                message = json.loads(line)
            except json.JSONDecodeError:
                text_lines.append(line)
            else:
                if isinstance(message, dict) and 'reason' in message:
                    messages.append(message)
                else:
                    text_lines.append(line)
        output = '\n'.join(text_lines) + '\n' + result.stderr
        if result.returncode or not any(m.get('reason') == 'build-finished' and m.get('success') for m in messages):
            raise ValueError('isolated Cargo build/tests failed: ' + output[-5000:])
        artifacts = [m for m in messages if m.get('reason') == 'compiler-artifact'
                     and m.get('package_id') == package_id and m.get('executable')]
        if not any(m.get('profile', {}).get('test') for m in artifacts):
            raise ValueError('Cargo reported no current test executable for ' + crate)
        binaries = sorted({Path(m['executable']).resolve() for m in artifacts})
        for binary in binaries:
            if not binary.is_relative_to(target.resolve()) or not binary.is_file():
                raise ValueError('invalid current Cargo executable: ' + str(binary))
        archives = {}
        for message in messages:
            owner = package_names.get(message.get('package_id'))
            if not owner:
                continue
            if message.get('reason') == 'compiler-artifact' and not message.get('profile', {}).get('test'):
                for name in message.get('filenames', []):
                    path = Path(name)
                    if path.suffix in {'.a', '.rlib'}:
                        archives[str(path.resolve())] = owner
                        archive_kinds[str(path.resolve())] = 'rlib' if path.suffix == '.rlib' else 'staticlib'
            if message.get('reason') == 'build-script-executed':
                lines = json.dumps({k: message.get(k) for k in ('linked_libs', 'linked_paths')})
                if UPPER_BUILD.search(lines):
                    raise ValueError('forbidden emitted native link directive: ' + lines)
                paths = [Path(p.removeprefix('native=')) for p in message.get('linked_paths', [])
                         if not re.match(r'^(dependency|framework|crate)=', p)]
                for lib in message.get('linked_libs', []):
                    if lib.startswith(('dylib=', 'framework=')):
                        continue
                    name = lib.split('=', 1)[-1]
                    matches = {str((path / ('lib' + name + '.a')).resolve()) for path in paths
                               if (path / ('lib' + name + '.a')).is_file()}
                    if lib.startswith('static') and not matches:
                        raise ValueError('missing current native archive for ' + lib)
                    archives.update({path: owner for path in matches})
                    archive_kinds.update({path: 'native' for path in matches})
        if any(not Path(p).is_relative_to(target.resolve()) for p in archives):
            raise ValueError('native archive is outside the isolated target directory')
        return binaries, archives, artifacts, output
    finally:
        shutil.rmtree(source, ignore_errors=True)


def audit(crate):
    if crate not in CRATES:
        raise ValueError('not a G5 crate: ' + crate)
    deps = closure(crate)
    problems = []
    upper_deps = {'paintlist', 'pixpaint', 'pagerun', 'docshot', 'pageview', 'hostbridge', 'margen'} & set(deps)
    if upper_deps:
        problems.append('upper-stage Cargo dependencies: ' + ', '.join(sorted(upper_deps)))
    if 'boxlayout' in deps[1:] and crate == 'rendertree':
        problems.append('rendertree depends on boxlayout (must be one-way boxlayout -> rendertree)')
    if crate == 'boxlayout' and 'rendertree' not in deps:
        problems.append('boxlayout does not depend on rendertree')
    for c in deps:
        build_rs = ROOT / 'crates' / c / 'build.rs'
        if build_rs.is_file() and UPPER_BUILD.search(build_rs.read_text()):
            problems.append(f'{c}/build.rs references the webkit tree, an engine build or a raster/engine library')
    forbidden = [ere((DOC / 'p0-baseline-page-rx.txt').read_text().strip()),
                 ere((DOC / 'p0-baseline-paint-rx.txt').read_text().strip()), COMPOSE]
    if crate == 'rendertree':
        forbidden.append(LAYOUT)
    rx = '|'.join('(' + f + ')' for f in forbidden)
    LOCK.touch(exist_ok=True)
    with LOCK.open('w') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        inputs = input_fingerprint(deps)
        archive_kinds = {}
        bins, archive_owners, cargo_artifacts, output = isolated_build(crate, deps, archive_kinds=archive_kinds)
        artifacts, inspections = inspect_artifacts(bins, rx)
        archive_sha256 = {p: sha(Path(p)) for p in archive_owners}
        if inputs != input_fingerprint(deps):
            raise ValueError('crate inputs changed during isolated build/audit')
        deps_report = ''
        if artifacts:
            d = subprocess.run(['bash', ROOT / 'scripts/g5-list-deps.sh', '--crate', crate] + list(artifacts),
                               cwd=ROOT, text=True, capture_output=True)
            deps_report = d.stdout + d.stderr
            if d.returncode:
                problems.append('dependency listing failed')
            if re.search(r'libWebCore|libskia|libSkia', deps_report):
                problems.append('engine/raster library linked')
    passed_tests = sum(int(n) for n in re.findall(r'test result: ok\. (\d+) passed', output))
    if re.search(r'test result: FAILED|^error', output, re.M):
        problems.append('isolated build or tests failed')
    if not passed_tests:
        problems.append('zero passing tests (an empty wrapper is not evidence)')
    if not artifacts:
        problems.append('no current Cargo test binary was inspected')
    head = subprocess.run(['git', '-C', ROOT, 'rev-parse', 'HEAD'], text=True, capture_output=True).stdout.strip()
    result = {'crate': crate, 'head': head, 'dependencies': deps[1:], 'passed': not problems,
              'problems': problems, 'tests_passed': passed_tests, 'artifact_sha256': artifacts,
              'inputs': inputs, 'archive_sha256': archive_sha256, 'archive_owners': archive_owners,
              'archive_kinds': archive_kinds,
              'cargo_artifacts': cargo_artifacts, 'inspections': inspections, 'check_isolation_output': output[-6000:], 'deps_report': deps_report[-6000:]}
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / f'isolation-{crate}.json').write_text(json.dumps(result, indent=2, sort_keys=True) + '\n')
    print(f"G5 isolation {crate}: {'OK' if not problems else 'FAILED: ' + '; '.join(problems)}; "
          f"{passed_tests} tests; {len(artifacts)} artifacts")
    return 0 if not problems else 1


def self_test():
    import tempfile
    with tempfile.TemporaryDirectory(prefix='g5-isolation-test-') as tmp:
        tmp = Path(tmp)
        def compile_binary(name, source):
            cpp, binary = tmp / (name + '.cpp'), tmp / name
            cpp.write_text(source)
            subprocess.run([clang_cxx(), cpp, '-o', binary], check=True, capture_output=True)
            return binary
        clean = compile_binary('clean', 'int main() { return 0; }')
        forbidden = compile_binary('rendertree-current', """
namespace WebCore { struct Page { static int probe(); }; int Page::probe() { return 1; } }
int main() { return WebCore::Page::probe(); }
""")
        bins = []
        for i in range(20):
            binary = tmp / f'old-clean-{i}'
            binary.write_bytes(clean.read_bytes())
            binary.chmod(0o755)
            bins.append(binary)
        artifacts, reports = inspect_artifacts(bins, r'WebCore::Page')
        assert len(artifacts) == len(reports) == 20
        try:
            inspect_artifacts(bins + [forbidden], r'WebCore::Page')
        except ValueError as error:
            assert 'forbidden symbols' in str(error) and str(forbidden) in str(error)
        else:
            raise AssertionError('current forbidden binary beyond the old 20-artifact sample passed')
        unresolved = compile_binary('unresolved', """
namespace WebCore { __attribute__((weak)) int pageProbe(); }
int main() { return WebCore::pageProbe ? WebCore::pageProbe() : 0; }
""")
        try:
            inspect_artifacts([unresolved], r'WebCore::pageProbe')
        except ValueError as error:
            assert 'forbidden symbols' in str(error)
        else:
            raise AssertionError('unresolved forbidden symbol passed')
        try:
            inspect_artifacts([tmp / 'missing'], 'anything')
        except OSError:
            pass
        else:
            raise AssertionError('uninspectable binary passed')

    # Real Cargo metadata and execution prove cache hits are current evidence.
    with tempfile.TemporaryDirectory(prefix='g5-cargo-cache-test-') as tmp:
        tmp = Path(tmp)
        root, source, target = tmp / 'root', tmp / 'isolated', tmp / 'target'
        crate = root / 'crates/rendertree'
        (crate / 'src').mkdir(parents=True)
        (root / 'Cargo.toml').write_text('[workspace]\nresolver = "2"\nmembers = ["crates/rendertree"]\n')
        (crate / 'Cargo.toml').write_text('[package]\nname = "rendertree"\nversion = "0.0.1"\nedition = "2021"\n')
        (crate / 'src/lib.rs').write_text('#[test] fn cache_fixture() { assert_eq!(2 + 2, 4); }\n')
        (crate / 'examples').mkdir()
        (crate / 'examples/current.rs').write_text('fn main() {}\n')
        bins, archives, metadata, output = isolated_build('rendertree', ['rendertree'], root, source, target, ROOT)
        first, _ = inspect_artifacts(bins, r'WebCore::Page')
        assert 'test result: ok. 1 passed' in output
        times = {str(p): p.stat().st_mtime_ns for p in bins}
        bins, archives, metadata, output = isolated_build('rendertree', ['rendertree'], root, source, target, ROOT)
        second, _ = inspect_artifacts(bins, r'WebCore::Page')
        assert first == second and times == {str(p): p.stat().st_mtime_ns for p in bins}
        assert all(m.get('fresh') for m in metadata), metadata
        assert 'test result: ok. 1 passed' in output
        assert len(bins) == 2, 'current example executable was not selected'
        (crate / 'examples/current.rs').write_text(
            '#[export_name = "_ZN7WebCore4Page5probeEv"]\n'
            '#[inline(never)] pub extern "C" fn forbidden_page() -> i32 { std::hint::black_box(1) }\n'
            'fn main() { std::process::exit(forbidden_page()); }\n')
        bins, _, metadata, _ = isolated_build('rendertree', ['rendertree'], root, source, target, ROOT)
        try:
            inspect_artifacts(bins, r'WebCore::Page')
        except ValueError as error:
            assert 'forbidden symbols' in str(error)
        else:
            raise AssertionError('current non-test example executable escaped inspection')
        assert not source.exists(), 'isolated source cleanup failed'
    print('G5 isolation self-test GREEN: all artifacts, forbidden binary beyond 20, unresolved symbols, inspection errors, two consecutive Cargo audits accept unchanged cached artifacts, current non-test executables')


def main():
    if sys.argv[1:] == ['--self-test']:
        self_test()
        return 0
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        return audit(sys.argv[1])
    except (ValueError, OSError, subprocess.SubprocessError, StopIteration) as error:
        print('ERROR: ' + str(error), file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
