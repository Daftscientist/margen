# margen-bindgen

The tool that turns WebKit's WebIDL files into Margen's web API: a C header per group of interfaces, the C++ that implements those headers by calling WebKit, and safe Rust wrappers over the headers. It is a host tool you run while developing Margen; no crate links it or runs it at build time.

The design it implements (handles, strings, errors, callbacks, naming, which crate exports what) is in [docs/BINDINGS.md](../../../docs/BINDINGS.md). What it generates today, interface by interface, with every member it skips and why, is in [COVERAGE.md](COVERAGE.md).

## What it takes and gives

| Takes | Gives |
|---|---|
| `webkit/Source/WebCore/**/*.idl`, read as they are | `generated/margen/<group>.h`: the C ABI, one header per interface group |
| `crates/internal/margen-wtf/native/config/cmakeconfig.h`: which engine features are compiled in | `generated/glue/<group>.cpp`: C++ that implements each header by calling WebCore |
| The engine headers under `webkit/` and `crates/*/native/` (only to know which headers exist) | `generated/rust/<group>.rs`: safe Rust wrappers, one module per group |
| | `COVERAGE.md`: generated and skipped members, with reasons |

The output is committed. It is deterministic: the same input gives byte-identical files.

## Running it

From the repository root:

```sh
scripts/margen-bindgen            # build the tool, regenerate generated/ and COVERAGE.md
scripts/margen-bindgen --check    # write nothing; fail if the committed output is out of date
scripts/margen-bindgen --help     # all options (other input and output paths)
```

It takes well under a second. Run it after changing the generator, the bound API set (`src/groups.rs`), the engine features or WebKit's IDL, and commit the result together with the change.

When the WebKit IDL changes, also refresh the copy the tests use (below):

```sh
scripts/margen-bindgen --sync-test-idl
```

## The output

```
generated/
  margen/common.h           number and boolean lists, MARGEN_INLINE (hand-written, copied from runtime/);
                            includes margen/abi.h, the shared runtime, from the margen-abi crate
  margen/<group>.h          the C ABI of one group; includes common.h and the headers of lower groups
  glue/<group>.cpp          C++ implementation of <group>.h; compiled by the crate that exports the group
  glue/glue/<group>.h       C++ conversions of one group, shared with the groups above it
  glue/MargenGlue.h         C++ templates every glue file uses, on top of margen/abi_glue.h (hand-written, copied from runtime/)
  glue/runtime.cpp          WebCore exceptions to status codes, number list frees (hand-written, copied from runtime/)
  rust/<group>.rs           Rust wrappers of one group
  rust/runtime.rs           what the Rust wrappers share: status checks, strings (hand-written, copied from runtime/)
  rust/mod.rs               every group as one module tree
```

The groups (`dom`, `html`, `cssom`, `web_animations`, `cssom_view`, `ui_events`, `pointer_events`, `drag_drop`, `selection`, `resize_observer`, `intersection_observer`) and the crate that exports each are listed in BINDINGS.md section 17 and at the top of COVERAGE.md.

A crate that exports a group adds its `glue/<group>.cpp` to its native sources with `generated/`, `generated/glue/` and margen-abi's include directory on the include path, links `margen-abi`, and includes `rust/<group>.rs` (and `rust/runtime.rs`) as modules. Wiring the groups into their crates is separate work, not done by this tool.

## How it works

1. **Read.** Every `.idl` file is preprocessed (`#if ENABLE(...)` against `cmakeconfig.h`) and parsed. WebKit's dialect is supported: partial interfaces, dictionaries and namespaces, `interface mixin` with `includes`, `callback interface`, typedefs, unions, and WebKit's extended attributes.
2. **Model.** Partials and mixins are merged into their interfaces, `[InterfaceName]` renames are applied, and every type name is resolved. All files are read so that every name is known; only the files listed in `src/groups.rs` generate anything.
3. **Plan.** Each member of each bound interface becomes a C function, or a recorded skip with a reason (an event handler attribute, a JavaScript-only type, a feature that is compiled out, a type outside the bound set, ...). This step applies the design's rules: names, overload suffixes, which functions return a status, the document argument of constructors that take callbacks, runtime-setting gates, and moving a member up to the group of the highest type it uses.
4. **Emit.** The C headers, the C++ glue and the Rust modules are written from the plan, and COVERAGE.md from the plan's skips.

