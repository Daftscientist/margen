#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""The core crates do not depend on an operating system: what the engine needs from outside comes from margen-platform.

Every crate under crates/ is a core crate, except the host adapters (crates/hosts/, crates/adapters/) and the tools that never become
part of a program: margen-build (build time), margen-bindgen (a code generator), and engine-tests and leaf-compare
(test harnesses).
In a core crate this check counts, per file:

  C and C++ (native/: the files of sources.txt and every header they include, found by path; a crate with no
  sources.txt, margen-skia, has all its files scanned)
    os-header     #include of an operating-system or desktop-library header: POSIX (<pthread.h>, <unistd.h>,
                  <sys/...>, ...), Windows (<windows.h>, ...), Apple (<mach/...>, <dispatch/...>, ...), Linux
                  (<linux/...>), GLib (<glib.h>, <gio/...>) and fontconfig
    std-hosted    use of a C++ standard-library facility that needs an operating system: threads, mutexes,
                  condition variables, std::call_once, the system clocks, files and streams, environment and
                  process functions, std::random_device; and #include of their headers (<thread>, <mutex>, ...)
    os-cfg        a preprocessor condition on the operating system or desktop port: OS(...), PLATFORM(...),
                  _WIN32, __linux__, __APPLE__, __unix__ and the like
  Rust (src/; build scripts and tests run on the build machine and may use std)
    std           a path through std:: or `extern crate std`
    not-no-std    src/lib.rs without #![no_std]
    os-cfg        cfg(...) on target_os, target_family, target_vendor, target_env, unix or windows
  Cargo.toml
    host-dependency  a dependency on a host adapter (crates/hosts/...). The one allowed edge is margen-wtf's
                  optional margen-host-std behind its `std-host` feature, which a no-OS build turns off.

C++ that only compiles without margen-platform is not counted: the branches after an `#if USE(MARGEN_PLATFORM)`
branch, and a branch whose condition includes `!USE(MARGEN_PLATFORM)` or `USE(PTHREADS)` (WTF defines neither
with margen-platform).

margen-platform itself must have none of these. For the other core crates the counts are a ratchet, recorded in
scripts/core-portable-baseline.tsv (path, kind, count): the check fails when a count rises above its baseline (new OS
use) and when one falls below it (progress the baseline must record: run --update and commit the lower numbers).
The baseline only goes down; docs/STUBS.md lists what is left.

Usage: check-core-portable.py [--root DIR]   check the tree at DIR (default: this repository)
       check-core-portable.py --update        rewrite the baseline from the tree (refused if a count rose)
       check-core-portable.py --summary       print the counts per crate and kind
       check-core-portable.py --selftest      check the scanner on small examples
