## Scope notes

- **Accessibility.** The README lists accessibility as an essential API, but its native integration (AT-SPI on Linux, exported by `axtree`) is not a web API and has no WebIDL. The web-facing part, ARIA reflection (`element.role`, `element.ariaLabel`, ... from `AriaAttributes.idl` and `AccessibilityRole.idl`) and `ariaNotify`, is generated in the `dom` group. The `aria*Elements` attributes are skipped: WebKit implements them with JavaScript-specific C++ (`[CustomGetter]`).
- **Canvas** is not in the tree (removed in the cut), so it has no entry.
- **Files outside the bound set.** Members declared in partial interfaces of APIs that are not in the list above (Fullscreen, Pointer Lock, Page Visibility, View Transitions, CSS Typed OM, Touch, Storage Access, the window's event handlers) are reported under "declared in a file outside the bound API set" with the file. Adding such an API is a one-line change in `src/groups.rs`.

## Verification

How the committed output was checked. The first five checks run in `cargo test -p margen-bindgen` (see the crate's README); the last one needs WebKit's headers and runs on the remote engine tree.

| Check | Result |
|---|---|
| Every C header compiles on its own: `cc -std=c11 -Wall -Wextra -Werror -pedantic -fsyntax-only` | passes for all 12 headers with GCC and Clang (test `c_headers_compile`); all headers together also compile as C++20 with `-Wall -Wextra -Werror` |
| Rust wrappers compile: `cargo check` of a crate made of every generated module (the DOM core group among them) and the Rust worked examples of docs/BINDINGS.md | passes with `#![deny(warnings)]` (test `rust_wrappers_compile`) |
| Snapshots of `Node`, `Element`, `CSSStyleDeclaration`, `MutationObserver`, `HTMLInputElement`, `Event` | match `tests/snapshots/` (test `interface_snapshots`) |
| The committed `generated/` and this file are what the tool produces | test `committed_output_is_current` |
| Two runs give identical output | test `output_is_deterministic` |
| C++ glue of every group (`glue/*.cpp`, the DOM core group's `glue/dom.cpp` among them, and `glue/runtime.cpp`) against WebCore's headers: `scripts/margen-vendor --syntax-check` with `SYNTAX_FLAGS="-I/margen/crates/margen-bindgen/generated -I/margen/crates/margen-bindgen/generated/glue -I/margen/crates/margen-abi/include"` | all 12 files pass (`OK`), Clang 20, WebCore's compile flags. See the note below about the engine tree used. |

The glue was checked against the engine tree of main just before the crates became the source of truth (commit `9bc56bb8`, with the generated files and margen-abi's `include/` copied onto it), because the remote checker (`scripts/margen-vendor`, on the vendor-stage branch) cannot yet configure a tree whose files live in `crates/*/native`: its CMake step fails with "Cannot find source file" for every moved file. The WebCore headers the glue includes are the same files in both trees; only their location changed. Run the check on current main once the checker follows the new layout.
