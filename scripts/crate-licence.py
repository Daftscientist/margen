#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
"""Which licence does each file carry, and so which licence does each crate carry?

Margen is licensed file by file (docs/LICENSING.md). This tool is the one place that knows how, and it keeps four things in step:

  REUSE.toml          the licence of every file that has no SPDX tag of its own, in the REUSE format that `reuse lint` reads
  docs/licences.tsv   the licence of every file that is not under the project's own licence (WebKit-derived and third-party files)
  crates' Cargo.toml  each crate's `license` field: the SPDX expression computed from the crate's files
  docs/LICENSING.md   the table of crates between the markers `crate-table`

How a file's licence is decided, first match wins:
  1. A licence text (LICENSE*, COPYING*, ...) is not licensed code: it is left out.
  2. An `SPDX-License-Identifier:` tag in the file is the answer (REUSE reads it, so this tool does too).
  3. In engine code (webkit/ and crates/*/native/), the licence notice in the file's header comment: LGPL, BSD, MIT, Apache, MPL, with
     the version and the "or any later version" clause read from the text. This is what WebKit's own files carry.
  4. The path rules in PATH_RULES below: the licence of the directory the file is in, for files that carry no notice.
A file under none of the special rules is Margen's own code: MIT OR Apache-2.0.

Header-detected licences are written to REUSE.toml as one entry per file *name* (`**/Name.h`), not per path, so moving a file between
webkit/ and a crate does not make REUSE.toml stale. Only a new file with a notice REUSE.toml has not seen does: run --write.

Usage: crate-licence.py                 check that REUSE.toml, docs/licences.tsv, the Cargo.toml files and docs/LICENSING.md are current
       crate-licence.py --write         rewrite them
       crate-licence.py --crate NAME    print one crate's expression and what its files are made of
       crate-licence.py --selftest      run the tool's own tests on small fixtures
       crate-licence.py --root DIR      work on the checkout at DIR (default: this repository)

The licence of a file whose notice this tool misreads is fixed by adding an SPDX tag to the file (the tag wins) or a rule below.
Nothing here is legal advice; docs/LICENSING.md says what a lawyer still has to review.
"""
import argparse
import collections
import fnmatch
import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

OWN = 'MIT OR Apache-2.0'
OWN_COPYRIGHT = '2026 Margen contributors'
LGPL = 'LGPL-2.1-or-later'
HEAD_BYTES = 12000          # how much of a file's start is searched for a licence notice
REUSE_TOML = 'REUSE.toml'
TSV = 'docs/licences.tsv'
LICENSING_MD = 'docs/LICENSING.md'
TABLE_BEGIN = '<!-- crate-table:begin (written by scripts/crate-licence.py --write) -->'
TABLE_END = '<!-- crate-table:end -->'
TOML_BEGIN = '# ---- written by scripts/crate-licence.py --write: do not edit below this line ----'

# Where the engine code lives: WebKit's own tree, and the crates' copies of the files they own (docs/ARCHITECTURE.md).
ENGINE_GLOBS = ['webkit/**', 'crates/**/native/**']