"""
import argparse
import collections
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASELINE = Path('scripts/core-portable-baseline.tsv')

# Crates that are not part of a program: build-time helpers, generators and test harnesses.
TOOLS = {'margen-build', 'margen-bindgen', 'engine-tests', 'leaf-compare', 'margen-docgen'}
# Core crates held to zero from the start.
STRICT = {'margen-platform'}
# The one dependency of a core crate on a host adapter: (crate, dependency).
ALLOWED_HOST_DEPENDENCIES = {('margen-wtf', 'margen-host-std')}

C_SUFFIXES = {'.c', '.cc', '.cpp', '.h', '.hh', '.hpp', '.inc', '.ipp'}
HEADER_SUFFIXES = {'.h', '.hh', '.hpp', '.inc', '.ipp'}

OS_HEADERS = re.compile(r'''
    ^(?:pthread|pthread_np|unistd|fcntl|dlfcn|signal|sched|semaphore|dirent|pwd|grp|termios|netdb|poll|syslog|langinfo
       |execinfo|spawn|libgen|fnmatch|glob|ifaddrs|sysexits|ucontext|err|malloc_np|pthread/[^>]*
       |sys/[^>]*|netinet/[^>]*|arpa/[^>]*|linux/[^>]*|asm/[^>]*|android/[^>]*|zircon/[^>]*|lib/zx/[^>]*
       |windows|winsock2?|ws2tcpip|wincrypt|winternl|shlobj|shlwapi|objbase|versionhelpers|psapi|dbghelp|io|direct
       |process|tlhelp32|processthreadsapi|synchapi|sysinfoapi|bcrypt|ntstatus
       |mach/[^>]*|mach-o/[^>]*|dispatch/[^>]*|os/[^>]*|libkern/[^>]*|malloc/[^>]*|CoreFoundation/[^>]*
       |Foundation/[^>]*|CoreText/[^>]*|ApplicationServices/[^>]*|Security/[^>]*|IOKit/[^>]*|sys
       |glib|glib-object|glib/[^>]*|gio/[^>]*|gobject/[^>]*|gmodule|fontconfig/[^>]*)\.h$
''', re.X)
HOSTED_STD_HEADERS = {'thread', 'mutex', 'shared_mutex', 'condition_variable', 'future', 'semaphore', 'barrier',
                      'latch', 'stop_token', 'filesystem', 'fstream', 'iostream', 'random_device'}
HOSTED_STD = re.compile(r'''
    \bstd::(?:
        thread\b|jthread\b|this_thread\b|mutex\b|recursive_mutex\b|timed_mutex\b|recursive_timed_mutex\b
       |shared_mutex\b|shared_timed_mutex\b|condition_variable(?:_any)?\b|call_once\b|once_flag\b|async\b
       |future\b|shared_future\b|promise\b|packaged_task\b|counting_semaphore\b|binary_semaphore\b|barrier\b|latch\b
       |chrono::(?:system_clock|steady_clock|high_resolution_clock|utc_clock|file_clock)\b
       |filesystem\b|[io]?fstream\b|filebuf\b|cin\b|cout\b|cerr\b|clog\b|wcout\b|wcerr\b
       |getenv\b|setenv\b|system\b|fopen\b|freopen\b|tmpfile\b|tmpnam\b|random_device\b
       |quick_exit\b|at_quick_exit\b|clock\b|time\b|localtime\b|gmtime\b|mktime\b
    )''', re.X)
OS_CFG = re.compile(r'''
    \b(?:OS|PLATFORM)\s*\(
   |\b(?:_WIN32|_WIN64|WIN32|_MSC_VER|__linux__|__linux|__gnu_linux__|__APPLE__|__MACH__|__unix__|__unix|__ANDROID__
       |__FreeBSD__|__NetBSD__|__OpenBSD__|__DragonFly__|__HAIKU__|__Fuchsia__|__QNX__|__QNXNTO__|__sun|__CYGWIN__
       |__MINGW32__|__MINGW64__|__EMSCRIPTEN__|TARGET_OS_[A-Z_]+|SK_BUILD_FOR_[A-Z_]+)\b
''', re.X)
RUST_STD = re.compile(r'(?<![\w:])(?:::)?std::|\bextern\s+crate\s+std\b')
RUST_CFG = re.compile(r'\bcfg(?:_attr)?\s*\(')
RUST_OS_KEY = re.compile(r'\b(?:target_os|target_family|target_vendor|target_env|unix|windows)\b')
INCLUDE = re.compile(r'^\s*#\s*(?:include|import)\s*([<"])([^>"]+)[>"]')
DIRECTIVE = re.compile(r'^\s*#\s*(if|ifdef|ifndef|elif|elifdef|elifndef|else|endif)\b(.*)$')
MARGEN_ON = re.compile(r'^\s*\(?\s*(?:USE\s*\(\s*MARGEN_PLATFORM\s*\)|defined\s*\(?\s*USE_MARGEN_PLATFORM\s*\)?(?:\s*&&\s*USE_MARGEN_PLATFORM)?)\s*\)?\s*$')
# Conjuncts that are false when WTF uses margen-platform.
MARGEN_FALSE = [
    re.compile(r'^!\s*USE\s*\(\s*MARGEN_PLATFORM\s*\)$'),
    re.compile(r'^!\s*\(\s*defined\s*\(?\s*USE_MARGEN_PLATFORM\s*\)?\s*&&\s*USE_MARGEN_PLATFORM\s*\)$'),
    re.compile(r'^USE\s*\(\s*PTHREADS\s*\)$'),
]


COMMENT_OR_LITERAL = re.compile(r"""//[^\n]*|/\*.*?(?:\*/|\Z)|"(?:\\.|[^"\\\n])*"?|'(?:\\.|[^'\\\n])'""", re.S)


