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
        artifacts = {str(b): sha(b) for b in bins}
    passed_tests = sum(int(n) for n in re.findall(r'test result: ok\. (\d+) passed', output))
    if p.returncode or f'ISOLATION OK ({crate})' not in output:
        problems.append('check-isolation.sh did not report ISOLATION OK')
    if re.search(r'test result: FAILED|^error', output, re.M):
        problems.append('isolated build or tests failed')
    if not passed_tests:
        problems.append('zero passing tests (an empty wrapper is not evidence)')
    if not artifacts:
        problems.append('no current test binary for this crate was produced by this run')
    deps_report = ''
    if artifacts:
        d = subprocess.run(['bash', ROOT / 'scripts/g5-list-deps.sh', '--crate', crate] + list(artifacts),
                           cwd=ROOT, text=True, capture_output=True)
        deps_report = d.stdout + d.stderr
        if d.returncode:
            problems.append('dependency listing failed')
        if re.search(r'libWebCore|libskia|libSkia', deps_report):
            problems.append('engine/raster library linked')
    head = subprocess.run(['git', '-C', ROOT, 'rev-parse', 'HEAD'], text=True, capture_output=True).stdout.strip()
    result = {'crate': crate, 'head': head, 'dependencies': deps[1:], 'passed': not problems,
              'problems': problems, 'tests_passed': passed_tests, 'artifact_sha256': artifacts,
              'check_isolation_output': output[-6000:], 'deps_report': deps_report[-6000:]}
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / f'isolation-{crate}.json').write_text(json.dumps(result, indent=2, sort_keys=True) + '\n')
    print(f"G5 isolation {crate}: {'OK' if not problems else 'FAILED: ' + '; '.join(problems)}; "
          f"{passed_tests} tests; {len(artifacts)} artifacts")
    return 0 if not problems else 1


def main():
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
