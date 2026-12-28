# margen-bindgen

The tool that turns WebKit's WebIDL files into Margen's web API: a C header per group of interfaces, the C++ that implements those headers by calling WebKit, safe Rust wrappers over the headers, and a header-only C++20 layer over them for programs written in C++.

An internal crate: a host tool you run while developing Margen. No crate links it or runs it at build time.

## What it is

The design it implements (handles, strings, errors, callbacks, naming, which crate exports what) is in [docs/BINDINGS.md](../../../docs/BINDINGS.md). What it generates today, interface by interface, with every member it skips and why, is in [COVERAGE.md](COVERAGE.md). The output is committed and deterministic: the same input gives byte-identical files.

| Takes | Gives |
|---|---|
| `webkit/Source/WebCore/**/*.idl` and each crate's `native/Source/WebCore/**/*.idl`, read as one tree | `margen/<group>.h`: the C ABI, one header per interface group |
| `crates/internal/margen-wtf/native/config/cmakeconfig.h`: which engine features are compiled in | `glue/<group>.cpp` and `glue/<group>.h`: C++ that implements each header by calling WebCore |
| The engine headers under `webkit/` and `crates/*/native/` (to know which exist) | `rust/<group>.rs`: safe Rust wrappers, `no_std` on `core` and `alloc` like the crates that compile them; and `COVERAGE.md` |
| | `margen/web.hpp` and `margen/web_runtime.hpp` in [`crates/margen/webapi/`](../../margen/webapi/): the C++ layer over the compiled groups (RAII handles, `std::string_view` in and `std::string` out, `std::optional` for null, `margen::DomException` for a failing call) |

The groups are `dom`, `html`, `svg`, `cssom`, `web_animations`, `cssom_view`, `ui_events`, `pointer_events`, `drag_drop`, `selection`, `resize_observer` and `intersection_observer`.

**Where the files go.** Each group's files are written into the `webapi/` directory of the crate that compiles its glue, so the C++ a crate compiles is its own file: `crates/domtree/webapi/` (the `dom` group, plus the shared runtime: `margen/common.h`, `glue/MargenGlue.h`, `glue/runtime.cpp`, `rust/runtime.rs`), `crates/markdom/webapi/` (`html`), `crates/svgdom/webapi/` (`svg`), `crates/cssstyle/webapi/` (`cssom`), `crates/boxlayout/webapi/` (`cssom_view`) and `crates/animtimeline/webapi/` (`web_animations`). The directory is the group's include root: `#include <margen/dom.h>` for C, `"glue/dom.h"` for the C++ of the groups above. The groups whose crate does not compile them yet (the page runtime's groups) are written to [generated/](generated/) until it does; wiring one is adding its crate to `WIRED_CRATES` in `src/groups.rs`, regenerating, and compiling the files in the crate's `build.rs` (see `domtree`'s for the pattern).

## Running it

From the repository root:

```sh
scripts/margen-bindgen            # build the tool, regenerate every webapi/ directory, generated/ and COVERAGE.md
scripts/margen-bindgen --check    # write nothing; fail if the committed output is out of date
scripts/margen-bindgen --help     # all options
```

It takes well under a second. Run it after changing the generator, the bound API set (`src/groups.rs`), the engine features or WebKit's IDL, and commit the result with the change. When the IDL changes, also refresh the copy the tests use:

```sh
scripts/margen-bindgen --sync-test-idl
```

IDL files that a crate has taken over live in that crate's `native/Source/WebCore`, at the same relative path they had in `webkit/` (`dom/Node.idl`). The tool reads `webkit/Source/WebCore` and every crate's `native/Source/WebCore` as one tree by default (`--webcore DIR` may be repeated to choose the directories yourself), and refuses a file that exists in two of them.

## How it works

1. **Read.** Every `.idl` file is preprocessed (`#if ENABLE(...)` against `cmakeconfig.h`) and parsed, in WebKit's dialect.
2. **Model.** Partials and mixins are merged into their interfaces, renames are applied and every type name is resolved. Only the files listed in `src/groups.rs` generate anything.
3. **Plan.** Each member of each bound interface becomes a C function, or a recorded skip with a reason (a JavaScript-only type, a feature compiled out, a type outside the bound set...).
4. **Emit.** The C headers, the C++ glue, the Rust modules, the C++ layer, and the Python and Bun packages (in `bindings/`; for Python also the compiled members, `bindings/python/native/members.h`) are written from the plan, with a description of the whole API as JSON (`crates/margen/webapi/api.json`) for tools and the other languages, and `COVERAGE.md` from its skips.

The source is under [src/](src/), one file per step (`idl.rs`, `model.rs`, `plan.rs`, `emit_c.rs`, `emit_cpp.rs` for the glue, `emit_rust.rs`, `emit_hpp.rs` for the C++ layer, `emit_python.rs` and `emit_js.rs` for the Python and Bun packages with their types, `emit_python_native.rs` for Python's compiled members, `emit_api.rs` for `api.json`, `scope.rs` for what the language back ends need to know about an interface, `coverage.rs`, and the hand-written parts in `adapters.rs`); the hand-written shared runtime copied into the output is in [runtime/](runtime/).

To extend the bound set, add an IDL file to its group in `src/groups.rs` and regenerate. For a member skipped as a custom JavaScript binding, write a C++ function in `src/adapters.rs` and list it in `GLUE_OVERRIDES` in `src/plan.rs`; for a member the engine no longer implements, list it in `NOT_IN_ENGINE`.

## Crates it pulls in

None of the Margen crates (it reads their files, it does not link them).

## Build and test

```bash
cargo test -p margen-bindgen
```

The tests cover one case per WebIDL construct in all three outputs, snapshots of the output for `Node`, `Element`, `CSSStyleDeclaration`, `MutationObserver`, `HTMLInputElement` and `Event` (after an intended change, `MARGEN_BINDGEN_BLESS=1 cargo test -p margen-bindgen` regenerates them), that the committed output is current and deterministic, that the C headers compile as strict C11, that the Rust wrappers compile in a `no_std` crate, and that the C++ layer compiles as C++20. They read [tests/webidl/](tests/webidl/), unmodified copies of the WebKit IDL files the output depends on, because the remote builder only receives `crates/`. The C++ glue is checked against WebCore's headers on the remote engine tree, and `COVERAGE.md` ends with the result of the last check.
