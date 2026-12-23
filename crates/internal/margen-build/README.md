# margen-build

A helper library for the build scripts (`build.rs`) of Margen's crates. It is not linked into anything you ship.

An internal crate: plumbing that every crate with C++ uses. Nobody needs to pick it directly.

## What it is

Every Margen crate compiles a slice of WebKit's C++. That C++ expects a particular set of compiler flags, a long list of include directories, and small forwarding headers (files such as `<WebCore/Node.h>` that just `#include` the real header) which WebKit's own CMake build normally generates. `margen-build` does all of that in one place, so each crate's `build.rs` stays a few lines long. It also passes include directories down the dependency chain: when `markdom` depends on `domtree`, it sees the headers of `domtree` and of everything below it without naming them all. It compiles no C++ itself.

It also generates each crate's Rust declarations of its C functions from the crate's C header, with [bindgen](https://docs.rs/bindgen), so the functions between a crate's Rust and its C++ are declared once (see "The C header" in [docs/ARCHITECTURE.md](../../../docs/ARCHITECTURE.md)), and it tells Cargo which files a crate's build depends on, so a changed header or source rebuilds the crate and the crates above it.

| Takes | Gives |
|---|---|
| A crate's `native/` directory and the names of the crates it depends on | A configured [`cc::Build`](https://docs.rs/cc) ready to compile that crate's C++ |
| `native/sources.txt` | The list of `.cpp` files to compile |
| `native/forwarding.tsv` | Forwarding headers written into the build's `OUT_DIR` |
| `include/margen/<name>.h` | The crate's Rust declarations of its C functions, written to `OUT_DIR/ffi.rs` |

## Rust API

All of it is in [src/](src/).

- `Native::new().root(path).dep(links).headers(links).configure(&mut build)` sets up the compiler and the include order (own root first, then dependencies, lowest layer last), and prints `cargo:rerun-if-changed` for the files of the crate's own root that `watch_root` lists: `sources.txt`, `forwarding.tsv`, each listed source and every file in the root's include directories. A lower crate watches its own files; when its build script reruns, Cargo reruns those of the crates that depend on it.
- `Native::sources(crate_dir)` reads `native/sources.txt`; `use_published_headers`, `defines_value` and `parse_defines` handle headers a crate publishes outside `native/`, as `margen-skia` does.
- `Ffi::new(name)` is the crate's C interface, `include/margen/<name>.h`. `.header(file)` adds another header of the crate, `.dep(links, module)` a crate below whose header this one includes (its types come from the Rust module `module`, such as `"domtree::sys"`, so a handle has one Rust type everywhere), `.replace`, `.signed_macros` and `.callback_structs` adjust the generated code. `configure(&mut build)` adds the header's include directories to a build; `generate()` writes the declarations, tells the crates above where the header is and prints `cargo:rerun-if-changed` for every header bindgen read.
- `lto::apply(&mut build)` (called by `configure`) compiles the C++ to ThinLTO bitcode when the Rust flags hold `-Clinker-plugin-lto`, after checking that clang's LLVM is not newer than rustc's. See "cross-language LTO" in [docs/DECISIONS.md](../../../docs/DECISIONS.md).

- `one_struct_layout(&mut build)` (called by `configure`) keeps structures laid out on Windows as on every other system; `no_os()` says whether the build is for a target with no operating system.

[no-os/](no-os/) configures the C++ library for those targets: which parts of libc++ exist without a system, and its threads and locks on the platform host's ([docs/PLATFORMS.md](../../../docs/PLATFORMS.md#targets-with-no-operating-system)). The files are used by [`scripts/gha-build/system.sh`](../../../scripts/gha-build/system.sh), which sets up the compiler.

A typical `build.rs`:

```rust
let ffi = margen_build::Ffi::new("markdom").dep("margen_domtree", "domtree::sys");
let mut build = cc::Build::new();
margen_build::Native::new().root(&native).dep("margen_domtree").dep("margen_wtf").configure(&mut build);
ffi.configure(&mut build);
for source in margen_build::Native::sources(&manifest) {
    build.file(source);
}
build.file(manifest.join("shim/markdom_ffi.cpp"));
build.compile("margen_markdom");
ffi.generate();
```

and in the crate's `src/lib.rs`:

```rust
#[doc(hidden)]
#[allow(non_camel_case_types, non_upper_case_globals, non_snake_case, dead_code)]
pub mod sys {
    include!(concat!(env!("OUT_DIR"), "/ffi.rs"));
}
```

## Crates it pulls in

None of the Margen crates. It uses `cc` (drives the C++ compiler), `pkg-config` (finds the ICU, HarfBuzz and libxml2 headers) and `bindgen` (generates the Rust declarations; it loads libclang when the build script runs).

## Build and test

```bash
cargo test -p margen-build
```

The unit tests cover the include-order logic, the published headers and definitions, the generated declarations (they need libclang) and the LTO settings. `tests/rebuild.rs` builds a small two-crate workspace with Cargo and checks which build scripts run again when a header or a source changes; it needs a C++ compiler, libclang and the workspace's crates.io packages in Cargo's cache.