# ---------------------------------------------------------------------------------------------------------------------------------
# Path rules. Each says: files matching these globs, when they carry no tag and no notice, have this licence and this copyright holder.
# Later rules win over earlier ones, exactly as annotations do in REUSE.toml, which is where they are written out (in this order).
# `origin` says where the files come from, for the map and the documentation: own | webkit | third-party | generated.
# ---------------------------------------------------------------------------------------------------------------------------------
WEBKIT_HOLDER = 'The WebKit project authors'
Rule = collections.namedtuple('Rule', 'globs expr holder origin why')
PATH_RULES = [
    Rule(['**'], OWN, OWN_COPYRIGHT, 'own', 'Margen\'s own work: Rust, scripts, documents, tests, build tooling'),
    # Engine code with no notice of its own takes the licence WebKit gives the directory it came from (WebCore's LICENSE-LGPL-2.1).
    Rule(ENGINE_GLOBS, LGPL, WEBKIT_HOLDER, 'webkit', 'WebKit code with no notice of its own: the licence of its directory'),
    # Records the crates keep about their native/ files, and the code the project wrote for the engine's embedding layer.
    Rule(['crates/**/native/sources.txt', 'crates/**/native/forwarding.tsv', 'crates/**/native/PROVENANCE.tsv'],
         OWN, OWN_COPYRIGHT, 'own', 'a crate\'s records about its native files'),
    Rule(['webkit/Source/Margen/**', 'crates/**/native/Source/Margen/**'],
         OWN, OWN_COPYRIGHT, 'own', 'the embedding layer and engine tests the project wrote'),
    # Files an engine build or a Margen generator writes from WebKit's inputs take the licence of those inputs.
    Rule(['crates/**/native/generated/**'], LGPL, WEBKIT_HOLDER, 'generated', 'generated by the engine build from WebKit inputs'),
    Rule(['crates/internal/margen-bindgen/generated/**', 'crates/internal/margen-bindgen/tests/snapshots/**',
          'crates/internal/margen-docgen/generated/**'],
         LGPL, OWN_COPYRIGHT, 'generated', 'generated from the WebIDL files, so under their licences'),
    # WebKit's generated API documentation (gi-docgen output). The files carry the tag `BSD, LGPL-2.1`, which is not an SPDX expression.
    Rule(['webkit/Documentation/**'], 'LGPL-2.1-or-later AND BSD-2-Clause', 'The WebKit GTK and WPE teams', 'webkit',
         'WebKit GTK API documentation (generated)'),
    Rule(['webkit/Documentation/**/*.woff', 'webkit/Documentation/**/*.woff2'], 'OFL-1.1', 'Red Hat, Inc.; Adobe', 'third-party',
         'fonts of the documentation theme'),
    # Third-party code that keeps its own licence.
    Rule(['crates/**/native/Source/ThirdParty/skia/**'], 'BSD-3-Clause', 'The Skia Authors', 'third-party', 'Skia'),
    Rule(['webkit/Source/bmalloc/mimalloc/**'], 'MIT', 'Microsoft Corporation, Daan Leijen', 'third-party', 'mimalloc'),
    Rule(['webkit/Source/WTF/icu/**', 'crates/**/native/Source/WTF/icu/**'], 'Unicode-DFS-2016', 'Unicode, Inc. and others',
         'third-party', 'ICU headers'),
    Rule(['webkit/Source/ThirdParty/xdgmime/**'], 'LGPL-2.0-or-later', 'The xdgmime authors', 'third-party', 'xdgmime'),
    Rule(['webkit/Source/ThirdParty/unifdef/**'], 'BSD-2-Clause', 'Tony Finch', 'third-party', 'unifdef'),
    Rule(['webkit/Source/WTF/wtf/dtoa/**'], 'BSD-3-Clause', 'Google Inc.', 'third-party', 'double-conversion'),
    # Fonts and data that came from elsewhere and sit in the project's own areas.
    Rule(['**/Ahem.ttf*', '**/ahem.ttc*'], 'CC0-1.0', 'Todd Fahrner, Myles C. Maxfield', 'third-party',
         'the Ahem test font, which is in the public domain (and what FreeType prints for it)'),
    Rule(['**/Inter*.ttf*', '**/Poppins*.ttf', '**/Noto*.ttf', '**/Noto*.otf*', '**/Rochester.otf*'],
         'OFL-1.1', 'The font\'s authors (see the OFL.txt next to it)', 'third-party', 'fonts under the SIL Open Font License'),
    Rule(['docs/assets/readme/source/font.css'], 'OFL-1.1', 'The font\'s authors (see the OFL.txt next to it)', 'third-party',
         'Instrument Sans, embedded in a style sheet'),
    Rule(['docs/assets/readme/source/logos/**'], 'CC0-1.0', 'Gil Barbara (github.com/gilbarbara/logos)', 'third-party',
         'logos of the languages'),
    Rule(['**/variabletest_*.ttf*'], 'BSD-3-Clause', 'The Chromium Authors', 'third-party', 'variable-font test fonts from Chromium'),
    # The test data of the webleaf crate, each kind with the licence its PROVENANCE.md names.
    Rule(['crates/support/webleaf/tests/data/wpt/**'], 'BSD-3-Clause', 'web-platform-tests contributors', 'third-party',
         'test data copied from web-platform-tests'),
    Rule(['crates/rendertree/native/Source/Margen/render-tree-dumps/**'], LGPL, WEBKIT_HOLDER, 'webkit', 'WebKit LayoutTests pages and their expected render tree dumps'),
    Rule(['crates/support/webleaf/tests/data/whatwg/**'], 'CC-BY-4.0', 'WHATWG', 'third-party', 'tables from the WHATWG Encoding Standard'),
    Rule(['crates/support/webleaf/tests/data/unicode/**'], 'Unicode-3.0', 'Unicode, Inc.', 'third-party', 'Unicode conformance files'),
]

# Names that are licence texts or notices, not licensed code (REUSE ignores the same ones).
LICENCE_TEXT = re.compile(r'(?i)^(?:LICEN[CS]E|COPYING|NOTICE|UNLICENSE|OFL)(?:[-._].*)?$|^LICENSE-[A-Za-z0-9.+-]+\.txt$')


# ---------------------------------------------------------------------------------------------------------------------------------
# Globs: the REUSE.toml dialect. `*` is anything but `/`, `**` is anything, `**/` may match no directory, `\x` is a literal x.
# ---------------------------------------------------------------------------------------------------------------------------------
def glob_regex(glob):
    out, i = [], 0
    while i < len(glob):
        c = glob[i]
        if c == '\\' and i + 1 < len(glob):
            out.append(re.escape(glob[i + 1]))
            i += 2
        elif glob.startswith('**/', i):
            out.append('(?:.*/)?')
            i += 3
        elif glob.startswith('**', i):
            out.append('.*')
            i += 2
        elif c == '*':
            out.append('[^/]*')
            i += 1
        else:
            out.append(re.escape(c))
            i += 1
    return re.compile(''.join(out) + r'\Z', re.DOTALL)


