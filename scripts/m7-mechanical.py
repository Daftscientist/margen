#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""M7 mechanical pass over the files that stay in WebCore (see docs/M7-PLAN.md).

Applies the edits that need no judgement, so that the compiler's errors afterwards are the real ones:
  1. ScriptWrappable is no longer a base class (the wrapper pointer belongs to the JS binding layer).
  2. Include lines are removed when they name a header that exists only in a dropped directory, a generated
     JS binding header (JSFoo.h), a JavaScriptCore header, or one of the binding-layer headers listed in
     DEAD_HEADERS.
Every removed include is appended to build/logs/m7-removed-includes.txt (file, include) so a header that turns
out to be needed can be restored (or moved to a kept directory) by looking it up there.
Usage: scripts/m7-mechanical.py [--dry-run]
"""
import importlib.util
import os
import re
import sys
from collections import defaultdict

ROOT = 'webkit/Source/WebCore'
spec = importlib.util.spec_from_file_location('strip_lists', 'scripts/strip-lists.py')
strip = importlib.util.module_from_spec(spec)
spec.loader.exec_module(strip)

INCLUDE_LINE = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]\s*(//.*)?$')

# Binding-layer headers that live in dropped directories already (listed for clarity; the scan below also
# finds them) or are generated.
DEAD_HEADERS = {
    'ScriptWrappable.h', 'ScriptWrappableInlines.h', 'WebCoreOpaqueRoot.h', 'JSValueInWrappedObject.h',
    'DOMWrapperWorld.h', 'CommonVM.h',
}


def is_dead_include(path, by_name):
    name = os.path.basename(path)
    if path.startswith('JavaScriptCore/'):
        return True
    if re.match(r'^JS[A-Z][A-Za-z0-9_]*\.h$', name) and name not in by_name:
        return True            # generated JS binding header
    if name in DEAD_HEADERS:
        return True
    paths = by_name.get(name)
    if paths and all(strip.dropped(p) for p in paths):
        return True
    return False


def main():
    dry = '--dry-run' in sys.argv
    by_name = defaultdict(list)
    files = []
    for base, dirs, names in os.walk(ROOT):
        rel_base = os.path.relpath(base, ROOT)
        if rel_base.startswith(('PAL', 'Resources', 'Scripts', 'SaferCPPExpectations')):
            continue
        for f in names:
            rel = os.path.normpath(os.path.join(rel_base, f))
            by_name[f].append(rel)
            if f.endswith(('.h', '.cpp', '.mm', '.inl')) and not strip.dropped(rel):
                files.append(rel)

    log = []
    changed_files = 0
    wrappable_edits = 0
    for rel in files:
        path = os.path.join(ROOT, rel)
        try:
            text = open(path, errors='surrogateescape').read()
        except OSError:
            continue
        original = text
        out = []
        for line in text.split('\n'):
            m = INCLUDE_LINE.match(line)
            if m and is_dead_include(m.group(2), by_name):
                log.append('%s: %s' % (rel, m.group(2)))
                continue
            out.append(line)
        text = '\n'.join(out)
        # ScriptWrappable as a base class.
        new = re.sub(r' : public ScriptWrappable, ', ' : ', text)
        new = re.sub(r', public ScriptWrappable\b', '', new)
        new = re.sub(r' : public ScriptWrappable \{', ' {', new)
        new = re.sub(r' : ScriptWrappable, ', ' : ', new)
        if new != text:
            wrappable_edits += 1
        text = new
        if text != original:
            changed_files += 1
            if not dry:
                open(path, 'w', errors='surrogateescape').write(text)

    if not dry:
        os.makedirs('build/logs', exist_ok=True)
        with open('build/logs/m7-removed-includes.txt', 'a') as f:
            f.write('\n'.join(log) + '\n')
    print('files changed: %d, includes removed: %d, ScriptWrappable base edits: %d%s' % (changed_files, len(log), wrappable_edits, ' (dry run)' if dry else ''))


if __name__ == '__main__':
    main()