The source, by step:

| File | Role |
|---|---|
| `src/idl.rs` | Preprocessor and WebIDL parser |
| `src/model.rs` | Interfaces with their partials and mixins merged; name lookup; the IDL files the output depends on |
| `src/types.rs` | Resolved types and the reasons a type cannot be bound |
| `src/groups.rs` | The bound API set: groups, their crates and their IDL files |
| `src/plan.rs` | Members to C functions, or skips |
| `src/decls.rs` | Which group declares each shared C type (arrays, optionals, unions, dictionaries) |
| `src/abi.rs`, `src/naming.rs` | C type and name rules; snake case, Rust names, WebKit's C++ names |
| `src/adapters.rs` | The hand-written parts: callback adapters, glue overrides for members WebKit implements in JavaScript-specific C++, and type checks for downcasts |
| `src/emit_c.rs`, `src/emit_cpp.rs`, `src/emit_rust.rs` | The three outputs |
| `src/coverage.rs` | COVERAGE.md |
| `runtime/` | The hand-written shared files, copied into the output |
| `coverage-notes.md` | Hand-written notes appended to COVERAGE.md (how the output was verified) |

## Tests

`cargo test -p margen-bindgen` (or remotely, `margen-build margen-bindgen`) runs:

- **Type mappings** (`src/tests.rs`): small IDL snippets checked in all three outputs, one test per WebIDL construct: booleans, integers and floats, nullable values, strings, interfaces and inheritance, enumerations, dictionaries, sequences and frozen arrays, variadic arguments, unions, callbacks, callback interfaces, exceptions, overloads, statics, constructors, constants, skipped JavaScript-only members, and WebKit's dialect (`#if`, partial interfaces, mixins, `[Conditional]`, `[EnabledBySetting]`, `[ImplementedAs]`).
- **Snapshots** (`tests/snapshots/`): everything generated for `Node`, `Element`, `CSSStyleDeclaration`, `MutationObserver`, `HTMLInputElement` and `Event`: the coverage entry, the C declarations, the C++ glue and the Rust wrappers. After an intended change, regenerate them with `MARGEN_BINDGEN_BLESS=1 cargo test -p margen-bindgen` and review the diff.
- **The committed output is current**: `generated/` and `COVERAGE.md` must equal what the tool produces now (only the glue's lists of engine headers are not compared, because the tests do not have the engine sources).
- **Determinism**: two runs give identical output.
- **C headers compile** as C11 with `-Wall -Wextra -Werror -pedantic`, each on its own.
- **Rust wrappers compile**: every group's module, together with the Rust worked examples of BINDINGS.md, is checked with `cargo check` in a scratch crate (the C functions are declared, not linked).

The tests read `tests/webidl/`, a copy of exactly the WebKit IDL files the output depends on (the tool lists them with `--list-inputs`), because the remote builder only receives `crates/`. `scripts/margen-bindgen --sync-test-idl` refreshes it; the files are unmodified copies of WebKit's, under their original licences.

The C++ glue is not compiled by these tests, because that needs WebKit's headers. It is checked separately against WebCore's headers on the remote engine tree; COVERAGE.md ends with the result of the last check.

## Adding to the bound set

- **A new IDL file**: add its path to the right group in `src/groups.rs`, regenerate, and read the new entries in COVERAGE.md.
- **A member skipped as "custom JavaScript binding"**: WebKit implements it with JavaScript-specific C++. Write a C++ function for it in the group's hand-written glue (`src/adapters.rs`) and add it to `GLUE_OVERRIDES` in `src/plan.rs`.
- **A member the engine no longer implements** (the glue check reports a missing C++ member): add it to `NOT_IN_ENGINE` in `src/plan.rs` with the reason, so that it is reported instead of generated.
- **A WebCore class that stands for a WebIDL value of another type** (the glue check reports that a class such as `WebAnimationTime` cannot be converted to a number): add an `IDLForm` specialisation for it in `idl_forms` (`src/adapters.rs`), naming the C++ type it converts to, as WebKit's JavaScript bindings rely on.
- **A new callback type**: add its adapter class (`src/adapters.rs`) so that the engine can call a C function pointer.
