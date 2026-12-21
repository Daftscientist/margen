# margen-build

A helper library for the build scripts (`build.rs`) of Margen's other crates. It is not linked into anything you ship.

## What it is

Every Margen crate compiles a slice of WebKit's C++. That C++ expects a particular set of compiler flags, a long list of include directories, and some small "forwarding headers" (files such as `<WebCore/Node.h>` that just `#include` the real header) which WebKit's own CMake build normally generates. `margen-build` does all of that in one place, so each crate's `build.rs` stays a few lines long.

It also passes include directories down the dependency chain. When `markdom` depends on `domtree`, it automatically sees the headers of `domtree` and of everything below it (`cssparse`, `margen-wtf`), without naming them all.

## What it takes and gives

| Takes | Gives |
|---|---|
| A crate's `native/` directory and the names of the Margen crates it depends on | A configured [`cc::Build`](https://docs.rs/cc) ready to compile that crate's C++ |
| `native/sources.txt` | The list of `.cpp` files to compile |
| `native/forwarding.tsv` | Forwarding headers written into the build's `OUT_DIR` |

## Rust API

All of it is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `Native::new()` | Start an empty set of native roots (a "native root" is one crate's `native/` directory). |
| `Native::root(path)` | Add this crate's own `native/` directory. Call it first. |
| `Native::dep(links)` | Add a dependency's roots, by the dependency's `links` name (for example `"margen_wtf"`). It reads the `DEP_<LINKS>_ROOTS` variable Cargo sets, falling back to `DEP_<LINKS>_ROOT`, and takes along any headers that crate forwards (`DEP_<LINKS>_INCLUDE`, `DEP_<LINKS>_DEFINES`, see `headers`). |
| `Native::headers(links)` | Add the headers of a crate that publishes them outside `native/`, as `margen-skia` does for Skia: the include directories it prints as `cargo:include` (`DEP_<LINKS>_INCLUDE`, required) and the preprocessor definitions it prints as `cargo:defines` (`DEP_<LINKS>_DEFINES`). `configure` adds them to the build, after every native root, and prints the same two values for the crates above, so a crate that sees Skia's types through a lower crate's headers needs no Cargo dependency on `margen-skia`. |
| `Native::roots()` | The final include order: own root first, then dependencies, lowest layer last. |
| `Native::configure(&mut cc::Build)` | Set C++23 and the WebKit defines and flags, add every include directory, write the forwarding headers, add GLib, HarfBuzz and libxml2 header paths found by `pkg-config`, and print `cargo:roots=...` (and `cargo:include`, `cargo:defines` when it holds published headers) so crates above this one can find its headers. |
| `Native::sources(crate_dir)` | Read `native/sources.txt` and return the full paths of the files to compile. |
| `merge_roots(&[PathBuf])` | The ordering rule used by `roots()`, exposed for testing: a root that appears more than once keeps only its last position. |
| `use_published_headers(&mut cc::Build, links)` | The same two values added straight to a `cc::Build` that does not go through `Native::configure`. A crate that others depend on uses `Native::headers`, which also forwards them. |
| `defines_value(&[(name, value)])`, `parse_defines(&str)` | Write and read a `cargo:defines` value: `NAME` or `NAME=VALUE`, separated by spaces. |

A typical `build.rs`:

```rust
let mut build = cc::Build::new();
margen_build::Native::new().root(&native).dep("margen_cssparse").dep("margen_wtf").configure(&mut build);
for source in margen_build::Native::sources(&manifest) {
    build.file(source);
}
build.compile("margen_domtree");
```

## Dependencies

| Crate | Why |
|---|---|
| `cc` | Drives the C++ compiler |
| `pkg-config` | Finds GLib, HarfBuzz and libxml2 headers |

It compiles no C++ itself.

## Build and test

```bash
cargo test -p margen-build
```

The tests are plain Rust unit tests of the include-order logic and of the published headers and definitions (12 tests in `src/lib.rs`). They need no C++ compiler or system libraries.

## Status

Used by every native crate in the workspace. The unit tests cover the include order of the current crate graph and the case where a new crate is inserted below an existing one.