def glob_escape(name):
    return re.sub(r'([*\\\[\]?])', r'\\\1', name)


class Annotations:
    """An ordered list of REUSE.toml annotations and the licence they give a path: the last matching annotation wins."""

    def __init__(self):
        self.items = []           # (compiled globs, literal basenames, expr, holder, precedence)

    def add(self, globs, expr, holder, precedence='closest'):
        literal = {}
        regexes = []
        for g in globs:
            m = re.fullmatch(r'\*\*/((?:[^*?\[\]\\/]|\\[*?\[\]\\])+)', g)
            if m:
                literal[re.sub(r'\\(.)', r'\1', m.group(1))] = True
            else:
                regexes.append(glob_regex(g))
        self.items.append((regexes, literal, expr, holder, precedence))

    def lookup(self, path):
        """(expr, holder, precedence) of the last annotation matching path, or None."""
        base = path.rsplit('/', 1)[-1]
        for regexes, literal, expr, holder, precedence in reversed(self.items):
            if base in literal or any(r.match(path) for r in regexes):
                return expr, holder, precedence
        return None


# ---------------------------------------------------------------------------------------------------------------------------------
# SPDX expressions.
# ---------------------------------------------------------------------------------------------------------------------------------
_TOKEN = re.compile(r'\s*(\(|\)|[A-Za-z0-9.+:-]+)')
COPYLEFT = re.compile(r'^(?:A?L?GPL|MPL|EPL|CDDL|EUPL|OSL|CC-BY-SA|SSPL)')


def parse_expression(text):
    """Parse an SPDX expression into nested tuples ('and'|'or', [children]) and atoms (strings). Raises ValueError if invalid."""
    tokens, pos = [], 0
    text = text.strip()
    while pos < len(text):
        m = _TOKEN.match(text, pos)
        if not m:
            raise ValueError('bad character in %r' % text)
        tokens.append(m.group(1))
        pos = m.end()
    if not tokens:
        raise ValueError('empty expression')
    idx = 0

    def peek():
        return tokens[idx] if idx < len(tokens) else None

    def take():
        nonlocal idx
        idx += 1
        return tokens[idx - 1]

    def atom():
        tok = take()
        if tok == '(':
            node = expr_or()
            if peek() != ')':
                raise ValueError('unclosed ( in %r' % text)
            take()
            return node
        if tok in ('AND', 'OR', 'WITH', ')'):
            raise ValueError('unexpected %s in %r' % (tok, text))
        if peek() == 'WITH':
            take()
            exc = take()
            return '%s WITH %s' % (tok, exc)
        return tok

    def expr_and():
        parts = [atom()]
        while peek() == 'AND':
            take()
            parts.append(atom())
        return parts[0] if len(parts) == 1 else ('and', parts)

    def expr_or():
        parts = [expr_and()]
        while peek() == 'OR':
            take()
            parts.append(expr_and())
        return parts[0] if len(parts) == 1 else ('or', parts)

    node = expr_or()
    if idx != len(tokens):
        raise ValueError('trailing %r in %r' % (tokens[idx], text))
    return node


def render(node, parent=None):
    if isinstance(node, str):
        return node
    op, kids = node
    inner = (' %s ' % op.upper()).join(render(k, op) for k in kids)
    return '(%s)' % inner if parent and parent != op else inner


def conjuncts(node):
    """The terms an expression requires together: atoms and OR-groups (as tuples of rendered alternatives, in the order written)."""
    if isinstance(node, str):
        return [node]
    op, kids = node
    if op == 'and':
        return [c for k in kids for c in conjuncts(k)]
    return [tuple(render(k, 'or') for k in kids)]


def term_text(term):
    return term if isinstance(term, str) else '(%s)' % ' OR '.join(term)


def is_copyleft_atom(atom):
    return bool(COPYLEFT.match(atom.split(' WITH ')[0]))


def term_rank(term):
    """0: obliges the user to keep the code open (every choice is copyleft); 2: Margen's own choice; 1: the permissive rest."""
    if isinstance(term, str):
        return 0 if is_copyleft_atom(term) else 1
    if term_text(term) == '(%s)' % OWN:
        return 2
    return 0 if all(is_copyleft_atom(t) for t in term) else 1


def combine(expressions):
    """The expression that holds when all of `expressions` hold: their terms joined by AND, each once, in a fixed order."""
    terms = []
    for e in expressions:
        for t in conjuncts(parse_expression(e)):
            if t not in terms:
                terms.append(t)
    # A choice that includes a term already required adds nothing: (A OR B) AND A is A.
    atoms = {t for t in terms if isinstance(t, str)}
    terms = [t for t in terms if isinstance(t, str) or not (atoms & set(t))]
    terms.sort(key=lambda t: (term_rank(t), term_text(t)))
    if len(terms) == 1:
        return ' OR '.join(terms[0]) if isinstance(terms[0], tuple) else terms[0]
    return ' AND '.join(term_text(t) for t in terms)


