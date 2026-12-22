# margen-abi

The Rust side of Margen's C ABI: strings, handles, errors, callbacks and the document thread, shared by the generated web API
of the [`margen`](https://crates.io/crates/margen) crate. Use that crate; you do not need this one directly.

This crate holds no C++. Its build script gets `libmargen`, the engine's shared library, in one of three ways:

1. **`MARGEN_SDK_DIR`** names an unpacked SDK (a folder with `lib/` and `include/`); it is used as it is.
2. Otherwise the SDK archive of this release for your target is **downloaded** from the repository's release page, and its
   SHA-256 digest is compared with the one this crate was published with. A different digest stops the build.
3. When no archive can be fetched (no network, or no archive for your target), or with `MARGEN_BUILD_FROM_SOURCE=1`, the library
   is **built from source**: the repository is cloned at the release's commit and `cargo build --release -p margen` makes it. That
   compiles WebKit's C++ and takes a long time; it needs git, Python 3, clang and a C++ toolchain.

Settings: `MARGEN_SDK_DIR`, `MARGEN_RELEASE_BASE_URL` (a mirror of the release page), `MARGEN_SDK_CACHE`
(a folder that keeps archives between builds), `MARGEN_BUILD_FROM_SOURCE`, `MARGEN_SOURCE_DIR`, `MARGEN_SOURCE_TARGET_DIR`.

`libmargen` is a shared library: `cargo run` and `cargo test` find it; a program you install needs the library beside it, or on
the loader's path. See the [installation guide](https://github.com/Daftscientist/margen/blob/main/docs/INSTALL.md#rust).

Licences: see `LICENSE.md`, `NOTICE.md` and `THIRD_PARTY_NOTICES.md` in the package.
