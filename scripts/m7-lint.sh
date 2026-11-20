#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
# M7 progress meter: counts banned JS-layer tokens in the WebCore files that stay (docs/M7-SPEC.md).
# Usage: scripts/m7-lint.sh [dir-prefix]    (e.g. dom, page, html; default: everything)
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
python3 -I - "${1:-}" <<'PYEOF'
import importlib.util, os, re, sys
from collections import defaultdict
only = sys.argv[1]
spec = importlib.util.spec_from_file_location('s', 'scripts/strip-lists.py')
s = importlib.util.module_from_spec(spec); spec.loader.exec_module(s)
BANNED = re.compile(r'JSC::|JavaScriptCore|ScriptWrappable|WebCoreOpaqueRoot|DOMWrapperWorld|WindowProxy|ScriptController|CommonVM|SerializedScriptValue|JSValueInWrappedObject|InspectorInstrumentation|DOMPromise|\btoJS\b|JSEventListener|\bJS[A-Z][a-z][A-Za-z]+|ConsoleClient|visitAdditionalChildren|\bopaqueRoot\b|isReachableFromOpaqueRoot|\bWorker[A-Z]\w*|ServiceWorker\w*|SharedWorker\w*|\bIDB[A-Z]\w*')
root = 'webkit/Source/WebCore'
by_dir = defaultdict(lambda: [0, 0]); total = [0, 0]
for base, dirs, files in os.walk(root):
    rel_base = os.path.relpath(base, root)
    if rel_base.startswith(('PAL', 'Resources', 'Scripts', 'SaferCPPExpectations')):
        continue
    for f in files:
        if not f.endswith(('.h', '.cpp', '.mm', '.inl')):
            continue
        rel = os.path.normpath(os.path.join(rel_base, f))
        if s.dropped(rel) or (only and not rel.startswith(only)):
            continue
        try:
            n = len(BANNED.findall(open(os.path.join(root, rel), errors='replace').read()))
        except OSError:
            continue
        if n:
            top = '/'.join(rel.split('/')[:2]) if rel.count('/') > 1 else rel.split('/')[0]
            by_dir[top][0] += 1; by_dir[top][1] += n
            total[0] += 1; total[1] += n
for k, v in sorted(by_dir.items(), key=lambda kv: -kv[1][1])[:40]:
    print('%-36s %4d files %5d hits' % (k, v[0], v[1]))
print('TOTAL %d files, %d hits' % tuple(total))
PYEOF