def kind_of(expr):
    """own | copyleft | permissive: what a user of the file must do. A file offered under a permissive choice is permissive."""
    if expr == OWN:
        return 'own'
    return 'copyleft' if any(term_rank(t) == 0 for t in conjuncts(parse_expression(expr))) else 'permissive'


# ---------------------------------------------------------------------------------------------------------------------------------
# Reading a file's own licence statement.
# ---------------------------------------------------------------------------------------------------------------------------------
_IGNORED = re.compile(rb'REUSE-IgnoreStart.*?REUSE-IgnoreEnd', re.DOTALL)
_TAG = re.compile(rb'SPDX-License-Identifier:[ \t]*([^\r\n]*)')
_TAG_END = re.compile(r'\s*(?:\*/|-->|"\s*/*>|\'\s*/*>|\]\s*::|"\s*\))\s*$')


def read_tags(data):
    """The SPDX expressions written in the file, as REUSE reads them, and whether any of them is not a valid expression."""
    found, bad = [], False
    data = _IGNORED.sub(b'', data)
    for m in _TAG.finditer(data):
        value = _TAG_END.sub('', m.group(1).decode('utf-8', 'replace')).strip()
        try:
            parse_expression(value)
            found.append(value)
        except ValueError:
            bad = True
    return found, bad


def _norm(text):
    text = re.sub(r'(?m)^[ \t]*(?:\*+|//+|#+|;+|--|dnl)?[ \t]*', '', text)
    return re.sub(r'\s+', ' ', text).lower()


def detect_notice(text):
    """The licences a header comment grants, as SPDX identifiers, in the order they appear. Empty if it states none."""
    n = _norm(text)
    ids = []

    def add(i):
        if i not in ids:
            ids.append(i)

    for m in re.finditer(r'gnu (lesser|library) general public license(?: \(lgpl\))?,? (?:as published by|version \d)', n):
        window = n[m.start():m.end() + 300]
        version = re.search(r'version (\d(?:\.\d)?)', window)
        if version:
            v = '2.0' if version.group(1) in ('2', '2.0') else version.group(1)
            add('LGPL-%s%s' % (v, '-or-later' if 'later version' in window or 'any later' in window else '-only'))
    if 'redistribution and use in source and binary forms' in n:
        i = n.index('redistribution and use in source and binary forms')
        window = n[i:i + 1800]
        if 'advertising materials' in window:
            add('BSD-4-Clause')
        elif 'neither the name' in window or 'endorse or promote' in window:
            add('BSD-3-Clause')
        else:
            add('BSD-2-Clause')
    if 'use of this source code is governed by a bsd-style license' in n:
        add('BSD-3-Clause')
    if 'permission is hereby granted, free of charge' in n:
        add('MIT')
    if re.search(r'permission to use, copy, modify, and(?:/or)? distribute this software for any purpose with or without fee', n):
        add('ISC')
    if 'apache license, version 2.0' in n or 'apache.org/licenses/license-2.0' in n:
        add('Apache-2.0')
    mpl = re.search(r'mozilla public license,? (?:version |v)?(\d\.\d)', n)
    mpl_id = ('MPL-' + mpl.group(1)) if mpl else ('MPL-1.1' if 'mozilla public license' in n else None)
    if mpl_id:
        lgpl = [i for i in ids if i.startswith('LGPL')]
        if 'alternatively' in n and lgpl:
            # Netscape's tri-licence: "this file may be used under the LGPL, or alternatively the MPL or the GPL".
            ids = ['(%s OR %s OR GPL-2.0-only)' % (lgpl[0], mpl_id)] + [i for i in ids if i != lgpl[0]]
        else:
            add(mpl_id)
    return ids


# ---------------------------------------------------------------------------------------------------------------------------------
# The classification of the whole tree.
# ---------------------------------------------------------------------------------------------------------------------------------
FileInfo = collections.namedtuple('FileInfo', 'path expr basis origin holder bad_tag')


def tracked_files(root):
    out = subprocess.run(['git', '-C', str(root), 'ls-files', '-z'], check=True, capture_output=True).stdout
    return sorted(p for p in out.decode('utf-8', 'surrogateescape').split('\0') if p)


def path_annotations():
    ann = Annotations()
    for rule in PATH_RULES:
        ann.add(rule.globs, rule.expr, rule.holder)
    return ann


