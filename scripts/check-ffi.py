#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""The C header is the one declaration of each function between a crate's Rust and its C++.

Every crate with native code declares the C functions its Rust calls in crates/<crate>/include/margen/<name>.h (and any
further header its build.rs names with Ffi::header). Its C++ includes that header, so clang checks each definition
against the declaration, and its build.rs generates the Rust declarations from it with margen_build::Ffi (bindgen).
Nothing is declared a second time by hand, so the two sides cannot drift apart.

Fails (exit 1) when
  - a crate's src/ has an `extern "C" { ... }` (or `extern { ... }`) block: Rust declarations come from the header,
  - a crate FFI header uses `void*` other than as the context or user data passed back to a callback (`context`,
    `user_data`) or in margen-abi's type-erased release functions: handles are typed opaque structs,
  - a C++ file of a crate that defines C functions does not include one of the crate's headers, or lacks the
    `#pragma clang diagnostic error "-Wmissing-prototypes"` that makes a definition without a declaration an error,
  - a C++ file declares a C function by hand (`extern "C" int f(...);`) instead of including the header that declares it,
  - a function declared in a crate's FFI header is defined in none of the crate's C++ files,
  - a crate whose C++ defines C functions does not generate its declarations (no margen_build::Ffi in build.rs), or its
    src/ does not include the generated ffi.rs.
Test code (tests/) may declare fixture functions of its own; it is not checked.

Usage: check-ffi.py [--root DIR]   check the tree at DIR (default: this repository)
       check-ffi.py --selftest     build a temporary tree per failure class and assert each fails
"""
import argparse
from pathlib import Path
import re
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
PRAGMA = '#pragma clang diagnostic error "-Wmissing-prototypes"'
GENERATED_INCLUDE = 'include!(concat!(env!("OUT_DIR"), "/ffi.rs"))'
# `void*` parameter names allowed in a header: the opaque value a callback gets back.
CALLBACK_DATA = {'context', 'user_data'}
# Declarations whose `void*` is deliberately type-erased: margen-abi releases a handle of any type later, through the
# release function given with it.
TYPE_ERASED = {('abi.h', 'margen_release_fn'), ('abi.h', 'margen_release_later')}

RUST_EXTERN_BLOCK = re.compile(r'^\s*(?:pub(?:\([^)]*\))?\s+)?(?:unsafe\s+)?extern\s*(?:"C"\s*)?\{', re.M)
CXX_EXTERN_DECLARATION = re.compile(r'^\s*extern\s+"C"\s+(?!\{)[^;{]*\([^;{]*\)\s*;', re.M)
FFI_NEW = re.compile(r'Ffi::new\(\s*"([^"]+)"\s*\)')
FFI_HEADER = re.compile(r'\.header\(\s*"([^"]+)"\s*\)')


def crates(root):
    """Every crate directory under crates/ (crates/<name>, crates/support/<name>, crates/internal/<name>)."""
    found = []
    for group in [root / 'crates', root / 'crates' / 'support', root / 'crates' / 'internal']:
        if group.is_dir():
            found.extend(p for p in group.iterdir() if (p / 'Cargo.toml').is_file())
    return sorted(found, key=lambda p: p.name)


def strip_c_comments(text):
    return re.sub(r'//[^\n]*', '', re.sub(r'/\*.*?\*/', '', text, flags=re.S))


def rust_files(crate):
    src = crate / 'src'
    return sorted(src.rglob('*.rs')) if src.is_dir() else []


def cxx_files(crate):
    """The crate's own C++ around the engine code: shim/, cxx/, src/, native/Source/WebCore/margen/ and native/Source/Margen/."""
    dirs = [crate / 'shim', crate / 'cxx', crate / 'src', crate / 'native' / 'Source' / 'WebCore' / 'margen',
            crate / 'native' / 'Source' / 'Margen']
    return sorted(p for d in dirs if d.is_dir() for p in d.rglob('*') if p.suffix in ('.cpp', '.cc', '.mm'))


def ffi_headers(crate):
    """The headers the crate's build.rs generates its Rust declarations from, or None when it uses no Ffi."""
    build = crate / 'build.rs'
    text = build.read_text() if build.is_file() else ''
    names = FFI_NEW.findall(text)
    if not names:
        return None
    files = [f'{n}.h' for n in names] + FFI_HEADER.findall(text)
    return [crate / 'include' / 'margen' / f for f in files]


