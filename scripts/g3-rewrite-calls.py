#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Rewrite member-call expressions into free-function calls from the compiler's own errors (G3 Z2, Z36).

When a member function is removed from a class, every caller fails with
    FILE:LINE:COL: error: no member named 'NAME' in 'CLASS'
and LINE:COL is the first character of NAME. For each such error this tool rewrites
    RECEIVER.NAME(ARGS)   ->   FUNCTION(RECEIVER, ARGS)
    RECEIVER->NAME(ARGS)  ->   FUNCTION(*RECEIVER, ARGS)
(the receiver is parsed backwards as a postfix expression: identifiers, ::, ., ->, balanced () [] and template argument lists),
and adds `#include "HEADER"` in sorted position when the file does not include it.

Usage: g3-rewrite-calls.py --log BUILDLOG --class 'WebCore::Position' --header PositionLayout.h \\
           --map upstream=upstream --map isCandidate=isCandidate [--dry-run]
A name that is called with no arguments gets `FUNCTION(RECEIVER)`. Errors that do not name the class are ignored, as are call sites
that are not simple calls (taking the address of the member, for instance): they are reported for manual rewriting."""
import argparse
import collections
import re
import sys

ANSI = re.compile(r'\x1b\[[0-9;]*m')


def skip_ws_back(s, i):
    while i >= 0 and s[i] in ' \t\r\n':
        i -= 1
    return i


def match_back(s, i):
    """s[i] is a closing bracket; return the index of its opener."""
    pairs = {')': '(', ']': '[', '}': '{', '>': '<'}
    close = s[i]
    open_ = pairs[close]
    depth = 0
    while i >= 0:
        c = s[i]
        if c == close:
            depth += 1
        elif c == open_:
            depth -= 1
            if depth == 0:
                return i
        i -= 1
    return -1


def receiver_start(s, i):
    """s[i] is the last character of the receiver; return the index of its first character, or -1."""
    start = i + 1
    while True:
        i = skip_ws_back(s, i)
        if i < 0:
            return -1
        c = s[i]
        if c in ')]':
            o = match_back(s, i)
            if o < 0:
                return -1
            start = o
            i = o - 1
            if c == ')':
                # a call: the callee precedes
                j = skip_ws_back(s, i)
                if j >= 0 and s[j] == '>':
                    o2 = match_back(s, j)
                    if o2 < 0:
                        return -1
                    i = o2 - 1
                    start = o2
                    j = i
                if j >= 0 and (s[j].isalnum() or s[j] == '_'):
                    pass
                else:
                    # a parenthesised expression, or a lambda call: nothing precedes
                    return start
                continue
            continue
        if c.isalnum() or c == '_':
            j = i
            while j >= 0 and (s[j].isalnum() or s[j] == '_'):
                j -= 1
            start = j + 1
            i = j
        elif c == '>' and i > 0 and s[i - 1] != '-':
            o = match_back(s, i)
            if o < 0:
                return -1
            start = o
            i = o - 1
            continue
        else:
            return -1
        # an identifier: continue the chain only if the operator directly precedes it (`a.\n b` is the end of a comment, not a chain)
        k = start - 1
        if k >= 1 and s[k - 1:k + 1] == '::':
            i = k - 2
            continue
        if k >= 1 and s[k - 1:k + 1] == '->':
            i = k - 2
            continue
        if k >= 0 and s[k] == '.' and not (k >= 1 and s[k - 1] == '.'):
            i = k - 1
            continue
        return start


def args_end(s, i):
    """s[i] is '('; return the index of the matching ')'."""
    depth = 0
    n = len(s)
    in_str = None
    while i < n:
        c = s[i]
        if in_str:
            if c == '\\':
                i += 1
            elif c == in_str:
                in_str = None
        elif c in '"\'':
            in_str = c
        elif c in '([{':
            depth += 1
        elif c in ')]}':
            depth -= 1
            if depth == 0:
                return i
        i += 1
    return -1


def add_include(text, header, also_ok=()):
    line = '#include "%s"' % header
    for h in (header,) + tuple(also_ok):
        if ('#include "%s"' % h) in text or ('#include <WebCore/%s>' % h) in text:
            return text
    lines = text.split('\n')
    idx = [i for i, l in enumerate(lines) if l.startswith('#include "') and l != '#include "config.h"']
    if not idx:
        cfg = [i for i, l in enumerate(lines) if l == '#include "config.h"']
        at = (cfg[0] + 1) if cfg else 0
        lines.insert(at, line)
        return '\n'.join(lines)
    # the first quoted-include block after the file's own header (the first include line is the own header in a .cpp)
    own = idx[0] if lines[idx[0]] != '#include "config.h"' else idx[0]
    block = [i for i in idx if i > own]
    # contiguous block following the own header (skip blank line)
    first = None
    for i in block:
        first = i
        break
    if first is None:
        lines.insert(own + 1, line)
        return '\n'.join(lines)
    j = first
    last = first
    while j < len(lines) and (lines[j].startswith('#include "') or lines[j] == ''):
        if lines[j].startswith('#include "'):
            last = j
        if lines[j] == '' and j + 1 < len(lines) and not lines[j + 1].startswith('#include "'):
            break
        j += 1
    pos = None
    for k in range(first, last + 1):
        if lines[k].startswith('#include "') and lines[k] > line:
            pos = k
            break
    lines.insert(pos if pos is not None else last + 1, line)
    return '\n'.join(lines)


_BASENAMES = {}


def resolve(f, build_dir, src_root):
    """The source file an error location names: a path relative to the build directory, or a build-tree copy of a header
    (WebCore/PrivateHeaders/WebCore/X.h), which is mapped back to the unique source header of that name."""
    import os
    if f.startswith('/'):
        return f
    p = os.path.normpath(os.path.join(build_dir, f))
    if os.path.isfile(p) and '/PrivateHeaders/' not in p and '/DerivedSources/' not in p:
        return p
    name = os.path.basename(f)
    if not _BASENAMES:
        for dirpath, dirs, files in os.walk(src_root):
            for n in files:
                if n.endswith('.h'):
                    _BASENAMES.setdefault(n, []).append(os.path.join(dirpath, n))
    cands = _BASENAMES.get(name, [])
    return cands[0] if len(cands) == 1 else None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--log', required=True)
    ap.add_argument('--group', action='append', required=True, metavar='CLASSREGEX|HEADER[,ALSO_OK...]|MEMBER=FUNCTION[,MEMBER=FUNCTION...]',
                    help='the class named in the error, the header to include (and headers that already provide it), and the member -> function map')
    ap.add_argument('--build-dir', default='build/g1')
    ap.add_argument('--src', default='webkit/Source/WebCore')
    ap.add_argument('--dry-run', action='store_true')
    ap.add_argument('--fix-range-conv', action='store_true', help='wrap the operand of a failed VisibleSelection -> VisiblePositionRange conversion in WebCore::visiblePositionRange()')
    ap.add_argument('--fix-deref', action='store_true', help='also rewrite `F(*ref)` to `F(ref.get())` where the compiler says the operand of * is a Ref or CheckedRef')
    a = ap.parse_args()
    groups = []
    for g in a.group:
        cls, headers, mapping = g.split('|')
        hs = headers.split(',')
        groups.append((re.compile(cls), hs[0], hs[1:], dict(m.split('=', 1) for m in mapping.split(','))))
    err = re.compile(r"^(?P<file>[^\s:]+):(?P<line>\d+):(?P<col>\d+): error: no member named '(?P<name>\w+)' in '(?P<cls>[^']*)'")
    hits = collections.defaultdict(set)
    for raw in open(a.log, errors='replace'):
        m = err.match(ANSI.sub('', raw))
        if not m:
            continue
        for gi, (cre, header, also, mapping) in enumerate(groups):
            if m['name'] in mapping and cre.search(m['cls']):
                hits[m['file']].add((int(m['line']), int(m['col']), gi))
    manual = []
    total = 0
    if a.fix_deref:
        deref = re.compile(r"^(?P<file>[^\s:]+):(?P<line>\d+):(?P<col>\d+): error: indirection requires pointer operand \('(?:const )?(?:Checked)?Ref<")
        dhits = collections.defaultdict(set)
        for raw in open(a.log, errors='replace'):
            m = deref.match(ANSI.sub('', raw))
            if m:
                dhits[m['file']].add((int(m['line']), int(m['col'])))
        for f, locs in dhits.items():
            path = resolve(f, a.build_dir, a.src)
            if not path:
                manual.append((f, 0, 0, 'cannot map to a source file'))
                continue
            text = open(path).read()
            starts = [0]
            for mm in re.finditer('\n', text):
                starts.append(mm.end())
            for line, col in sorted(locs, reverse=True):
                off = starts[line - 1] + col - 1
                if text[off] != '*':
                    manual.append((path, line, col, 'deref: no * at position'))
                    continue
                depth, k = 0, off + 1
                while k < len(text):
                    c = text[k]
                    if c in '([{':
                        depth += 1
                    elif c in ')]}':
                        if depth == 0:
                            break
                        depth -= 1
                    elif c == ',' and depth == 0:
                        break
                    k += 1
                operand = text[off + 1:k].strip()
                if operand.startswith('(') and operand.endswith(')') and match_back(operand, len(operand) - 1) == 0:
                    pass
                text = text[:off] + operand + '.get()' + text[k:]
                total += 1
            if not a.dry_run:
                open(path, 'w').write(text)
    if a.fix_range_conv:
        conv = re.compile(r"^(?P<file>[^\s:]+):(?P<line>\d+):(?P<col>\d+): error: no viable conversion from (?:returned value of type )?'(?:const )?VisibleSelection' to '(?:const )?VisiblePositionRange'")
        chits = collections.defaultdict(set)
        for raw in open(a.log, errors='replace'):
            m = conv.match(ANSI.sub('', raw))
            if m:
                chits[m['file']].add((int(m['line']), int(m['col'])))
        for f, locs in chits.items():
            path = resolve(f, a.build_dir, a.src)
            if not path:
                manual.append((f, 0, 0, 'cannot map to a source file'))
                continue
            text = open(path).read()
            starts = [0]
            for mm in re.finditer('\n', text):
                starts.append(mm.end())
            for line, col in sorted(locs, reverse=True):
                off = starts[line - 1] + col - 1
                depth, k = 0, off
                while k < len(text):
                    c = text[k]
                    if c in '([{':
                        depth += 1
                    elif c in ')]}':
                        if depth == 0:
                            break
                        depth -= 1
                    elif c in ',;' and depth == 0:
                        break
                    k += 1
                text = text[:off] + 'WebCore::visiblePositionRange(' + text[off:k].rstrip() + ')' + text[k:]
                total += 1
            text = add_include(text, 'VisibleSelectionLayout.h')
            if not a.dry_run:
                open(path, 'w').write(text)
    merged = collections.defaultdict(list)
    for f, locs in hits.items():
        path = resolve(f, a.build_dir, a.src)
        if not path:
            manual.append((f, 0, 0, 'cannot map to a source file'))
            continue
        merged[path].extend(locs)
    for path, locs in sorted(merged.items()):
        text = open(path).read()
        starts = [0]
        for mm in re.finditer('\n', text):
            starts.append(mm.end())
        edits = []
        used_groups = set()
        for line, col, gi in sorted(set(locs), reverse=True):
            mapping = groups[gi][3]
            off = starts[line - 1] + col - 1
            name = None
            for n in mapping:
                if text.startswith(n, off) and not (off + len(n) < len(text) and (text[off + len(n)].isalnum() or text[off + len(n)] == '_')):
                    name = n
            if not name:
                manual.append((path, line, col, 'name not at position'))
                continue
            j = skip_ws_back(text, off - 1)
            if j >= 1 and text[j - 1:j + 1] == '->':
                op, opstart = '->', j - 1
            elif j >= 0 and text[j] == '.':
                op, opstart = '.', j
            else:
                manual.append((path, line, col, 'no member-access operator before %s' % name))
                continue
            rs = receiver_start(text, opstart - 1)
            if rs < 0:
                manual.append((path, line, col, 'cannot parse the receiver'))
                continue
            k = off + len(name)
            while k < len(text) and text[k] in ' \t\r\n':
                k += 1
            if k >= len(text) or text[k] != '(':
                manual.append((path, line, col, 'not a call (%s)' % name))
                continue
            e = args_end(text, k)
            if e < 0:
                manual.append((path, line, col, 'unbalanced call'))
                continue
            recv = text[rs:opstart].rstrip()
            args = text[k + 1:e]
            if op == '->':
                recv = '*' + (recv if re.fullmatch(r'[\w:]+', recv) or re.fullmatch(r'[\w:.>\-]+', recv) else '(' + recv + ')')
            new = '%s(%s%s)' % (mapping[name], recv, (', ' + args.strip()) if args.strip() else '')
            edits.append((rs, e + 1, new, gi))
        last_start = len(text) + 1
        for s0, e0, new, gi in sorted(edits, reverse=True):
            if e0 > last_start:
                manual.append((path, text.count('\n', 0, s0) + 1, 0, 'nested call: rerun after rebuilding'))
                continue
            text = text[:s0] + new + text[e0:]
            last_start = s0
            used_groups.add(gi)
            total += 1
        for gi in sorted(used_groups):
            text = add_include(text, groups[gi][1], tuple(groups[gi][2]))
        if used_groups and not a.dry_run:
            open(path, 'w').write(text)
    print('rewrote %d call(s) in %d file(s)' % (total, len(merged)))
    for f, line, col, why in manual:
        print('MANUAL %s:%d:%d %s' % (f, line, col, why))


main()