def classify_tree(root):
    """FileInfo for every tracked file that is licensed code (licence texts and symbolic links are left out)."""
    ann = path_annotations()
    origin_of = {}
    for rule in PATH_RULES:
        for g in rule.globs:
            origin_of[g] = rule.origin
    engine = Annotations()
    engine.add(ENGINE_GLOBS, 'x', 'x')
    rule_origin = Annotations()
    for rule in PATH_RULES:
        rule_origin.add(rule.globs, rule.origin, '')
    infos = {}
    for path in tracked_files(root):
        full = root / path
        name = path.rsplit('/', 1)[-1]
        if LICENCE_TEXT.match(name) or full.is_symlink() or not full.is_file():
            continue
        expr, holder, _ = ann.lookup(path)
        origin = rule_origin.lookup(path)[0]
        data = full.read_bytes()
        tags, bad = read_tags(data)
        if tags and not bad:
            infos[path] = FileInfo(path, combine(tags), 'tag', origin, holder, False)
            continue
        basis = 'rule'
        if engine.lookup(path) and b'\0' not in data[:HEAD_BYTES]:
            ids = detect_notice(data[:HEAD_BYTES].decode('utf-8', 'replace'))
            if ids:
                expr, basis = combine(ids), 'header'
        infos[path] = FileInfo(path, expr, basis, origin, holder, bad)
    return infos


# ---------------------------------------------------------------------------------------------------------------------------------
# REUSE.toml.
# ---------------------------------------------------------------------------------------------------------------------------------
def toml_str(s):
    return json.dumps(s, ensure_ascii=False)


def toml_annotation(globs, expr, holder, precedence='closest'):
    lines = ['[[annotations]]', 'path = [']
    lines += ['    %s,' % toml_str(g) for g in globs]
    lines += [']', 'precedence = %s' % toml_str(precedence), 'SPDX-FileCopyrightText = %s' % toml_str(holder),
              'SPDX-License-Identifier = %s' % toml_str(expr), '']
    return '\n'.join(lines)


def build_reuse(infos):
    """The text of REUSE.toml, and the Annotations it holds (to check it reproduces every file's licence)."""
    ann = path_annotations()
    out = ['''# The licence of every file that has no SPDX tag of its own, in the REUSE format (https://reuse.software).
# `reuse lint` checks this file; docs/LICENSING.md explains the model. A tag inside a file always wins over what is written here.
#
# The first annotations are the path rules of scripts/crate-licence.py, in the order the tool applies them (later wins). After the
# marker line, the tool writes the licences it read from the files' own notices, one entry per file name, so that moving a file
# between webkit/ and a crate keeps it covered. Edit scripts/crate-licence.py and run it with --write; do not edit this file.
version = 1
''']
    for rule in PATH_RULES:
        out.append('# %s' % rule.why)
        out.append(toml_annotation(rule.globs, rule.expr, rule.holder))
    out.append(TOML_BEGIN + '\n')

    # Files whose notice differs from what the path rules already say need an entry. One per file name where every file of that
    # name has the same licence; one per path where names clash.
    wanted = {}
    for p, f in infos.items():
        if f.bad_tag:
            continue
        if f.basis == 'tag':
            continue
        if ann.lookup(p)[0] != f.expr:
            wanted[p] = f
    by_name = collections.defaultdict(list)
    for p, f in infos.items():
        if f.basis != 'tag' and not f.bad_tag:
            by_name[p.rsplit('/', 1)[-1]].append(f)
    groups = collections.defaultdict(list)          # (expr, holder) -> globs
    entries = Annotations()
    for p, f in sorted(wanted.items()):
        name = p.rsplit('/', 1)[-1]
        peers = by_name[name]
        if all(q.expr == f.expr and q.holder == f.holder for q in peers):
            glob = '**/' + glob_escape(name)
        else:
            glob = glob_escape(p)
        if glob not in groups[(f.expr, f.holder)]:
            groups[(f.expr, f.holder)].append(glob)
    for (expr, holder), globs in sorted(groups.items()):
        out.append(toml_annotation(sorted(globs), expr, holder))
        ann.add(globs, expr, holder)
    # Files whose own tag is not a valid SPDX expression are covered by REUSE.toml alone: REUSE does not read them.
    overrides = collections.defaultdict(list)
    for p, f in sorted(infos.items()):
        if f.bad_tag:
            overrides[(f.expr, f.holder)].append(glob_escape(p))
    if overrides:
        out.append('# Files whose own SPDX tag is not a valid SPDX expression (a string inside generator code, or a list such as\n'
                   '# "BSD, LGPL-2.1"): REUSE.toml alone decides their licence.')
    for (expr, holder), globs in sorted(overrides.items()):
        out.append(toml_annotation(globs, expr, holder, 'override'))
        ann.add(globs, expr, holder, 'override')
    return '\n'.join(out), ann


# ---------------------------------------------------------------------------------------------------------------------------------
# Crates.
# ---------------------------------------------------------------------------------------------------------------------------------
def crate_roots(root, files):
    """Directories (relative to root) holding a Cargo.toml with a [package] table."""
    roots = {}
    for p in files:
        if (p.endswith('/Cargo.toml') or p == 'Cargo.toml') and not (root / p).is_symlink():
            text = (root / p).read_text(errors='replace')
            if re.search(r'(?m)^\[package\]', text):
                d = p.rsplit('/', 1)[0] if '/' in p else ''
                m = re.search(r'(?ms)^\[package\].*?^name\s*=\s*"([^"]+)"', text)
                roots[d] = m.group(1) if m else d
    return roots