def defines_c_functions(text):
    return re.search(r'extern\s+"C"\s*\{', text) is not None


def declared_functions(header_text):
    """The functions a C header declares, by name (not its inline helper functions, macros or function pointer types)."""
    code = strip_c_comments(header_text)
    code = re.sub(r'^\s*#(?:[^\n]*\\\n)*[^\n]*$', '', code, flags=re.M)
    code = re.sub(r'extern\s+"C"\s*\{', '', code)
    # A macro that expands to declarations (margen-abi's MARGEN_DEFINE_OPTIONAL(...)) declares no function.
    code = re.sub(r'^\s*[A-Z][A-Z0-9_]*\([^\n]*\)\s*$', ';', code, flags=re.M)
    while True:
        # Innermost blocks first: a function body ends its statement; a struct or enum body is left out of it.
        reduced = re.sub(r'\)\s*\{[^{}]*\}', ');', code)
        reduced = re.sub(r'\{[^{}]*\}', '', reduced)
        if reduced == code:
            break
        code = reduced
    names = []
    for statement in code.replace('}', ';').split(';'):
        statement = statement.strip()
        if not statement or '(' not in statement or re.search(r'\b(?:typedef|static)\b', statement):
            continue
        # The declared name is the identifier right before the first parenthesis (not a function pointer `(*name)`).
        m = re.search(r'([A-Za-z_]\w*)\s*\(', statement)
        if m:
            names.append(m.group(1))
    return names


def void_pointer_errors(header):
    errors = []
    code = strip_c_comments(header.read_text())
    for statement in re.split(r'[;{}]', code):
        for m in re.finditer(r'\bvoid\s*\*\s*(?!\))(\w*)', statement):
            name = m.group(1)
            if name in CALLBACK_DATA:
                continue
            declared = re.findall(r'\bmargen_\w+', statement)
            if any((header.name, d) in TYPE_ERASED for d in declared):
                continue
            where = ' '.join(statement.split())
            errors.append(f'{header}: void* in "{where}": use a typed opaque handle (only callback context and user data are void*)')
    return errors


def check(root):
    errors = []
    for crate in crates(root):
        for path in rust_files(crate):
            for m in RUST_EXTERN_BLOCK.finditer(path.read_text()):
                line = path.read_text()[:m.start()].count('\n') + 1
                errors.append(f'{path}:{line}: hand-written extern block: declare the functions in the crate header and '
                              'generate the Rust declarations with margen_build::Ffi')
        headers = ffi_headers(crate)
        sources = {p: p.read_text() for p in cxx_files(crate)}
        defining = [p for p, text in sources.items() if defines_c_functions(text)]
        for path, text in sources.items():
            for m in CXX_EXTERN_DECLARATION.finditer(text):
                line = text[:m.start()].count('\n') + 1
                errors.append(f'{path}:{line}: hand-written C declaration: include the header that declares it')
        if headers is None:
            for path in defining:
                errors.append(f'{path}: defines C functions, but {crate / "build.rs"} generates no declarations (margen_build::Ffi)')
            continue
        for header in headers:
            if not header.is_file():
                errors.append(f'{header}: named by {crate / "build.rs"} but missing')
        headers = [h for h in headers if h.is_file()]
        if not any(GENERATED_INCLUDE in p.read_text() for p in rust_files(crate)):
            errors.append(f'{crate / "src"}: does not include the generated declarations ({GENERATED_INCLUDE})')
        # Including another header of the crate's own that includes the FFI header (a C++ glue header) is as good.
        own = {f'margen/{h.name}' for h in sorted((crate / 'include' / 'margen').glob('*.h'))}
        for path in defining:
            text = sources[path]
            if not any(re.search(r'#\s*include\s*<' + re.escape(name) + '>', text) for name in own):
                errors.append(f'{path}: defines C functions but includes none of {", ".join(sorted(own))}')
            if PRAGMA not in text:
                errors.append(f'{path}: defines C functions without {PRAGMA}')
        all_cxx = '\n'.join(strip_c_comments(t) for t in sources.values())
        for header in headers:
            errors.extend(void_pointer_errors(header))
            for name in declared_functions(header.read_text()):
                if not re.search(r'\b' + re.escape(name) + r'\s*\([^;{]*\)\s*(?:noexcept\s*)?\{', all_cxx):
                    errors.append(f'{header}: {name} is declared but defined in none of the crate\'s C++ files')
    return errors


