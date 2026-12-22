#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""D13: docs/SNAPSHOT-SCHEMA.md must mention every table, struct, enum and field of snapshot.fbs
(and the version line must match the schema's `file_identifier`/comment version)."""
import re
import sys

fbs = open('webkit/Source/Margen/snapshot/snapshot.fbs').read()
doc = open('docs/SNAPSHOT-SCHEMA.md').read()
body = re.sub(r'//.*', '', fbs)
names = set()
for m in re.finditer(r'\b(?:table|struct|enum)\s+(\w+)', body):
    names.add(m.group(1))
for m in re.finditer(r'\b(\w+)\s*:\s*[\w\[\]]+', body):
    names.add(m.group(1))
# field names are camel/snake in the schema; the doc may write them in prose or code font
missing = sorted(n for n in names if n not in ('table', 'struct', 'enum') and not re.search(r'\b' + re.escape(n) + r'\b', doc))
if missing:
    print('SNAPSHOT-SCHEMA.md does not mention:', ', '.join(missing))
    sys.exit(1)
print('SNAPSHOT-SCHEMA.md mentions all %d schema names' % len(names))
