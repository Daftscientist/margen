# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Small text-editing helpers for the M7 strip scripts (scripts/m7/*.py). Every helper asserts that it changed
something, so a script that no longer matches the tree fails loudly instead of silently doing nothing."""
import re

ROOT = 'webkit/Source/WebCore/'


class File:
    def __init__(self, rel):
        self.path = ROOT + rel
        self.text = open(self.path, errors='surrogateescape').read()
        self.rel = rel

    def save(self):
        open(self.path, 'w', errors='surrogateescape').write(self.text)

    def replace(self, old, new, count=1, optional=False):
        n = self.text.count(old)
        if n == 0:
            if optional:
                return self
            raise SystemExit('%s: text not found: %r' % (self.rel, old[:80]))
        self.text = self.text.replace(old, new) if count == 0 else self.text.replace(old, new, count)
        return self

    def sub(self, pattern, repl, flags=re.M, optional=False):
        new, n = re.subn(pattern, repl, self.text, flags=flags)
        if n == 0 and not optional:
            raise SystemExit('%s: pattern not found: %r' % (self.rel, pattern[:80]))
        self.text = new
        return self

    def remove_lines(self, pattern, optional=False):
        """Remove every line matching the regex (whole line)."""
        lines = self.text.split('\n')
        keep = [l for l in lines if not re.search(pattern, l)]
        if len(keep) == len(lines) and not optional:
            raise SystemExit('%s: no line matches %r' % (self.rel, pattern[:80]))
        self.text = '\n'.join(keep)
        return self

    def remove_block(self, start_pattern, optional=False, with_template=True):
        """Remove a function/struct definition: from the first line matching start_pattern (and a preceding
        'template<...>' line) through the matching closing brace and one trailing blank line."""
        lines = self.text.split('\n')
        for i, line in enumerate(lines):
            if re.search(start_pattern, line):
                break
        else:
            if optional:
                return self
            raise SystemExit('%s: block not found: %r' % (self.rel, start_pattern[:80]))
        start = i
        if with_template and start > 0 and lines[start - 1].strip().startswith('template<'):
            start -= 1
        depth = 0
        seen = False
        j = i
        while j < len(lines):
            for ch in lines[j]:
                if ch == '{':
                    depth += 1
                    seen = True
                elif ch == '}':
                    depth -= 1
            if seen and depth == 0:
                break
            if not seen and lines[j].rstrip().endswith(';'):
                break   # a declaration without body
            j += 1
        end = j + 1
        if end < len(lines) and lines[end].strip() == '':
            end += 1
        del lines[start:end]
        self.text = '\n'.join(lines)
        return self
