#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Read-only G4 R coverage audit against the live build and header lists."""
import argparse
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CORE = ROOT / 'webkit/Source/WebCore'


def manifest(name):
    entries = [s.split('#', 1)[0].strip() for s in (ROOT / 'docs/cut' / name).read_text().splitlines()]
    entries = [s for s in entries if s]
    if not entries or len(entries) != len(set(entries)):
        raise ValueError(f'{name}: empty or duplicate entries')
    return set(entries)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', default=os.environ.get('BUILD_DIR', 'build/g1'))
    args = parser.parse_args()
    source_entries = {s.split()[0] for s in (CORE / 'Sources.txt').read_text().splitlines() if s and not s.startswith('//')}
    header_entries = {s.strip() for s in (CORE / 'Headers.cmake').read_text().splitlines() if s.strip().startswith('style/') and s.strip().endswith('.h')}
    lower = manifest('G4-cssstyle-sources.txt')
    upper = manifest('G4-compose-sources.txt')
    generated = manifest('G4-cssstyle-generated.txt')
    failures = []
    expected_lower = {s for s in source_entries if s.startswith('style/')} | header_entries
    missing = expected_lower - lower
    if missing:
        failures.append('missing lower inputs: ' + ', '.join(sorted(missing)))
    expected_upper = {p.relative_to(CORE).as_posix() for p in (CORE / 'stylecompose').iterdir() if p.suffix in {'.cpp', '.h'}}
    if upper != expected_upper:
        failures.append(f'compose manifest differs: missing {sorted(expected_upper-upper)}, obsolete {sorted(upper-expected_upper)}')
    if lower & upper:
        failures.append('duplicated lower/compose ownership: ' + ', '.join(sorted(lower & upper)))
    for path in sorted(lower | upper):
        if not (CORE / path).is_file():
            failures.append('missing input: ' + path)
        if path.endswith('.cpp') and path not in source_entries:
            failures.append('unbuilt translation unit: ' + path)
    expected_generated = {s for s in source_entries if '/' not in s and s.endswith('.cpp') and (s.startswith('Style') or s == 'UserAgentStyleSheetsData.cpp')}
    if generated != expected_generated:
        failures.append('generated manifest differs from the active build list')
    for path in sorted(generated):
        if not (ROOT / args.build / 'WebCore/DerivedSources' / path).is_file():
            failures.append('missing generated input: ' + path)
    if manifest('G7-stylecompose-sources.txt') != upper:
        failures.append('G7 compose handoff differs')
    for failure in failures:
        print('ERROR:', failure)
    print(f'G4 manifests: {len(expected_lower)} required lower inputs covered by {len(lower)} entries; '
          f'{len(upper)} compose inputs; {len(generated)} generated translation units; {len(failures)} problems')
    return bool(failures)


if __name__ == '__main__':
    raise SystemExit(main())