def crate_of(path, roots):
    d = path.rsplit('/', 1)[0] if '/' in path else ''
    while True:
        if d in roots:
            return d
        if not d:
            return None
        d = d.rsplit('/', 1)[0] if '/' in d else ''


def crate_expressions(infos, roots):
    per = collections.defaultdict(list)
    for p, f in infos.items():
        c = crate_of(p, roots)
        if c is not None:
            per[c].append(f.expr)
    return {d: combine(per[d] or [OWN]) for d in roots}


def set_cargo_license(text, expr):
    """Text of a Cargo.toml with the [package] licence set to expr. Returns text unchanged if it already is."""
    m = re.search(r'(?ms)^\[package\]\n(.*?)(?=^\[|\Z)', text)
    body = m.group(1)
    line = 'license = "%s"' % expr
    new, n = re.subn(r'(?m)^license(?:\.workspace)?\s*=.*$', line, body, count=1)
    if n == 0:
        # After `name`/`version`/`edition`/`description` if present, else at the top of [package].
        lines = body.split('\n')
        at = 0
        for i, l in enumerate(lines):
            if re.match(r'(name|version|edition|description|rust-version|publish)\s*=', l):
                at = i + 1
        lines.insert(at, line)
        new = '\n'.join(lines)
    return text[:m.start(1)] + new + text[m.end(1):]


def cargo_license(text):
    m = re.search(r'(?ms)^\[package\]\n(.*?)(?=^\[|\Z)', text)
    if not m:
        return None
    l = re.search(r'(?m)^license(\.workspace)?\s*=\s*(.*)$', m.group(1))
    if not l:
        return None
    if l.group(1):
        return 'workspace'
    s = re.match(r'"([^"]*)"', l.group(2).strip())
    return s.group(1) if s else None


# ---------------------------------------------------------------------------------------------------------------------------------
# The map, the table and the check.
# ---------------------------------------------------------------------------------------------------------------------------------
def build_tsv(infos, roots):
    rows = ['path\tlicence\tkind\tbasis\torigin\tcrate']
    for p, f in sorted(infos.items()):
        if f.expr == OWN:
            continue
        c = crate_of(p, roots)
        rows.append('\t'.join([p, f.expr, kind_of(f.expr), f.basis, f.origin, roots[c] if c is not None else '-']))
    return '\n'.join(rows) + '\n'


def crate_table(infos, roots, exprs):
    counts = {d: collections.Counter() for d in roots}
    for p, f in infos.items():
        c = crate_of(p, roots)
        if c is not None:
            counts[c][kind_of(f.expr)] += 1
    rows = ['| Crate | Licence expression | Files under the project\'s own licence | Portable with attribution | Copyleft (LGPL and similar) |',
            '|---|---|---|---|---|']
    for d in sorted(roots, key=lambda d: roots[d]):
        c = counts[d]
        rows.append('| `%s` (`%s`) | %s | %d | %d | %d |' % (roots[d], d, '`%s`' % exprs[d], c['own'], c['permissive'], c['copyleft']))
    free = [roots[d] for d in sorted(roots, key=lambda d: roots[d]) if not counts[d]['copyleft']]
    rows += ['', '**Crates with no copyleft file today:** %s.' % ', '.join('`%s`' % n for n in free)]
    return '\n'.join(rows)


def replace_between(text, begin, end, body):
    i, j = text.find(begin), text.find(end)
    if i < 0 or j < 0:
        return None
    return text[:i + len(begin)] + '\n\n' + body + '\n\n' + text[j:]


def expected_outputs(root):
    """{relative path: expected text} for everything this tool keeps in step, and the problems found on the way."""
    files = tracked_files(root)
    infos = classify_tree(root)
    roots = crate_roots(root, files)
    exprs = crate_expressions(infos, roots)
    problems = []
    toml, ann = build_reuse(infos)
    for p, f in infos.items():
        got = ann.lookup(p)[0] if f.basis != 'tag' else f.expr
        if got != f.expr:
            problems.append('internal: REUSE.toml would give %s the licence %s, not %s' % (p, got, f.expr))
    out = {REUSE_TOML: toml + '\n', TSV: build_tsv(infos, roots)}
    for d, expr in exprs.items():
        path = (d + '/' if d else '') + 'Cargo.toml'
        out[path] = set_cargo_license((root / path).read_text(), expr)
    md = root / LICENSING_MD
    if md.is_file():
        new = replace_between(md.read_text(), TABLE_BEGIN, TABLE_END, crate_table(infos, roots, exprs))
        if new is None:
            problems.append('%s lacks the table markers %s ... %s' % (LICENSING_MD, TABLE_BEGIN, TABLE_END))
        else:
            out[LICENSING_MD] = new
    workspace = root / 'Cargo.toml'
    text = workspace.read_text()
    m = re.search(r'(?ms)^\[workspace\.package\]\n(.*?)(?=^\[|\Z)', text)
    if m and re.search(r'(?m)^license\s*=\s*"(?!%s")' % re.escape(OWN), m.group(1)):
        body = re.sub(r'(?m)^license\s*=.*$', 'license = "%s"' % OWN, m.group(1), count=1)
        out['Cargo.toml'] = text[:m.start(1)] + body + text[m.end(1):]
    return out, infos, roots, exprs, problems