NOT_NEWLINE = re.compile(r'[^\n]')


def strip_comments(text, rust=False):
    """The text with comments blanked (newlines kept, so line numbers stay) and string and character literals emptied."""
    def blank(m):
        token = m.group(0)
        if token.startswith('/'):
            return ' ' * len(token) if '\n' not in token else NOT_NEWLINE.sub(' ', token)
        return token[0] * 2
    return COMMENT_OR_LITERAL.sub(blank, text)


def conjuncts(condition):
    """Top-level `&&` parts of a preprocessor condition, outer parentheses removed."""
    condition = condition.strip()
    while condition.startswith('(') and condition.endswith(')') and balanced(condition[1:-1]):
        condition = condition[1:-1].strip()
    parts, depth, start = [], 0, 0
    for i, ch in enumerate(condition):
        if ch == '(':
            depth += 1
        elif ch == ')':
            depth -= 1
        elif depth == 0 and condition.startswith('&&', i):
            parts.append(condition[start:i].strip())
            start = i + 2
    parts.append(condition[start:].strip())
    return [p for p in parts if p]


def balanced(text):
    depth = 0
    for ch in text:
        depth += ch == '('
        depth -= ch == ')'
        if depth < 0:
            return False
    return depth == 0


def classify(condition):
    """'on' when the condition holds with margen-platform, 'off' when it cannot, None when it depends on more."""
    if MARGEN_ON.match(condition.strip()):
        return 'on'
    if any(pattern.match(part) for part in conjuncts(condition) for pattern in MARGEN_FALSE):
        return 'off'
    return None


def live_lines(text):
    """For each line, whether it is compiled with margen-platform (False only where that is certain)."""
    live = []
    # One frame per open #if: whether the enclosing code is live, whether a branch so far is certainly taken, and
    # whether the current branch is live.
    stack = []
    lines = text.split('\n')
    i = 0
    while i < len(lines):
        line = lines[i]
        # A directive continued over several lines is one condition.
        count = 1
        while line.endswith('\\') and i + count < len(lines):
            line = line[:-1] + ' ' + lines[i + count]
            count += 1
        enclosing = stack[-1][2] if stack else True
        m = DIRECTIVE.match(line) if '#' in line else None
        if not m:
            live.extend([enclosing] * count)
            i += count
            continue
        kind, condition = m.group(1), m.group(2).strip()
        if kind in ('if', 'ifdef', 'ifndef'):
            state = classify(condition) if kind == 'if' else None
            stack.append([enclosing, state == 'on', enclosing and state != 'off'])
            live.extend([enclosing and state is None] * count)
        elif kind in ('elif', 'elifdef', 'elifndef') and stack:
            frame = stack[-1]
            state = classify(condition) if kind == 'elif' else None
            reachable = frame[0] and not frame[1]
            frame[2] = reachable and state != 'off'
            frame[1] = frame[1] or state == 'on'
            live.extend([reachable and state is None] * count)
        elif kind == 'else' and stack:
            frame = stack[-1]
            frame[2] = frame[0] and not frame[1]
            live.extend([frame[2]] * count)
        elif kind == 'endif' and stack:
            stack.pop()
            live.extend([enclosing] * count)
        else:
            live.extend([enclosing] * count)
        i += count
    return live


