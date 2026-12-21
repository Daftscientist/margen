# margen-build

A helper library for the build scripts (`build.rs`) of Margen's crates. It is not linked into anything you ship.

An internal crate: plumbing that every crate with C++ uses. Nobody needs to pick it directly.

## What it is

Every Margen crate compiles a slice of WebKit's C++. That C++ expects a particular set of compiler flags, a long list of include directories, and small forwarding headers (files such as `<WebCore/Node.h>` that just `#include` the real header) which WebKit's own CMake build normally generates. `margen-build` does all of that in one place, so each crate's `build.rs` stays a few lines long. It also passes include directories down the dependency chain: when `markdom` depends on `domtree`, it sees the headers of `domtree` and of everything below it without naming them all. It compiles no C++ itself.

| Takes | Gives |
|---|---|
| A crate's `native/` directory and the names of the crates it depends on | A configured [`cc::Build`](https://docs.rs/cc) ready to compile that crate's C++ |
| `native/sources.txt` | The list of `.cpp` files to compile |
| `native/forwarding.tsv` | Forwarding headers written into the build's `OUT_DIR` |

## Rust API

All of it is in [src/lib.rs](src/lib.rs). `Native::new().root(path).dep(links).headers(links).configure(&mut build)` sets up the compiler and the include order (own root first, then dependencies, lowest layer last); `Native::sources(crate_dir)` reads `native/sources.txt`; `use_published_headers`, `defines_value` and `parse_defines` handle headers a crate publishes outside `native/`, as `margen-skia` does. A typical `build.rs`:

```rust
let mut build = cc::Build::new();
margen_build::Native::new().root(&native).dep("margen_cssparse").dep("margen_wtf").configure(&mut build);
for source in margen_build::Native::sources(&manifest) {
    build.file(source);
}
build.compile("margen_domtree");
```

## Crates it pulls in

None of the Margen crates. It uses `cc` (drives the C++ compiler) and `pkg-config` (finds the GLib, HarfBuzz and libxml2 headers).

## Build and test

```bash
cargo test -p margen-build
```

The tests are plain Rust unit tests of the include-order logic and of the published headers and definitions. They need no C++ compiler or system libraries.
