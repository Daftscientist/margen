# margen-wtf

WebKit's base C++ library, built on its own. Every other Margen crate that contains C++ links it.

## What it is

WTF ("Web Template Framework") is the standard library WebKit is written against: its own strings (`WTF::String`, atom strings), containers (`Vector`, `HashMap`), reference-counted smart pointers, threads, locks, Unicode helpers and number formatting. All of WebCore assumes it is there, so every Margen crate needs it, the way every Rust crate needs `std`.

Upstream, WTF allocates memory through bmalloc and libpas, WebKit's own allocators. This crate leaves them out and uses the system allocator instead, through a small file, [shim/allocator_shim.cpp](shim/allocator_shim.cpp).

## What it takes and gives

It takes nothing and gives one thing: the compiled `margen_wtf` static library and its headers, for other crates to build against. Crates above it reach the headers through [`margen-build`](../margen-build/README.md), which reads the `DEP_MARGEN_WTF_ROOT` variable Cargo sets because this crate declares `links = "margen_wtf"`.

## Rust API

There is no real Rust API. [src/lib.rs](src/lib.rs) contains a single constant:

```rust
pub const LINKED: bool = true;
```

Its only purpose is to give the crate something to link. Crates above it write `extern crate margen_wtf;` so the static library ends up in the final binary.

## What C++ it compiles

186 `.cpp` files, all from `Source/WTF/wtf/` (general code, `text/`, `glib/`, `dtoa/`, `posix/`, `unicode/` and a few others), plus the allocator shim. The full list is [native/sources.txt](native/sources.txt).

Everything under `native/` is generated from the `webkit/` tree by [scripts/vendor-crates.sh](../../scripts/vendor-crates.sh). Do not edit it by hand; change `webkit/` and re-run the script. [native/UPSTREAM.md](native/UPSTREAM.md) explains the provenance files that sit next to the sources.

## Dependencies

| Kind | What |
|---|---|
| Margen crates | none |
| Build | `margen-build`, `cc`, `pkg-config` |
| System libraries (linked) | GLib (`glib-2.0`, `gio-2.0`, `gobject-2.0`), ICU (`icu-uc`, `icu-i18n`), `libatomic`, `pthread` |

## Build and test

```bash
cargo build -p margen-wtf
```

You need clang 20 (the workspace's [.cargo/config.toml](../../.cargo/config.toml) sets `CC=clang-20` and `CXX=clang++-20`; override them in the environment if yours is named differently) and the development packages for GLib and ICU. On Ubuntu 24.04: `clang-20 pkg-config libglib2.0-dev libicu-dev`.

The crate has no tests of its own. It is exercised by the tests of the crates above it, `cssparse` and `htmlparse` first.

## Status

Builds on its own and is linked by the `cssparse` and `htmlparse` test binaries, which pass (as recorded in the [top-level README](../../README.md#status)).