def scan_c(text):
    """Counts per kind in one C or C++ file."""
    counts = collections.Counter()
    clean = strip_comments(text)
    raw_lines = text.split('\n')
    for number, (line, live) in enumerate(zip(clean.split('\n'), live_lines(clean))):
        if not live:
            continue
        directive = '#' in line
        m = INCLUDE.match(raw_lines[number]) if directive and number < len(raw_lines) else None
        if m:
            name = m.group(2).strip()
            if m.group(1) == '<' and OS_HEADERS.match(name):
                counts['os-header'] += 1
            elif m.group(1) == '<' and name in HOSTED_STD_HEADERS:
                counts['std-hosted'] += 1
            continue
        d = DIRECTIVE.match(line) if directive else None
        if d:
            if d.group(1) not in ('else', 'endif') and OS_CFG.search(line):
                counts['os-cfg'] += 1
            continue
        if 'std::' in line:
            counts['std-hosted'] += len(HOSTED_STD.findall(line))
    return counts


def scan_rust(text, is_lib_root):
    counts = collections.Counter()
    clean = strip_comments(text, rust=True)
    for line in clean.split('\n'):
        counts['std'] += len(RUST_STD.findall(line))
    for m in RUST_CFG.finditer(clean):
        # The whole predicate, to its closing parenthesis (string literals are already empty).
        depth, end = 1, m.end()
        while end < len(clean) and depth:
            depth += {'(': 1, ')': -1}.get(clean[end], 0)
            end += 1
        if RUST_OS_KEY.search(clean[m.end():end]):
            counts['os-cfg'] += 1
    if is_lib_root and not re.search(r'#!\[\s*(?:no_std|cfg_attr\s*\([^]]*\bno_std\b)', clean):
        counts['not-no-std'] += 1
    return counts


def crates(root):
    """Every crate directory with a Cargo.toml under crates/, by package name."""
    found = {}
    for manifest in sorted((root / 'crates').glob('**/Cargo.toml')):
        if 'target' in manifest.parts or 'native' in manifest.relative_to(root).parts:
            continue
        m = re.search(r'^\s*name\s*=\s*"([^"]+)"', manifest.read_text(), re.M)
        if m:
            found[m.group(1)] = manifest.parent
    return found


def is_core(root, name, directory):
    # Host adapters (crates/hosts/) and file, network and window adapters (crates/adapters/) are host-side by design.
    return name not in TOOLS and not {'hosts', 'adapters'} & set(directory.relative_to(root / 'crates').parts)


class Index:
    """The C and C++ files under every crate's native/, found by the end of their path, for include resolution."""

    def __init__(self, root, crate_dirs):
        self.by_name = collections.defaultdict(list)
        for directory in crate_dirs:
            native = directory / 'native'
            if native.is_dir():
                for path in native.rglob('*'):
                    if path.suffix in C_SUFFIXES and path.is_file():
                        self.by_name[path.name].append(path)

    def resolve(self, including, name):
        """The files an include of `name` from `including` may mean: next to it first, then any file whose path ends
        with `name` (over-approximating keeps the check on the safe side)."""
        local = including.parent / name
        if local.is_file():
            return [local.resolve()]
        tail = '/' + name.lstrip('./')
        return [p for p in self.by_name.get(Path(name).name, []) if str(p).endswith(tail)]


def native_files(directory, index):
    """The crate's compiled files and every header of the crate they include, directly or not."""
    native = directory / 'native'
    if not native.is_dir():
        return []
    sources = native / 'sources.txt'
    if not sources.is_file():
        return sorted(p for p in native.rglob('*') if p.suffix in C_SUFFIXES and p.is_file())
    todo = [directory / line.strip() for line in sources.read_text().splitlines() if line.strip()]
    todo += sorted(p for p in (directory / 'shim').rglob('*') if p.suffix in C_SUFFIXES) if (directory / 'shim').is_dir() else []
    todo += sorted(p for p in (directory / 'src').rglob('*') if p.suffix in C_SUFFIXES) if (directory / 'src').is_dir() else []
    seen = set()
    native_prefix = str(native.resolve()) + '/'
    while todo:
        path = todo.pop().resolve()
        if path in seen or not path.is_file():
            continue
        seen.add(path)
        for line in path.read_text(errors='replace').splitlines():
            m = INCLUDE.match(line)
            if m:
                for target in index.resolve(path, m.group(2).strip()):
                    if target not in seen and str(target).startswith(native_prefix):
                        todo.append(target)
    return sorted(seen)