def selftest():
    header = ('#include <stddef.h>\n#define MARGEN_T_PAIR(name) \\\n    typedef struct name { int a; } name;\nMARGEN_T_PAIR(margen_t_pair)\n'
              'static inline int margen_t_helper(int x)\n{\n    return x + 1;\n}\n'
              'typedef struct margen_t_thing margen_t_thing;\n'
              'typedef void (*margen_t_callback)(void* context);\n'
              'margen_t_thing* margen_t_new(margen_t_callback call, void* context);\nvoid margen_t_free(margen_t_thing* thing);\n')
    shim = ('#include <margen/t.h>\n' + PRAGMA + '\nstruct margen_t_thing { int x; };\nextern "C" {\n'
            'margen_t_thing* margen_t_new(margen_t_callback, void*) { return new margen_t_thing { 1 }; }\n'
            'void margen_t_free(margen_t_thing* thing) { delete thing; }\n}\n')
    lib = ('#[doc(hidden)]\npub mod sys {\n    ' + GENERATED_INCLUDE + ';\n}\n'
           '/// Calls `extern "C" { ... }` code, which a comment may name.\npub fn f() {}\n')
    build = 'fn main() {\n    let ffi = margen_build::Ffi::new("t");\n    ffi.generate();\n}\n'

    def tree(root, header=header, shim=shim, lib=lib, build=build, test=''):
        crate = root / 'crates' / 't'
        for rel, text in {'Cargo.toml': '[package]\nname = "t"\n', 'include/margen/t.h': header, 'shim/t.cpp': shim,
                          'src/lib.rs': lib, 'build.rs': build, 'tests/t.rs': test}.items():
            if text is None:
                continue
            (crate / rel).parent.mkdir(parents=True, exist_ok=True)
            (crate / rel).write_text(text)

    cases = {
        'clean': {},
        'a test may declare its fixture functions': {'test': 'extern "C" {\n    fn margen_fixture();\n}\n'},
        'extern block in src': {'lib': lib + 'extern "C" {\n    fn margen_t_free(thing: *mut u8);\n}\n'},
        'unsafe extern block in src': {'lib': lib + 'unsafe extern "C" {\n    fn margen_t_free(thing: *mut u8);\n}\n'},
        'void* handle in the header': {'header': header + 'void* margen_t_raw(void);\n',
                                       'shim': shim.replace('}\n', 'void* margen_t_raw() { return nullptr; }\n}\n', 1)},
        'void* parameter in the header': {'header': header + 'void margen_t_use(void* thing);\n',
                                          'shim': shim + 'extern "C" { void margen_t_use(void*) { } }\n'},
        'shim without the header': {'shim': shim.replace('#include <margen/t.h>\n', '')},
        'shim without the pragma': {'shim': shim.replace(PRAGMA + '\n', '')},
        'hand-written declaration in the shim': {'shim': shim + 'extern "C" int margen_other(int code);\n'},
        'declared but not defined': {'header': header + 'int margen_t_missing(int value);\n'},
        'no generated declarations': {'build': 'fn main() {}\n'},
        'generated declarations not included': {'lib': 'pub fn f() {}\n'},
    }
    failures = []
    for name, change in cases.items():
        with tempfile.TemporaryDirectory() as tmp:
            tree(Path(tmp), **change)
            errors = check(Path(tmp))
        should_pass = name in ('clean', 'a test may declare its fixture functions')
        if should_pass != (not errors):
            failures.append(f'{name}: expected {"no errors" if should_pass else "an error"}, got {errors}')
    for failure in failures:
        print('selftest FAILED:', failure)
    if not failures:
        print(f'check-ffi selftest: {len(cases)} cases OK')
    return 1 if failures else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--root', type=Path, default=ROOT)
    parser.add_argument('--selftest', action='store_true')
    args = parser.parse_args()
    if args.selftest:
        return selftest()
    errors = check(args.root)
    for error in errors:
        print(error)
    if errors:
        print(f'check-ffi: {len(errors)} problem(s)')
        return 1
    print(f'check-ffi: OK ({len(crates(args.root))} crates)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
