#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""G5 native-crate isolation audit (rendertree, boxlayout).

Wraps scripts/check-isolation.sh, which uses fixed /tmp paths and scans a
bounded set of cached binaries. This audit serializes it with a machine-wide
lock, accepts only test binaries produced by this run for the requested crate,
requires a nonzero passing test count, and records the artifacts' hashes so
g5-gate.sh rejects a stale or unrelated binary. It also checks the one-way
boxlayout -> rendertree dependency and that no build script reaches the
webkit tree, an engine build directory, libWebCore or a raster backend.

Usage: scripts/g5-audit-isolation.py {rendertree|boxlayout}
Writes build/closure/g5/isolation-<crate>.json. Exit 0 pass, 1 fail, 2 error.
"""
import fcntl
import hashlib
import json
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DOC = ROOT / 'docs/cut/g5'
OUT = ROOT / 'build/closure/g5'
TARGET = Path('/tmp/margen-isolation-target')
LOCK = Path('/tmp/margen-isolation.lock')
CRATES = {'rendertree', 'boxlayout'}
COMPOSE = r'WebCore::(Style::(TreeResolver|Resolver|Builder|BuilderState)|RenderTreeUpdater|StyleImageRenderer)'
LAYOUT = r'WebCore::(Layout|LayoutIntegration|InlineDisplay)::'
UPPER_BUILD = re.compile(r'webkit/|build/g1|libWebCore|WebCore\.a|rustc-link-lib=[^\n]*(skia|Skia|WebCore)')


def ere(python_rx):
    # check-isolation.sh greps with ERE: drop non-capturing group markers.
    return python_rx.replace('(?:', '(')


def path_deps(crate):
    text = (ROOT / 'crates' / crate / 'Cargo.toml').read_text()
    return sorted(set(re.findall(r'path\s*=\s*"\.\./([^"]+)"', text)))


def closure(crate):
    seen, stack = [], [crate]
    while stack:
        c = stack.pop()
        if c in seen:
            continue
        if not (ROOT / 'crates' / c / 'Cargo.toml').is_file():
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


def audit(crate):
    if crate not in CRATES:
        raise ValueError('not a G5 crate: ' + crate)
    deps = closure(crate)
    problems = []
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
        start = time.time()
        p = subprocess.run(['bash', ROOT / 'scripts/check-isolation.sh', crate, rx] + deps[1:],
                           cwd=ROOT, text=True, capture_output=True)
        output = p.stdout + p.stderr
        prefix = crate.replace('-', '_') + '-'
        bins = sorted(b for b in TARGET.glob('release/deps/*') if b.name.startswith(prefix)
                      and b.is_file() and b.stat().st_mode & 0o100 and b.stat().st_mtime >= start - 1
                      and not b.suffix)
        try:
            artifacts, inspections = inspect_artifacts(bins, rx)
        except ValueError as error:
            artifacts, inspections = {}, {}
            problems.append(str(error))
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
    if p.returncode or f'ISOLATION OK ({crate})' not in output:
        problems.append('check-isolation.sh did not report ISOLATION OK')
    if re.search(r'test result: FAILED|^error', output, re.M):
        problems.append('isolated build or tests failed')
    if not passed_tests:
        problems.append('zero passing tests (an empty wrapper is not evidence)')
    if not artifacts:
        problems.append('no current test binary for this crate was produced by this run')
    head = subprocess.run(['git', '-C', ROOT, 'rev-parse', 'HEAD'], text=True, capture_output=True).stdout.strip()
    result = {'crate': crate, 'head': head, 'dependencies': deps[1:], 'passed': not problems,
              'problems': problems, 'tests_passed': passed_tests, 'artifact_sha256': artifacts,
              'inspections': inspections, 'check_isolation_output': output[-6000:], 'deps_report': deps_report[-6000:]}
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
            subprocess.run(['clang++-20', cpp, '-o', binary], check=True, capture_output=True)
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
    print('G5 isolation self-test GREEN: all artifacts, forbidden binary beyond 20, unresolved symbols, inspection errors')


def main():
    if sys.argv[1:] == ['--self-test']:
        self_test()
        return 0
    if len(sys.argv) != 2:
        print(__doc__, file=sys.stderr)
        return 2
    try:
        return audit(sys.argv[1])
    except (ValueError, OSError) as error:
        print('ERROR: ' + str(error), file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
