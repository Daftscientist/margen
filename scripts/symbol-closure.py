#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Symbol-level link closure over the built object files (what --gc-sections would keep from given roots).

Builds the graph of ELF sections (one per function or data item, thanks to -ffunction-sections and
-fdata-sections) linked by relocations, across all objects of the given thin archives, then reports
what is reachable from root symbols: bytes, by source directory (class name -> header/source dir), and the
external symbols left over (which become system library dependencies).

Usage:
  symbol-closure.py --build DIR --src DIR [--cache FILE] [--init] [--json OUT] [--list N] ROOT_REGEX...
ROOT_REGEX matches demangled global symbol names (any match is a root).
--init also treats .init_array sections of reached objects as roots (static initialisers, linker behaviour).
The graph is cached in --cache (npz-like pickle) because parsing the objects takes minutes.
"""
import argparse
import collections
import json
import os
import pickle
import re
import importlib.util
import subprocess
import sys

import numpy as np


SEC_DT = np.dtype([('name', '<u4'), ('type', '<u4'), ('flags', '<u8'), ('addr', '<u8'), ('offset', '<u8'),
                   ('size', '<u8'), ('link', '<u4'), ('info', '<u4'), ('align', '<u8'), ('entsize', '<u8')])
SYM_DT = np.dtype([('name', '<u4'), ('info', 'u1'), ('other', 'u1'), ('shndx', '<u2'), ('value', '<u8'), ('size', '<u8')])
RELA_DT = np.dtype([('off', '<u8'), ('info', '<u8'), ('addend', '<i8')])
SHT_SYMTAB, SHT_RELA, SHT_NOBITS = 2, 4, 8
SHF_ALLOC, SHF_EXECINSTR = 2, 4


def cstr(buf, off):
    end = buf.find(b'\0', off)
    return buf[off:end].decode('utf-8', 'replace')


def parse_objects(paths):
    names = {}            # global symbol name -> id
    name_list = []
    defs = {}             # name id -> node
    node_obj = []         # node -> object index
    node_size = []
    node_flags = []      # ELF flags distinguish executable sections from data pools
    node_name = []        # section name
    edges = {}            # node -> np.int64 array (>=0 node, <0 ~nameid)
    obj_init = collections.defaultdict(list)

    def intern(n):
        i = names.get(n)
        if i is None:
            i = len(name_list)
            names[n] = i
            name_list.append(n)
        return i

    for oi, path in enumerate(paths):
        data = np.fromfile(path, dtype=np.uint8)
        raw = data.tobytes()
        shoff = int(np.frombuffer(raw, '<u8', 1, 0x28)[0])
        shnum = int(np.frombuffer(raw, '<u2', 1, 0x3C)[0])
        shstrndx = int(np.frombuffer(raw, '<u2', 1, 0x3E)[0])
        secs = np.frombuffer(raw, SEC_DT, shnum, shoff)
        shstr_off = int(secs['offset'][shstrndx])
        shstr = raw[shstr_off:shstr_off + int(secs['size'][shstrndx])]
        secnode = np.full(shnum, -1, dtype=np.int64)
        for i in range(1, shnum):
            if int(secs['flags'][i]) & SHF_ALLOC:
                nm = cstr(shstr, int(secs['name'][i]))
                if nm == '.eh_frame':
                    continue
                n = len(node_obj)
                secnode[i] = n
                node_obj.append(oi)
                node_size.append(int(secs['size'][i]))
                node_flags.append(int(secs['flags'][i]))
                node_name.append(nm)
                if nm.startswith(('.init_array', '.ctors', '.fini_array')):
                    obj_init[oi].append(n)
        symtab_idx = next((i for i in range(shnum) if int(secs['type'][i]) == SHT_SYMTAB), None)
        if symtab_idx is None:
            continue
        so, ss = int(secs['offset'][symtab_idx]), int(secs['size'][symtab_idx])
        syms = np.frombuffer(raw, SYM_DT, ss // 24, so)
        strndx = int(secs['link'][symtab_idx])
        stro = int(secs['offset'][strndx])
        strtab = raw[stro:stro + int(secs['size'][strndx])]
        binding = syms['info'] >> 4
        stype = syms['info'] & 0xF
        shndx = syms['shndx'].astype(np.int64)
        defined = (shndx > 0) & (shndx < 0xFF00)
        # defining global symbols
        for si in np.nonzero(defined & (binding >= 1) & (binding <= 2) & (stype != 3))[0]:
            node = int(secnode[shndx[si]])
            if node >= 0:
                defs.setdefault(intern(cstr(strtab, int(syms['name'][si]))), node)
        # per-symbol resolution table: local/section symbols -> node; global (defined or not) -> ~nameid
        symref = np.zeros(len(syms), dtype=np.int64)
        sym_local = defined & ((binding == 0) | (stype == 3))
        symref[sym_local] = secnode[shndx[sym_local]]
        need = np.nonzero(~sym_local)[0]
        # globals: intern lazily only when referenced; do it for all non-local symbols that have names
        gl = need[(syms['name'][need] != 0)]
        for si in gl:
            symref[si] = ~intern(cstr(strtab, int(syms['name'][si])))
        for ri in range(shnum):
            if int(secs['type'][ri]) != SHT_RELA:
                continue
            target = int(secs['info'][ri])
            if target >= shnum or secnode[target] < 0:
                continue
            ro, rs = int(secs['offset'][ri]), int(secs['size'][ri])
            rel = np.frombuffer(raw, RELA_DT, rs // 24, ro)
            refs = symref[(rel['info'] >> 32).astype(np.int64)]
            refs = np.unique(refs)
            edges[int(secnode[target])] = refs[refs != 0] if len(refs) else refs
    return dict(name_list=name_list, defs=defs, node_obj=np.array(node_obj, dtype=np.int32),
                node_size=np.array(node_size, dtype=np.int64), node_flags=np.array(node_flags, dtype=np.uint64),
                node_name=node_name, edges=edges,
                obj_init=dict(obj_init), paths=paths)


def thin_members(build, archives):
    out = []
    for a in archives:
        res = subprocess.run(['ar', 't', os.path.join(build, a)], capture_output=True, text=True, check=True)
        for line in res.stdout.splitlines():
            # thin archive members are printed relative to the archive path as given (or the cwd)
            p = os.path.normpath(line)
            if not os.path.exists(p):
                p = os.path.normpath(os.path.join(os.path.dirname(os.path.join(build, a)), line))
            if not os.path.exists(p):
                p = os.path.normpath(os.path.join(build, line))
            if os.path.exists(p):
                out.append(p)
            else:
                print('missing member', line, file=sys.stderr)
    return out


def demangle(names):
    p = subprocess.run(['c++filt', '-n'], input='\n'.join(names) + '\n', capture_output=True, text=True)
    return p.stdout.splitlines()


def find_repo(src):
    """The checkout that holds crates/ and scripts/engine_tree.py: the parent of --src (normally <repo>/webkit), else
    the current directory. Not derived from __file__, because other scripts load this file's functions by exec'ing its
    text, where __file__ is not defined."""
    for candidate in (os.path.dirname(os.path.abspath(src)), os.getcwd()):
        if os.path.isfile(os.path.join(candidate, 'scripts', 'engine_tree.py')):
            return candidate
    raise SystemExit('cannot find the checkout (scripts/engine_tree.py) from --src %s or the current directory' % src)


def load_engine_tree(repo):
    """scripts/engine_tree.py, loaded by path so that it needs neither sys.path nor __file__ to be set up."""
    spec = importlib.util.spec_from_file_location('engine_tree', os.path.join(repo, 'scripts', 'engine_tree.py'))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def build_dir_index(src):
    """Map a class or file name to the source directory (relative to Source/) that holds it. The directories are those of
    --src and, because each engine file lives once in the crate that owns it, those of every crate in this checkout."""
    impl, headers = {}, {}
    repo = find_repo(src)
    source_dirs = [os.path.join(src, 'Source')] + [str(d) for d in load_engine_tree(repo).source_dirs(repo)]
    for root_rel in ('WebCore', 'WTF/wtf', 'PAL/pal', 'Margen', 'ThirdParty/skia'):
        for source_dir in source_dirs:
            base = os.path.join(source_dir, root_rel)
            # Deterministic: walk directories and files in sorted order, so the result never depends on the
            # filesystem's enumeration order.
            for root, dirs, files in os.walk(base):
                dirs.sort()
                rel = os.path.relpath(root, source_dir)
                for f in sorted(files):
                    stem, ext = os.path.splitext(f)
                    if ext in ('.cpp', '.mm'):
                        impl.setdefault(stem, rel)
                    elif ext == '.h':
                        headers.setdefault(stem, rel)
    # A symbol's code lives where its implementation file is, so when a basename exists in two directories
    # (e.g. dom/HitTestRequest.h and rendering/HitTestRequest.cpp) the implementation directory wins.
    idx = dict(headers)
    idx.update(impl)
    return idx


SKIP_TOKENS = {'WebCore', 'WTF', 'Style', 'Layout', 'LayoutIntegration', 'anonymous', 'namespace', 'void', 'auto', 'decltype', 'bool', 'int', 'unsigned', 'double', 'float', 'char', 'long', 'const', 'unsigned', 'short', 'operator', 'lambda', 'std', 'bmalloc', 'PAL', 'Internal', 'Detail', 'internal', 'detail'}


GROUP_OVERRIDES = []


def group_of(demangled, idx):
    """Attribute a symbol to a source directory. Template instantiations belong to the engine type they are
    instantiated over (WTF::Vector<WebCore::Foo>::append is Foo's), otherwise to the owning class."""
    for pattern, directory in GROUP_OVERRIDES:
        if pattern.search(demangled):
            return directory
    s = demangled
    s = re.sub(r'^(non-virtual thunk to |virtual thunk to |vtable for |typeinfo for |typeinfo name for |guard variable for |construction vtable for |VTT for )', '', s)
    s = re.sub(r'^(?:[a-z_ ]+\)?[^(]*? )?(?=[A-Za-z_]+::)', '', s) if False else s
    qualified = re.findall(r'[A-Za-z_~][A-Za-z0-9_]*(?:::[A-Za-z_~][A-Za-z0-9_]*)*', s)
    first_ns = [q for q in qualified if q.startswith(('WebCore::', 'Style::', 'Layout::', 'PAL::', 'Margen::'))]
    for q in first_ns + qualified:
        toks = [t for t in q.split('::') if t not in SKIP_TOKENS]
        for tok in toks:
            d = idx.get(tok)
            if d:
                parts = d.split('/')
                return '/'.join(parts[:3]) if parts[0] == 'WebCore' and len(parts) > 1 and parts[1] in ('platform', 'rendering', 'css', 'html') else '/'.join(parts[:2])
            break  # only the class (first non-namespace token) of each qualified name
    for q in first_ns:
        toks = q.split('::')
        if 'Style' in toks[:2]:
            return 'WebCore/style'
        if 'Layout' in toks[:2] or 'LayoutIntegration' in toks[:2] or 'InlineDisplay' in toks:
            return 'WebCore/layout'
        cls = toks[-1] if len(toks) < 3 else toks[1]
        for prefix, where in (('CSS', 'WebCore/css'), ('SVG', 'WebCore/svg'), ('HTML', 'WebCore/html'), ('Render', 'WebCore/rendering'),
                              ('AX', 'WebCore/accessibility'), ('Accessibility', 'WebCore/accessibility'), ('Settings', 'WebCore/page')):
            if cls.startswith(prefix):
                return where
        return 'WebCore/?'
    if s.startswith('WTF::') or s.startswith('std::') or s.startswith('bmalloc'):
        return s.split('::')[0]
    return '?:' + (qualified[0] if qualified else s[:20])


idx_global = None

SHF_GROUP = 0x200       # COMDAT section: an inline function or template instantiation, emitted by whichever object uses it
SYMBOL_PREFIX = re.compile(r'^(non-virtual thunk to |virtual thunk to |vtable for |typeinfo for |typeinfo name for |guard variable for |construction vtable for |VTT for )')
NAMESPACE_OWNERS = {'WebCore', 'WTF', 'PAL', 'Style', 'Layout', 'LayoutIntegration', 'anonymous', 'std', 'Internal', 'Detail', 'internal', 'detail'}
OWNER_RX = re.compile(r'\b([A-Za-z_]\w*)(?:<[^<>]*(?:<[^<>]*>[^<>]*)*>)?::')
FREE_RX = re.compile(r'\b([A-Za-z_]\w*)\s*\(')


def unit_key(line):
    """The key of the translation unit a manifest line names: 'dir/File.cpp' relative to Source/WebCore, or 'DerivedSources/File.cpp'
    for a generated unit. Lines that are not .cpp sources (comments, headers) have none."""
    line = line.strip()
    if not line or line.startswith('#') or not line.endswith('.cpp'):
        return None
    m = re.search(r'DerivedSources/([^/]+\.cpp)$', line)
    if m:
        return 'DerivedSources/' + m.group(1)
    m = re.search(r'Source/WebCore/(.+\.cpp)$', line)
    return m.group(1) if m else None


def owner_of(demangled):
    """(owner, name) of a demangled symbol: the class (or non-namespace owner) that defines it and its own name. Template arguments and
    return types are ignored, so WTF::HashTable<WebCore::QualifiedName, ...>::rehash is HashTable's, not QualifiedName's. owner is None
    for a free function or a file-local name in a namespace."""
    s = demangled.replace('(anonymous namespace)', 'anonymous')
    type_symbol = bool(re.match(r'^(vtable for |typeinfo for |typeinfo name for |VTT for |construction vtable for )', s))
    s = SYMBOL_PREFIX.sub('', s)
    depth, cut = 0, len(s)
    for i, c in enumerate(s):
        if c == '<':
            depth += 1
        elif c == '>':
            depth -= 1
        elif c == '(' and depth == 0:
            cut = i
            break
    head = s[:cut]
    depth, start = 0, 0
    for i, c in enumerate(head):
        if c == '<':
            depth += 1
        elif c == '>':
            depth -= 1
        elif c == ' ' and depth == 0:
            start = i + 1
    parts, depth, cur = [], 0, ''
    for i, c in enumerate(head[start:]):
        if c == '<':
            depth += 1
        elif c == '>':
            depth -= 1
        if c == ':' and depth == 0 and head[start + i + 1:start + i + 2] == ':':
            parts.append(cur)
            cur = ''
            continue
        if c == ':' and depth == 0 and cur == '' and parts:
            continue
        cur += c
    parts.append(cur)
    parts = [re.sub(r'<.*$', '', p) for p in parts if p]
    if not parts:
        return None, demangled
    if type_symbol or (cut == len(s) and len(parts) == 1):
        owner, name = parts[-1], None
    else:
        owner, name = (parts[-2] if len(parts) > 1 else None), parts[-1]
        if cut == len(s) and owner in NAMESPACE_OWNERS:
            owner = None
    if owner in NAMESPACE_OWNERS:
        owner = None
    return owner, name


class Provenance:
    """Which translation unit defines a symbol: the defining object of the graph, resolved to the unit(s) it was compiled from.

    A unit is 'dir/File.cpp' (relative to Source/WebCore) or 'DerivedSources/File.cpp'. An object is one unit (a generated source or a
    source built on its own) or a unified-source bundle UnifiedSource-<dir>-N, whose members are read from the generated bundle file of the
    build. Inline functions and template instantiations (COMDAT sections) belong to whichever object emitted them, not to a unit that is
    the symbol's definition, so provenance does not decide them: they are the consumer's code.

    lower_crate(): the symbol is defined by the sources of a lower crate (a unit listed in a --stop-units manifest). In a bundle that mixes
    lower and other units, the definers are the members that define the symbol's class (or, for a free name, the name) in a column-0
    definition; the symbol is the lower crate's only if every definer is.
    """

    def __init__(self, src, build, manifests):
        # WebCore's files are in --src and in the crates that own them (engine_tree.py).
        repo = find_repo(src)
        crate_cores = load_engine_tree(repo).upstream_dirs(repo, 'Source/WebCore')
        self.cores = list(dict.fromkeys([os.path.realpath(os.path.join(src, 'Source/WebCore'))] + [str(d.resolve()) for d in crate_cores]))
        self.build = build
        self.lower = set()
        for manifest in manifests:
            with open(manifest) as f:
                for line in f:
                    key = unit_key(line)
                    if key:
                        self.lower.add(key)
        if manifests and not self.lower:
            sys.exit('ERROR: the --stop-units manifests list no translation unit')
        self._files = None
        self._units = {}
        self._members = {}
        self._scans = {}

    def _file_index(self):
        if self._files is None:
            self._files = collections.defaultdict(list)
            for core in self.cores:
                for root, dirs, files in os.walk(core):
                    dirs.sort()
                    for f in sorted(files):
                        if f.endswith('.cpp'):
                            self._files[f].append(os.path.relpath(os.path.join(root, f), core))
        return self._files

    def unit(self, path):
        u = self._units.get(path)
        if u is None:
            m = re.search(r'/Source/WebCore/CMakeFiles/WebCore\.dir/(.+)\.o$', path)
            if not m:
                u = ('lib', None)
            else:
                rel = m.group(1)
                b = re.match(r'__/__/WebCore/DerivedSources/unified-sources/(UnifiedSource-(.+)-\d+\.cpp)$', rel)
                g = re.match(r'__/__/WebCore/DerivedSources/([^/]+\.cpp)$', rel)
                if b:
                    u = ('bundle', b.group(2), b.group(1))
                elif g:
                    u = ('tu', 'DerivedSources/' + g.group(1))
                elif rel.startswith('__/'):
                    u = ('lib', None)
                else:
                    u = ('tu', rel)
            self._units[path] = u
        return u

    def directory(self, path):
        """The source directory of the object's unit(s): the first path component, the bundle's directory, 'DerivedSources'; None outside WebCore."""
        u = self.unit(path)
        if u[0] == 'tu':
            return u[1].split('/')[0]
        if u[0] == 'bundle':
            return u[1]
        return None

    def members(self, path):
        u = self.unit(path)
        ms = self._members.get(u)
        if ms is None:
            bundle = os.path.join(self.build, 'WebCore/DerivedSources/unified-sources', u[2])
            if not os.path.exists(bundle):
                sys.exit('ERROR: no unified-source bundle %s (the members of %s cannot be resolved)' % (bundle, path))
            ms = set()
            files = self._file_index()
            for line in open(bundle):
                m = re.match(r'#include "([^"]+\.cpp)"', line)
                if not m:
                    continue
                base = os.path.basename(m.group(1))
                found = [k for k in files.get(base, []) if (u[1] == 'root' and '/' not in k) or k.startswith(u[1] + '/')]
                ms.update(found or ['DerivedSources/' + base])
            self._members[u] = ms
        return ms

    def _scan(self, key):
        r = self._scans.get(key)
        if r is None:
            owners, frees = set(), set()
            if key.startswith('DerivedSources/'):
                candidates = [os.path.join(self.build, 'WebCore', key)]
            else:
                candidates = [os.path.join(core, key) for core in self.cores]
            text = ''
            for path in candidates:
                try:
                    text = open(path, errors='replace').read()
                    break
                except OSError:
                    pass
            for line in text.splitlines():
                if not line or line[0] in ' \t#/}{)*':
                    continue
                head = re.split(r'[(=;{]', line, 1)[0]
                owners.update(OWNER_RX.findall(head))
                if '::' not in head:
                    f = FREE_RX.search(line)
                    if f:
                        frees.add(f.group(1))
            r = self._scans[key] = (owners, frees)
        return r

    def lower_crate(self, path, flags, demangled):
        if flags & SHF_GROUP:
            return False
        u = self.unit(path)
        if u[0] == 'tu':
            return u[1] in self.lower
        if u[0] != 'bundle':
            return False
        members = self.members(path)
        if not (members & self.lower):
            return False
        if members <= self.lower:
            return True
        owner, name = owner_of(demangled)
        definers = set()
        for key in members:
            owners, frees = self._scan(key)
            if (owner in owners) if owner else (name in frees):
                definers.add(key)
        return bool(definers) and definers <= self.lower

    def defined_in(self, path, flags, directories):
        """True when the symbol's own definition (not an inline or template instance) is in an object of one of the directories."""
        return not (flags & SHF_GROUP) and self.directory(path) in directories


def main():
    global idx_global
    ap = argparse.ArgumentParser()
    ap.add_argument('--build', required=True)
    ap.add_argument('--src', required=True)
    ap.add_argument('--cache')
    ap.add_argument('--init', action='store_true')
    ap.add_argument('--json')
    ap.add_argument('--list', type=int, default=0)
    ap.add_argument('--archives', default='lib/libWebCore.a,lib/libWTFGTK.a,lib/libPAL.a,lib/libbmalloc.a')
    ap.add_argument('--why', help='print the shortest dependency chain from the roots to the first symbol matching this regex')
    ap.add_argument('--seams', help='regex of symbols the component must NOT reach: repeatedly cut the last edge of the shortest path to one and list the cuts')
    ap.add_argument('--forbid-dirs', default='', help='additional forbidden group_of() directories, comma separated; also enables seam mode')
    ap.add_argument('--group-override', action='append', default=[], metavar='REGEX=DIR', help='attribute matching symbols before directory inference (repeatable, first match wins)')
    ap.add_argument('--breakdown', type=int, default=0, metavar='N', help='boundary mode: also print the N largest source directories and the N largest symbols of the closure above the boundary')
    ap.add_argument('--composition', action='store_true', help='boundary mode: also print how the closure above the boundary splits into the support layer (WTF, PAL, bmalloc, simdutf), the generated name tables and the rest (informational, never a pass criterion)')
    ap.add_argument('--find', action='store_true', help='only list global symbols matching the roots')
    ap.add_argument('--stop', help='seam mode: regex of boundary symbols (a lower crate). They are not traversed; edges into them are '
                    'reported as boundary cuts and not counted as seams')
    ap.add_argument('--stop-dirs', default='', help='seam mode: group_of() directories that are boundary, comma separated')
    ap.add_argument('--stop-units', action='append', default=[], metavar='MANIFEST',
                    help='seam mode: boundary by provenance. A symbol is a lower crate\'s (never traversed, never a seam) when the translation unit that defines it is '
                    'listed in one of these source manifests (one path per line: Source/WebCore/dir/File.cpp or build:WebCore/DerivedSources/File.cpp). '
                    'Decided by the defining object, not by the symbol\'s name; inline functions and template instances are not decided here')
    ap.add_argument('--forbid-object-dirs', default='', help='seam mode: the symbol is forbidden when its definition (not an inline or template instance) is in an object '
                    'of one of these source directories (unified-source bundle UnifiedSource-<dir>-N or a unit under <dir>/), whatever its class: '
                    'a member of a dom class that the engine defines above dom is a seam')
    ap.add_argument('--allow', help='seam mode: regex of symbols that are never forbidden or boundary, whatever --seams, --stop or the '
                    'directory rules say')
    ap.add_argument('roots', nargs='+')
    a = ap.parse_args()

    for override in a.group_override:
        regex, separator, directory = override.rpartition('=')
        if not separator or not regex or not directory:
            ap.error('--group-override requires REGEX=DIR')
        try:
            GROUP_OVERRIDES.append((re.compile(regex), directory))
        except re.error as error:
            ap.error(f'invalid --group-override regex: {error}')

    idx_global = build_dir_index(a.src)
    if a.cache and os.path.exists(a.cache):
        g = pickle.load(open(a.cache, 'rb'))
    else:
        paths = thin_members(a.build, a.archives.split(','))
        print('parsing %d objects...' % len(paths), file=sys.stderr)
        g = parse_objects(paths)
        if a.cache:
            pickle.dump(g, open(a.cache, 'wb'))
    name_list, defs, edges = g['name_list'], g['defs'], g['edges']
    node_size, node_obj, node_name = g['node_size'], g['node_obj'], g['node_name']
    print('graph: %d objects, %d sections, %d global symbols, %.1f MB alloc' % (
        len(g['paths']), len(node_size), len(name_list), node_size.sum() / 1e6), file=sys.stderr)

    # roots by demangled name
    dnames = demangle([name_list[i] for i in defs])
    def_ids = list(defs)
    rx = [re.compile(r) for r in a.roots]
    if a.find:
        for d in dnames:
            if any(r.search(d) for r in rx):
                print(d[:200])
        return
    roots = [defs[i] for i, d in zip(def_ids, dnames) if any(r.search(d) for r in rx)]
    if not roots:
        sys.exit('no roots match')
    if a.why:
        wr = re.compile(a.why)
        targets = {defs[i] for i, d in zip(def_ids, dnames) if wr.search(d)}
        node_def_name = {}
        for i, d in zip(def_ids, dnames):
            node_def_name.setdefault(defs[i], d)
        parent = {r: None for r in roots}
        queue = collections.deque(roots)
        hit = None
        while queue and hit is None:
            n = queue.popleft()
            if n in targets:
                hit = n
                break
            e = edges.get(n)
            if e is None:
                continue
            for r in e.tolist():
                t = r if r >= 0 else defs.get(~r)
                if t is not None and t not in parent:
                    parent[t] = n
                    queue.append(t)
        if hit is None:
            print('no path')
            return
        chain = []
        n = hit
        while n is not None:
            chain.append(n)
            n = parent[n]
        chain.reverse()
        mang = []
        for n in chain:
            nm = node_name[n]
            m2 = re.match(r'\.[a-z.]*?\.?(_Z.*)$', nm)
            mang.append(m2.group(1) if m2 else nm)
        for n, d in zip(chain, demangle(mang)):
            print('  ->', d[:160])
        return
    if a.seams or a.forbid_dirs or a.stop or a.stop_dirs or a.stop_units or a.forbid_object_dirs:
        fr = re.compile(a.seams) if a.seams else None
        forbidden_dirs = {d for d in a.forbid_dirs.split(',') if d}
        # demangled name of every named section (static functions included)
        mang_all, node_ids = [], []
        for n, nm in enumerate(node_name):
            m3 = re.match(r'\.(?:text|rodata|data\.rel\.ro|data|bss|tbss|tdata)\.(?:unlikely\.|hot\.|startup\.)?(_Z.*)$', nm)
            if m3:
                mang_all.append(m3.group(1))
                node_ids.append(n)
        allnames = dict(zip(node_ids, demangle(mang_all)))
        stop_rx = re.compile(a.stop) if a.stop else None
        stop_dirs = {d for d in a.stop_dirs.split(',') if d}
        allow_rx = re.compile(a.allow) if a.allow else None
        prov = Provenance(a.src, a.build, a.stop_units) if (a.stop_units or a.forbid_object_dirs) else None
        object_dirs = {d for d in a.forbid_object_dirs.split(',') if d}
        node_paths, node_flag = g['paths'], g['node_flags']
        boundary_mode = bool(stop_rx or stop_dirs or a.stop_units)
        provenance_stop = 0
        if not (allow_rx or boundary_mode or object_dirs):
            forbidden = {n for n, d in allnames.items() if (fr and fr.search(d)) or group_of(d, idx_global) in forbidden_dirs}
            stopset = set()
        else:
            # --allow wins over everything; the boundary wins over the forbidden set (a lower crate is never a defect).
            forbidden, stopset = set(), set()
            for n, d in allnames.items():
                if allow_rx and allow_rx.search(d):
                    continue
                grp = group_of(d, idx_global)
                if (stop_rx and stop_rx.search(d)) or grp in stop_dirs:
                    forbidden.add(n)
                    stopset.add(n)
                elif a.stop_units and prov.lower_crate(node_paths[int(node_obj[n])], int(node_flag[n]), d):
                    forbidden.add(n)
                    stopset.add(n)
                    provenance_stop += 1
                elif (fr and fr.search(d)) or grp in forbidden_dirs:
                    forbidden.add(n)
                elif object_dirs and prov.defined_in(node_paths[int(node_obj[n])], int(node_flag[n]), object_dirs):
                    forbidden.add(n)
        banned = set()
        seams = []
        while len(seams) < 6000:
            parent = {r: None for r in roots if r not in forbidden}
            queue = collections.deque(parent)
            hit = None
            while queue and hit is None:
                n = queue.popleft()
                e = edges.get(n)
                if e is None:
                    continue
                for r in e.tolist():
                    t = r if r >= 0 else defs.get(~r)
                    if t is None or t in parent or (n, t) in banned:
                        continue
                    if t in forbidden:
                        if t in stopset:
                            continue  # the boundary is never traversed and is not a seam
                        hit = (n, t)
                        break
                    parent[t] = n
                    queue.append(t)
            if hit is None:
                break
            banned.add(hit)
            seams.append(hit)
        # what remains reachable with every seam cut
        seen2 = {r for r in roots if r not in forbidden}
        stack = list(seen2)
        while stack:
            n = stack.pop()
            e = edges.get(n)
            if e is None:
                continue
            for r in e.tolist():
                t = r if r >= 0 else defs.get(~r)
                if t is None or t in seen2 or t in forbidden or (n, t) in banned:
                    continue
                seen2.add(t)
                stack.append(t)
        remaining = int(sum(int(node_size[n]) for n in seen2))
        # Boundary cuts: every edge from the component (all seams cut) into the boundary.
        boundary_cuts = set()
        for n in seen2:
            e = edges.get(n)
            if e is None:
                continue
            for r in e.tolist():
                t = r if r >= 0 else defs.get(~r)
                if t is not None and t in stopset:
                    boundary_cuts.add((n, t))
        boundary_cuts = sorted(boundary_cuts, key=lambda edge: (allnames.get(edge[0], node_name[edge[0]]), allnames.get(edge[1], node_name[edge[1]])))
        print('%d seams cut; component closure with all seams cut: %d sections, %.2f MB (whole engine %.1f MB)' % (
            len(seams), len(seen2), remaining / 1e6, node_size.sum() / 1e6))
        if boundary_mode:
            # The bound is checked with nothing cut: everything reachable without crossing the boundary.
            seen3 = {r for r in roots if r not in stopset}
            stack = list(seen3)
            while stack:
                n = stack.pop()
                e = edges.get(n)
                if e is None:
                    continue
                for r in e.tolist():
                    t = r if r >= 0 else defs.get(~r)
                    if t is None or t in seen3 or t in stopset:
                        continue
                    seen3.add(t)
                    stack.append(t)
            above = int(sum(int(node_size[n]) for n in seen3))
            print('%d boundary cuts; closure above the boundary with no seam cut: %d sections, %.2f MB' % (len(boundary_cuts), len(seen3), above / 1e6))
            if a.stop_units:
                print('boundary by provenance: %d symbols defined by the units of %d lower-crate manifests (%d units); boundary by name: %d symbols' % (
                    provenance_stop, len(a.stop_units), len(prov.lower), len(stopset) - provenance_stop))
            if a.composition:
                support_dirs = {'WTF/wtf', 'WTF', 'bmalloc', 'std', 'WebCore/PAL'}
                support_obj = re.compile(r'^(bmalloc|tagged_bmalloc|jit_|pas_|SIMDUTF|WTFConfig|libpas)')
                names_rx = re.compile(r'(?:^|[ (<:])(?:NodeName|TagName|AttributeName|Namespace|HTMLNames|SVGNames|XLinkNames|XMLNames|XMLNSNames|MathMLNames|QualifiedName|findNoNamespaceNodeName|findHTMLNodeName|findSVGNodeName|findMathMLNodeName)\b')
                for label, members in (('above the boundary with no seam cut', seen3), ('with every seam cut', seen2)):
                    sup = nam = rest = 0
                    for n in members:
                        d = allnames.get(n)
                        size = int(node_size[n])
                        if d is None:
                            if support_obj.match(os.path.basename(str(g['paths'][int(node_obj[n])]))):
                                sup += size
                            else:
                                rest += size
                            continue
                        grp = group_of(d, idx_global)
                        if grp in support_dirs or grp.startswith('?:simdutf'):
                            sup += size
                        elif grp == 'WebCore/platform/names' or names_rx.search(d):
                            nam += size
                        else:
                            rest += size
                    print('composition of the closure %s: support layer %.2f MB, name tables %.2f MB, rest %.2f MB' % (label, sup / 1e6, nam / 1e6, rest / 1e6))
            if a.breakdown:
                for label, members in (('above the boundary with no seam cut', seen3), ('with every seam cut', seen2)):
                    by_dir, by_cls, big, by_obj = collections.Counter(), collections.Counter(), [], collections.Counter()
                    for n in members:
                        d = allnames.get(n)
                        if not d:
                            by_obj[os.path.basename(str(g['paths'][int(node_obj[n])]))] += int(node_size[n])
                        by_dir[group_of(d, idx_global) if d else '(unnamed)'] += int(node_size[n])
                        m5 = re.search(r'(?:^|[ (<])((?:WebCore|WTF|PAL|JSC)::(?:[A-Za-z0-9_]+::)?[A-Za-z0-9_]+)', d or '')
                        by_cls[m5.group(1) if m5 else ('(unnamed)' if not d else '(other)')] += int(node_size[n])
                        big.append((int(node_size[n]), d or node_name[n]))
                    print('closure %s, by source directory:' % label)
                    for k, v in by_dir.most_common(a.breakdown):
                        print('  %-44s %8.1f KB' % (k, v / 1e3))
                    print('closure %s, by class:' % label)
                    for k, v in by_cls.most_common(a.breakdown * 2):
                        print('  %-60s %8.1f KB' % (k, v / 1e3))
                    print('unnamed data of the closure %s, by object file:' % label)
                    for k, v in by_obj.most_common(a.breakdown):
                        print('  %-60s %8.1f KB' % (k, v / 1e3))
                    print('largest sections, closure %s:' % label)
                    for size, nm in sorted(big, reverse=True)[:a.breakdown]:
                        print('  %8.1f KB  %s' % (size / 1e3, nm[:200]))
        by_target = collections.Counter()
        for src, dst in seams:
            by_target[group_of(allnames.get(dst, '?'), build_dir_index.cache if False else idx_global)] += 1
        print('seams by the subsystem they reach into:')
        for k, v in by_target.most_common():
            print('  %-34s %d' % (k, v))
        cls = collections.Counter()
        for src, dst in seams:
            m4 = re.search(r'WebCore::([A-Za-z0-9_]+)', allnames.get(dst, ''))
            cls[m4.group(1) if m4 else allnames.get(dst, '?')[:40]] += 1
        print('foreign classes the component reaches (the interface to create), by number of cut edges:')
        for k, v in cls.most_common(40):
            print('  %-40s %d' % (k, v))
        print('seams (component symbol -> foreign symbol):')
        for src, dst in seams:
            print('  %s  ->  %s' % (allnames.get(src, node_name[src]), allnames.get(dst, node_name[dst])))
        if boundary_mode:
            print('boundary cuts by target directory:')
            for k, v in collections.Counter(group_of(allnames.get(dst, '?'), idx_global) for src, dst in boundary_cuts).most_common():
                print('  %-34s %d' % (k, v))
            print('boundary cuts (component symbol -> boundary symbol):')
            for src, dst in boundary_cuts:
                print('  %s  =>  %s' % (allnames.get(src, node_name[src]), allnames.get(dst, node_name[dst])))
        return
    seen = np.zeros(len(node_size), dtype=bool)
    stack = list(roots)
    unresolved = set()
    pulled_objs = set()
    while stack:
        n = stack.pop()
        if seen[n]:
            continue
        seen[n] = True
        o = int(node_obj[n])
        if a.init and o not in pulled_objs:
            pulled_objs.add(o)
            stack.extend(g['obj_init'].get(o, []))
        e = edges.get(n)
        if e is None:
            continue
        for r in e.tolist():
            if r >= 0:
                if not seen[r]:
                    stack.append(r)
            else:
                nid = ~r
                d = defs.get(nid)
                if d is None:
                    unresolved.add(nid)
                elif not seen[d]:
                    stack.append(d)
    total = int(node_size[seen].sum())
    print('roots: %d symbols; reachable: %d sections, %.2f MB (%.1f%% of %.1f MB)' % (
        len(roots), int(seen.sum()), total / 1e6, 100.0 * total / node_size.sum(), node_size.sum() / 1e6))

    # group by source directory using section names (.text.<mangled>) demangled
    idx = build_dir_index(a.src)
    reached = np.nonzero(seen)[0]
    mang = []
    keep = []
    for n in reached.tolist():
        nm = node_name[n]
        m = re.match(r'\.(?:text|rodata|data\.rel\.ro|data|bss|tbss|tdata)\.(?:unlikely\.|hot\.|startup\.)?(_Z.*)$', nm)
        if m:
            mang.append(m.group(1))
            keep.append(n)
    dem = dict(zip(keep, demangle(mang)))
    by_group = collections.Counter()
    by_group_n = collections.Counter()
    for n in reached.tolist():
        gname = group_of(dem[n], idx) if n in dem else '(unnamed data)'
        by_group[gname] += int(node_size[n])
        by_group_n[gname] += 1
    print('by source directory:')
    for k, v in by_group.most_common(a.list or 40):
        print('  %-44s %8.1f KB  %6d sections' % (k, v / 1e3, by_group_n[k]))

    ext = collections.Counter()
    for nid in unresolved:
        n = name_list[nid]
        ext[re.sub(r'^(_ZN?[0-9]*)?', '', n)[:0] or ('icu' if n.startswith(('u_', 'ubrk_', 'ucal_', 'unorm', 'uloc_', 'ucol_', 'utext', 'ucnv', 'uset', 'ures', 'uidna', 'udat', 'unum', 'uscript', 'ucpmap', 'umutablecptrie', 'ucptrie', 'uchar', 'uspoof', 'ulist', 'upv', 'usprep')) or n.startswith('_ZN6icu') else 'hb' if n.startswith('hb_') else 'freetype' if n.startswith('FT_') else 'fontconfig' if n.startswith('Fc') else 'xml' if n.startswith(('xml', 'html')) else 'png/jpeg/webp' if n.startswith(('png_', 'jpeg_', 'WebP', 'jpeg')) else 'skia/c++' if n.startswith(('_ZN2sk', '_ZNK2sk', '_ZN3SkS', 'Sk')) else 'glib/gio' if n.startswith(('g_', 'G')) else 'libc/libstdc++/other')] += 1
    print('external (unresolved) symbols: %d' % len(unresolved))
    for k, v in ext.most_common():
        print('  %-22s %d' % (k, v))
    if a.json:
        json.dump({'roots': a.roots, 'bytes': total, 'sections': int(seen.sum()),
                   'by_group': dict(by_group), 'external': sorted(name_list[i] for i in unresolved)}, open(a.json, 'w'), indent=1)


main()
