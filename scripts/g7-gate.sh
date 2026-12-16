#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# G7 gate (docs/cut/G7-design.md section 5): link (5.1), include (5.2) and partition (5.4) on the build in
# BUILD_DIR (default build/cut), which must hold the engine archives and the Margen tool objects. The parity
# check (5.5) was planned as a separate script, scripts/g7-parity.sh, which was never written.
# Usage: scripts/g7-gate.sh [--report-only]
# Writes build/closure/g7/ (per-component reports) and build/closure/g7/g7-counts.json. Missing inputs fail
# even in report mode; --report-only only stops red measurements from failing.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
REPORT=0
case "${1:-}" in
  --report-only) REPORT=1 ;;
  "") ;;
  *) echo "usage: $0 [--report-only]" >&2; exit 2 ;;
esac
BUILD="${BUILD_DIR:-build/cut}"
export BUILD_DIR="$BUILD"
OUT=build/closure/g7
mkdir -p "$OUT"
rm -f "$OUT/g7-counts.json" "$OUT/g7-link.json" "$OUT/g7-includes.json" "$OUT/g7-partition.json"

# 5.1 link (own and transitive seams per component, facade inventory and GPU set)
python3 scripts/g7-closure.py --build "$BUILD" --out "$OUT" | tee "$OUT/link.txt"
# 5.2 include (per TU over the manifests); 5.4 partition. Both always run in report mode, so a red link
# measurement still shows the other two.
python3 scripts/g7-includes.py --report-only > "$OUT/includes.txt"
grep '^G7 includes' "$OUT/includes.txt"
python3 scripts/g7-partition.py --report-only --discover-archives | tee "$OUT/partition.txt"

python3 - "$REPORT" "$BUILD" <<'CHECK'
import json, subprocess, sys
from pathlib import Path
report, build = sys.argv[1] == '1', sys.argv[2]
out = Path('build/closure/g7')
link = json.loads((out / 'g7-link.json').read_text())
inc = json.loads((out / 'g7-includes.json').read_text())
part = json.loads((out / 'g7-partition.json').read_text())
components = link['components']
counts = {
    'head': link['head'], 'build': link['build'],
    'link': {name: {mode: {k: r[k] for k in ('roots', 'plain_mb', 'seams', 'capped', 'after_cuts_mb')}
                    for mode, r in modes.items()} for name, modes in components.items()},
    'includes': {c: {k: s[k] for k in ('files', 'violating_files', 'violations')} for c, s in inc['components'].items()},
    'partition': {'crate_duplicates': len(part['a']['duplicates']),
                  'duplicate_symbols': part['b']['duplicate_symbols'],
                  'archive_evidence_complete': part['b']['complete'],
                  'missing_native_owners': part['b']['missing_native_owners'],
                  'linked_tus': part['c']['linked_tus'], 'unmapped': part['c']['unmapped'],
                  'multiple_owners': len(part['c']['multiple_owners'])},
}
# The facade's GPU set must be empty only in a build without the gpu feature (the core profile).
cache = Path(build) / 'CMakeCache.txt'
core = cache.is_file() and any(l.startswith('MARGEN_PROFILE_CORE:') and l.rstrip().endswith(('=ON', '=1', '=TRUE'))
                               for l in cache.read_text().splitlines())
counts['facade_gpu_must_be_zero'] = core
(out / 'g7-counts.json').write_text(json.dumps(counts, indent=2) + '\n')
red = []
for name in ('pagerun', 'axtree', 'docshot', 'paintcompose'):
    for mode in ('own', 'transitive'):
        if components[name][mode]['seams']:
            red.append(f'{name} {mode} seams {components[name][mode]["seams"]}')
if core and components['facade']['gpu']['seams']:
    red.append(f'facade GPU seams {components["facade"]["gpu"]["seams"]}')
if inc['violations']:
    red.append(f'include violations {inc["violations"]} in {inc["violating_files"]} files')
p = counts['partition']
if not p['archive_evidence_complete']:
    red.append('partition: native archive evidence unavailable for ' + ', '.join(p['missing_native_owners']))
if p['crate_duplicates'] or p['duplicate_symbols'] or p['unmapped'] or p['multiple_owners']:
    red.append(f'partition: {p["crate_duplicates"]} duplicate crate TUs, {p["duplicate_symbols"]} duplicate symbols, '
               f'{p["unmapped"]} unmapped and {p["multiple_owners"]} multiply owned linked TUs')
print('G7 gate: ' + ('RED (' + '; '.join(red) + ')' if red else 'GREEN'))
if red and not report:
    sys.exit(1)
CHECK