def check_or_write(root, write):
    expected, infos, roots, exprs, problems = expected_outputs(root)
    stale = []
    for path, text in sorted(expected.items()):
        f = root / path
        if not f.is_file() or f.read_text() != text:
            stale.append(path)
            if write:
                f.parent.mkdir(parents=True, exist_ok=True)
                f.write_text(text)
    for p in problems:
        print('error: ' + p)
    if stale and not write:
        print('out of date: ' + ', '.join(stale))
        print('Run `python3 scripts/crate-licence.py --write` and commit the result. A new file with a licence notice, a file moved')
        print('into a crate, or a changed licence in a crate changes these files; docs/LICENSING.md explains each.')
        return 1
    if write:
        print('wrote: ' + (', '.join(stale) or 'nothing to change'))
    else:
        print('licence files are current (%d files, %d crates)' % (len(infos), len(roots)))
    return 1 if problems else 0


def describe_crate(root, name):
    expected, infos, roots, exprs, _ = expected_outputs(root)
    hits = [d for d, n in roots.items() if n == name or d == name]
    if not hits:
        print('no crate named %s; crates: %s' % (name, ', '.join(sorted(roots.values()))))
        return 1
    d = hits[0]
    print('%s (%s): %s' % (roots[d], d, exprs[d]))
    by = collections.Counter(f.expr for p, f in infos.items() if crate_of(p, roots) == d)
    for expr, n in by.most_common():
        print('  %6d  %-10s %s' % (n, kind_of(expr), expr))
    return 0