def scan_tree(root):
    """{(path, kind): count} for every core crate, and {crate: directory}."""
    root = root.resolve()
    all_crates = {name: d.resolve() for name, d in crates(root).items()}
    core = {name: d for name, d in all_crates.items() if is_core(root, name, d)}
    index = Index(root, core.values())
    counts = {}

    def add(path, found):
        for kind, count in found.items():
            if count:
                counts[(path.relative_to(root).as_posix(), kind)] = count

    for name, directory in sorted(core.items()):
        for path in native_files(directory, index):
            add(path, scan_c(path.read_text(errors='replace')))
        if (directory / 'shim').is_dir() and not (directory / 'native').is_dir():
            for path in sorted((directory / 'shim').rglob('*')):
                if path.suffix in C_SUFFIXES:
                    add(path, scan_c(path.read_text(errors='replace')))
        src = directory / 'src'
        if src.is_dir():
            for path in sorted(src.rglob('*.rs')):
                add(path, scan_rust(path.read_text(errors='replace'), path == src / 'lib.rs'))
        manifest = directory / 'Cargo.toml'
        hosts = root / 'crates' / 'hosts'
        host_deps = 0
        for dependency, rel in re.findall(r'^\s*([\w-]+)\s*=\s*\{[^}]*\bpath\s*=\s*"([^"]+)"', manifest.read_text(), re.M):
            target = (directory / rel).resolve()
            if hosts in target.parents and (name, dependency) not in ALLOWED_HOST_DEPENDENCIES:
                host_deps += 1
        add(manifest, {'host-dependency': host_deps})
    return counts, core


def read_baseline(path):
    baseline = {}
    if path.is_file():
        for line in path.read_text().splitlines():
            if not line or line.startswith('#') or line.startswith('path\t'):
                continue
            file, kind, count = line.split('\t')
            baseline[(file, kind)] = int(count)
    return baseline


def write_baseline(path, counts):
    lines = ['# Operating-system use left in the core crates: scripts/check-core-portable.py. Lower only, with --update.',
             'path\tkind\tcount']
    lines += [f'{file}\t{kind}\t{count}' for (file, kind), count in sorted(counts.items())]
    path.write_text('\n'.join(lines) + '\n')


def crate_of(path, core, root):
    # The deepest crate directory that holds the path (crate directories do not nest, but be exact anyway).
    best = '?', ''
    for name, directory in core.items():
        prefix = directory.relative_to(root).as_posix() + '/'
        if path.startswith(prefix) and len(prefix) > len(best[1]):
            best = name, prefix
    return best[0]


def check(root, update=False, summary=False):
    root = root.resolve()
    counts, core = scan_tree(root)
    baseline_path = root / BASELINE
    baseline = read_baseline(baseline_path)
    problems = []
    # Never recorded: anything in margen-platform, and a core crate depending on a host adapter.
    strict = {key: count for key, count in counts.items()
              if crate_of(key[0], core, root) in STRICT or key[1] == 'host-dependency'}
    for (file, kind), count in sorted(strict.items()):
        if kind == 'host-dependency':
            problems.append(f'{file}: depends on a host adapter; a core crate takes what it needs from margen-platform')
        else:
            problems.append(f'{file}: {count} x {kind} in {crate_of(file, core, root)}, which must have none')
    ratcheted = {key: count for key, count in counts.items() if key not in strict}
    rose = [(key, baseline.get(key, 0), count) for key, count in sorted(ratcheted.items()) if count > baseline.get(key, 0)]
    fell = [(key, was, ratcheted.get(key, 0)) for key, was in sorted(baseline.items()) if ratcheted.get(key, 0) < was]
    for (file, kind), was, now in rose:
        problems.append(f'{file}: {kind} rose from {was} to {now}; use margen-platform instead (docs/ARCHITECTURE.md)')
    if summary:
        per = collections.Counter()
        for (file, kind), count in counts.items():
            per[(crate_of(file, core, root), kind)] += count
        for (crate, kind), count in sorted(per.items()):
            print(f'{crate}\t{kind}\t{count}')
    if update:
        if not baseline_path.is_file():
            # The start of the ratchet: everything there is now is recorded, except what is never allowed.
            rose = []
            problems = [p for p in problems if 'rose from' not in p]
        if problems:
            print('\n'.join(problems))
            print('check-core-portable: not updating the baseline while counts rose', file=sys.stderr)
            return 1
        write_baseline(baseline_path, ratcheted)
        print(f'check-core-portable: baseline rewritten ({sum(ratcheted.values())} occurrences in {len({f for f, _ in ratcheted})} files)')
        return 0
    for (file, kind), was, now in fell:
        problems.append(f'{file}: {kind} fell from {was} to {now}; lower the baseline: scripts/check-core-portable.py --update')
    if problems:
        print('\n'.join(problems))
        print(f'check-core-portable: {len(problems)} problem(s)', file=sys.stderr)
        return 1
    print(f'check-core-portable: ok ({len(core)} core crates; {sum(ratcheted.values())} recorded occurrences left, '
          f'{sum(1 for c in core if c in STRICT)} crate(s) at zero by rule)')
    return 0