# ---------------------------------------------------------------------------------------------------------------------------------
# Self-test.
# ---------------------------------------------------------------------------------------------------------------------------------
def selftest():
    failures = []

    def eq(label, got, want):
        if got != want:
            failures.append('%s: got %r, wanted %r' % (label, got, want))

    g = glob_regex
    eq('glob **', bool(g('a/**').match('a/b/c.h')), True)
    eq('glob * stops at /', bool(g('a/*.h').match('a/b/c.h')), False)
    eq('glob **/ may be empty', bool(g('**/c.h').match('c.h')), True)
    eq('glob escape', bool(g(glob_escape('a[1].h')).match('a[1].h')), True)
    eq('combine order', combine(['MIT OR Apache-2.0', 'BSD-2-Clause', 'LGPL-2.1-or-later', 'BSD-2-Clause']),
       'LGPL-2.1-or-later AND BSD-2-Clause AND (MIT OR Apache-2.0)')
    eq('combine splits AND', combine(['LGPL-2.1-or-later AND BSD-2-Clause', 'BSD-2-Clause']), 'LGPL-2.1-or-later AND BSD-2-Clause')
    eq('absorption', combine(['(LGPL-2.1-or-later OR MPL-1.1 OR GPL-2.0-only)', 'LGPL-2.1-or-later']), 'LGPL-2.1-or-later')
    eq('with', combine(['Apache-2.0 WITH LLVM-exception']), 'Apache-2.0 WITH LLVM-exception')
    eq('kind own', kind_of(OWN), 'own')
    eq('kind copyleft', kind_of('LGPL-2.1-or-later AND BSD-2-Clause'), 'copyleft')
    eq('kind choice', kind_of('MIT OR GPL-2.0-only'), 'permissive')
    eq('kind permissive', kind_of('BSD-3-Clause'), 'permissive')
    eq('tag clean', read_tags(b'// SPDX-License-Identifier: MIT OR Apache-2.0\n'), (['MIT OR Apache-2.0'], False))
    eq('tag closer', read_tags(b'/* SPDX-License-Identifier: BSD-2-Clause */\n'), (['BSD-2-Clause'], False))
    eq('tag invalid', read_tags(b'<!-- SPDX-License-Identifier: BSD, LGPL-2.1 -->\n')[1], True)
    eq('tag in an ignored region', read_tags(b'<!-- REUSE-IgnoreStart -->\nSPDX-License-Identifier: BSD, X\n<!-- REUSE-IgnoreEnd -->'), ([], False))
    eq('tag in a string', read_tags(b'"SPDX-License-Identifier: LGPL-2.1-or-later\\n */\\n"')[1], True)
    lgpl21 = '/*\n * This library is free software; you can redistribute it and/or\n * modify it under the terms of the GNU Lesser General Public\n * License as published by the Free Software Foundation; either\n * version 2.1 of the License, or (at your option) any later version.\n */'
    eq('lgpl 2.1+', detect_notice(lgpl21), ['LGPL-2.1-or-later'])
    lgpl2 = 'under the terms of the GNU Library General Public\n * License as published by the Free Software Foundation; either\n * version 2 of the License, or (at your option) any later version.\n * You should have received a copy of the GNU Library General Public License along with this library'
    eq('lgpl 2+', detect_notice(lgpl2), ['LGPL-2.0-or-later'])
    bsd2 = '/* Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:\n1. Redistributions of source code must retain\n2. Redistributions in binary form must reproduce\nTHIS SOFTWARE IS PROVIDED */'
    eq('bsd2', detect_notice(bsd2), ['BSD-2-Clause'])
    eq('bsd3', detect_notice(bsd2.replace('THIS SOFTWARE', '3. Neither the name of Foo nor the names of its contributors may be used to endorse or promote\nTHIS SOFTWARE')), ['BSD-3-Clause'])
    eq('no notice', detect_notice('// Copyright 2020 Someone\n#pragma once\n'), [])
    tri = lgpl21 + '\n * Alternatively, the contents of this file may be used under the terms of the Mozilla Public License Version 1.1'
    eq('tri-licence', detect_notice(tri), ['(LGPL-2.1-or-later OR MPL-1.1 OR GPL-2.0-only)'])
    eq('cargo set', set_cargo_license('[package]\nname = "a"\nlicense.workspace = true\n\n[dependencies]\n', 'X'),
       '[package]\nname = "a"\nlicense = "X"\n\n[dependencies]\n')
    eq('cargo add', set_cargo_license('[package]\nname = "a"\nversion = "1"\n\n[dependencies]\n', 'X'),
       '[package]\nname = "a"\nversion = "1"\nlicense = "X"\n\n[dependencies]\n')

    # A whole small repository: write, check, then break each file in turn.
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)

        def put(rel, text):
            (root / rel).parent.mkdir(parents=True, exist_ok=True)
            (root / rel).write_text(text)

        put('Cargo.toml', '[workspace]\nmembers = ["crates/a"]\n[workspace.package]\nlicense = "LGPL-2.1-or-later"\n')
        put('crates/a/Cargo.toml', '[package]\nname = "a"\nlicense.workspace = true\n')
        put('crates/a/src/lib.rs', '// SPDX-License-Identifier: MIT OR Apache-2.0\n')
        put('crates/a/native/Source/WebCore/x/Foo.h', bsd2.replace('/*', '/*\n * Copyright (C) 2006 Apple Inc.\n') + '\n')
        put('crates/a/native/Source/WebCore/x/Bar.h', lgpl21 + '\n')
        put('crates/a/native/Source/WebCore/x/Plain.h', '#pragma once\n')
        put('docs/LICENSING.md', 'x\n%s\n\nold\n\n%s\n' % (TABLE_BEGIN, TABLE_END))
        subprocess.run(['git', 'init', '-q', str(root)], check=True)
        subprocess.run(['git', '-C', str(root), 'add', '-A'], check=True)
        eq('stale tree fails', check_or_write(root, False), 1)
        eq('write', check_or_write(root, True), 0)
        eq('current tree passes', check_or_write(root, False), 0)
        _, infos, roots, exprs, _ = expected_outputs(root)
        eq('crate expression', exprs['crates/a'], 'LGPL-2.1-or-later AND BSD-2-Clause AND (MIT OR Apache-2.0)')
        eq('header licence', infos['crates/a/native/Source/WebCore/x/Foo.h'].expr, 'BSD-2-Clause')
        eq('inherited licence', infos['crates/a/native/Source/WebCore/x/Plain.h'].basis, 'rule')
        # A file moved to another directory is still covered: the entry is by name.
        os.makedirs(root / 'crates/a/native/Source/WebCore/y')
        subprocess.run(['git', '-C', str(root), 'mv', 'crates/a/native/Source/WebCore/x/Foo.h', 'crates/a/native/Source/WebCore/y/Foo.h'],
                       check=True)
        eq('moved file keeps its licence in REUSE.toml', build_reuse(classify_tree(root))[0].rstrip('\n') == (root / REUSE_TOML).read_text().rstrip('\n'), True)
        # A new file with a notice REUSE.toml does not know makes the check fail.
        put('crates/a/native/Source/WebCore/x/New.h', bsd2 + '\n')
        subprocess.run(['git', '-C', str(root), 'add', '-A'], check=True)
        eq('new notice fails', check_or_write(root, False), 1)
    for f in failures:
        print('FAIL ' + f)
    print('selftest: %s' % ('%d failures' % len(failures) if failures else 'ok'))
    return 1 if failures else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--write', action='store_true', help='rewrite the files this tool keeps current')
    ap.add_argument('--crate', metavar='NAME', help='print one crate\'s expression and what it is made of')
    ap.add_argument('--selftest', action='store_true')
    ap.add_argument('--root', type=Path, default=ROOT)
    args = ap.parse_args()
    if args.selftest:
        return selftest()
    if args.crate:
        return describe_crate(args.root, args.crate)
    return check_or_write(args.root, args.write)


if __name__ == '__main__':
    sys.exit(main())