def selftest():
    failures = []

    def expect(label, got, want):
        got = {key: count for key, count in got.items() if count}
        if got != want:
            failures.append(f'{label}: got {dict(got)}, want {want}')

    expect('os header and cfg', scan_c('#include <pthread.h>\n#if OS(LINUX)\nint x;\n#endif\n'), {'os-header': 1, 'os-cfg': 1})
    expect('hosted std', scan_c('#include <mutex>\nstd::mutex m; std::call_once(f, g); std::string s;\n'), {'std-hosted': 3})
    expect('comments and strings', scan_c('// std::mutex\n/* #include <unistd.h>\n */ const char* s = "std::thread";\n'), {})
    expect('margen branch first', scan_c('#if USE(MARGEN_PLATFORM)\n#include <margen/platform.h>\n#elif OS(DARWIN)\n#include <pthread.h>\n#else\nstd::mutex m;\n#endif\n'), {})
    expect('not margen', scan_c('#if OS(UNIX) && !USE(MARGEN_PLATFORM)\n#include <pthread.h>\n#endif\n'), {})
    expect('else of not margen', scan_c('#if !USE(MARGEN_PLATFORM)\nstd::mutex a;\n#else\nstd::thread t;\n#endif\n'), {'std-hosted': 1})
    expect('pthreads are off', scan_c('#if USE(PTHREADS)\n#include <pthread.h>\n#elif OS(WINDOWS)\n#include <windows.h>\n#endif\n'), {'os-header': 1, 'os-cfg': 1})
    expect('nested', scan_c('#if OS(LINUX)\n#if USE(MARGEN_PLATFORM)\nint a;\n#else\n#include <unistd.h>\n#endif\n#endif\n'), {'os-cfg': 1})
    expect('continued directive', scan_c('#if defined(FOO) \\\n    && !USE(MARGEN_PLATFORM)\n#include <unistd.h>\n#endif\n'), {})
    expect('rust std', scan_rust('use std::sync::Mutex;\nfn f() { ::std::process::exit(0) }\n// std::x\nlet s = "std::y";\n', False), {'std': 2})
    expect('rust no_std', scan_rust('#![no_std]\nextern crate alloc;\nuse core::ffi::c_void;\n', True), {})
    expect('rust missing no_std', scan_rust('pub fn f() {}\n', True), {'not-no-std': 1})
    expect('rust os cfg', scan_rust('#[cfg(target_os = "linux")]\nfn a() {}\n#[cfg(all(unix, feature = "x"))]\nfn b() {}\n#[cfg(feature = "unix")]\nfn c() {}\n', False), {'os-cfg': 2})

    # A tree: a strict crate, a ratcheted crate, a host and a tool.
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)

        def crate(path, name, files, deps=''):
            d = root / 'crates' / path
            (d / 'src').mkdir(parents=True)
            (d / 'Cargo.toml').write_text(f'[package]\nname = "{name}"\n\n[dependencies]\n{deps}')
            for rel, text in files.items():
                (d / rel).parent.mkdir(parents=True, exist_ok=True)
                (d / rel).write_text(text)

        crate('internal/margen-platform', 'margen-platform', {'src/lib.rs': '#![no_std]\n'})
        crate('internal/margen-wtf', 'margen-wtf', {
            'src/lib.rs': '#![no_std]\n',
            'native/sources.txt': 'native/Source/a.cpp\n',
            'native/Source/a.cpp': '#include "b.h"\nint a;\n',
            'native/Source/b.h': '#include <unistd.h>\n',
            'native/Source/unused.h': '#include <windows.h>\n',
        }, 'margen-host-std = { path = "../../hosts/margen-host-std", optional = true }\n')
        crate('cssparse', 'cssparse', {'src/lib.rs': '#![no_std]\n'})
        crate('hosts/margen-host-std', 'margen-host-std', {'src/lib.rs': 'use std::thread;\n'})
        crate('hosts/margen-host-test', 'margen-host-test', {'src/lib.rs': '#![no_std]\n'})
        crate('internal/margen-build', 'margen-build', {'src/lib.rs': 'use std::fs;\n'})
        (root / 'scripts').mkdir()

        counts, core = scan_tree(root)
        expect('tree scan', counts, {('crates/internal/margen-wtf/native/Source/b.h', 'os-header'): 1})
        if sorted(core) != ['cssparse', 'margen-platform', 'margen-wtf']:
            failures.append(f'core crates: {sorted(core)}')
        wtf = root / 'crates/internal/margen-wtf'
        quiet = open('/dev/null', 'w')
        stdout, sys.stdout = sys.stdout, quiet
        stderr, sys.stderr = sys.stderr, quiet
        try:
            results = [check(root)]                                      # no baseline: the header is new
            results.append(check(root, update=True))                     # the first update records it
            results.append(check(root))                                  # clean
            (wtf / 'native/Source/b.h').write_text('int b;\n')
            results.append(check(root))                                  # improved: the baseline must be lowered
            results.append(check(root, update=True))
            results.append(check(root))
            (wtf / 'native/Source/a.cpp').write_text('#include <sys/mman.h>\n')
            results.append(check(root))                                  # new use fails
            results.append(check(root, update=True))                     # and the baseline cannot absorb it
            (wtf / 'native/Source/a.cpp').write_text('int a;\n')
            platform_file = root / 'crates/internal/margen-platform/src/thread.rs'
            platform_file.write_text('use std::thread;\n')
            results.append(check(root))                                  # margen-platform may have none
            results.append(check(root, update=True))
            platform_file.write_text('use core::cell::Cell;\n')
            manifest = root / 'crates/cssparse/Cargo.toml'
            manifest.write_text(manifest.read_text() + 'margen-host-test = { path = "../hosts/margen-host-test" }\n')
            results.append(check(root))                                  # nor may a core crate need a host
            results.append(check(root, update=True))
            manifest.write_text(manifest.read_text().replace('margen-host-test', 'margen-wtf').replace('../hosts/margen-wtf', '../internal/margen-wtf'))
            results.append(check(root))                                  # a core dependency is fine (and margen-wtf's std-host edge passed throughout)
        finally:
            sys.stdout, sys.stderr = stdout, stderr
            quiet.close()
        if results != [1, 0, 0, 1, 0, 0, 1, 1, 1, 1, 1, 1, 0]:
            failures.append(f'ratchet: {results}')

    if failures:
        print('\n'.join(failures))
        print(f'check-core-portable --selftest: {len(failures)} failure(s)', file=sys.stderr)
        return 1
    print('check-core-portable --selftest: ok')
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--root', type=Path, default=ROOT)
    parser.add_argument('--update', action='store_true')
    parser.add_argument('--summary', action='store_true')
    parser.add_argument('--selftest', action='store_true')
    args = parser.parse_args()
    if args.selftest:
        return selftest()
    return check(args.root, update=args.update, summary=args.summary)


if __name__ == '__main__':
    sys.exit(main())
