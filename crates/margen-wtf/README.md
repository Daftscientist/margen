# margen-wtf

WebKit's base C++ library, built on its own, plus the few WebCore globals that every layer above it needs. Every other Margen crate that contains C++ links it.

## What it is

WTF ("Web Template Framework") is the standard library WebKit is written against: its own strings (`WTF::String`, atom strings), containers (`Vector`, `HashMap`), reference-counted smart pointers, threads, locks, Unicode helpers and number formatting. All of WebCore assumes it is there, so every Margen crate needs it, the way every Rust crate needs `std`.

Next to WTF the crate carries a small set of WebCore and PAL files that are not tied to any one layer but that every layer reaches:

- **Per-thread state.** `WebCore::ThreadGlobalData` and its PAL base class: one object per thread that holds the thread's timers, its text-converter cache and the per-thread caches that upper layers register in it.
- **Timers.** `WebCore::Timer` and the per-thread timer heap (`ThreadTimers`), fired from the thread's run loop through `MainThreadSharedTimer`.
- **Text encodings.** PAL's text codecs and the encoding registry: UTF-8, UTF-16, the single-byte encodings, the CJK encodings and the replacement encoding, with WebKit's encoding names and labels.
- **Common atom strings.** `WebCore::initializeCommonAtomStrings()` and the interned strings it creates (`"*"`, `"none"`, `"text/html"`, ...).
- **Log channels.** PAL's log channels (`Logging.cpp`), which the encoding registry reports to.

Upstream, WTF allocates memory through bmalloc and libpas, WebKit's own allocators. This crate leaves them out and uses the system allocator instead, through a small file, [shim/allocator_shim.cpp](shim/allocator_shim.cpp).

## What it takes and gives

It takes nothing. It gives:

- the compiled `margen_wtf` static library and its headers, for other crates to build against. Crates above it reach the headers through [`margen-build`](../margen-build/README.md), which reads the `DEP_MARGEN_WTF_ROOTS` variable Cargo sets because this crate declares `links = "margen_wtf"`;
- a small C interface, [shim/webcore_base_ffi.cpp](shim/webcore_base_ffi.cpp), over the main thread and its run loop, timers, the per-thread data, text encoding and decoding, and the common atom strings. The crate's own tests use it.

## Rust API

There is no real Rust API yet. [src/lib.rs](src/lib.rs) contains a single constant:

```rust
pub const LINKED: bool = true;
```

Its only purpose is to give the crate something to link. Crates above it write `extern crate margen_wtf;` so the static library ends up in the final binary.

## What C++ it compiles

[native/sources.txt](native/sources.txt) lists every file. They fall into three groups, and [build.rs](build.rs) compiles each with the flags the engine uses for it:

| Group | Files | Flags |
|---|---|---|
| WTF | 186 `.cpp` files from `Source/WTF/wtf/` (general code, `text/`, `glib/`, `dtoa/`, `posix/`, `unicode/` and a few others) | WTF's own |
| PAL | `Source/WebCore/PAL/pal/`: `ThreadGlobalData.cpp`, `Logging.cpp` and twelve files from `text/` (`TextEncoding`, `TextEncodingRegistry`, `TextCodec` and the codecs, `EncodingTables`) | WebCore's, with PAL's own directory searched first for quoted includes, so `"Logging.h"` and `"ThreadGlobalData.h"` find PAL's headers |
| WebCore | `Source/WebCore/platform/`: `ThreadGlobalData.cpp`, `Timer.cpp`, `ThreadTimers.cpp`, `MainThreadSharedTimer.cpp`, `CommonAtomStrings.cpp` | WebCore's |

All of it goes into one static library, together with the allocator shim and the C interface. No file depends on the DOM, CSS, style, HTML, loading, page, rendering or SVG code.

Everything under `native/` is generated from the `webkit/` tree by [scripts/vendor-crates.sh](../../scripts/vendor-crates.sh), driven by [scripts/native/margen-wtf.sources](../../scripts/native/margen-wtf.sources) (the file list), [margen-wtf.flags](../../scripts/native/margen-wtf.flags) (the dependency-scan command, which picks the flags of each group the same way `build.rs` does) and [margen-wtf.args](../../scripts/native/margen-wtf.args). Do not edit `native/` by hand; change `webkit/` and regenerate. [native/UPSTREAM.md](native/UPSTREAM.md) explains the provenance files that sit next to the sources.

## Dependencies

| Kind | What |
|---|---|
| Margen crates | none |
| Build | `margen-build`, `cc`, `pkg-config` |
| System libraries (linked) | GLib (`glib-2.0`, `gio-2.0`, `gobject-2.0`), ICU (`icu-uc`, `icu-i18n`), `libatomic`, `pthread` |

The timers run on WTF's run loop, which on this port is GLib's main loop. That coupling is not new: it is how WTF's run loop already works here. A host-driven run loop, in which the application runs pending work and is told when to call again, is planned (see [Hosts](../../docs/ARCHITECTURE.md#hosts-windows-and-platforms-stay-outside) in the architecture document).

## Build and test

```bash
cargo build -p margen-wtf
cargo test -p margen-wtf
```

Setup (clang 20 and the system development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup); this crate itself needs only the GLib and ICU ones. To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

The tests in [tests/](tests/) call the vendored C++ through the C interface:

| Test file | What it checks |
|---|---|
| `timer.rs` | A one-shot timer fires exactly once from the main run loop; a stopped timer never fires. All timer work runs on one dedicated main thread. |
| `thread_global.rs` | Each thread has exactly one `ThreadGlobalData`, the same object seen from WebCore and from PAL. |
| `text_encoding.rs` | Round trips through UTF-8, windows-1252, Shift_JIS, GBK and UTF-16LE; the replacement encoding; encoding labels and canonical names. |
| `atoms.rs` | `initializeCommonAtomStrings()` creates the common atoms, interned in the thread's atom table. |

The crates above it, `cssparse` and `htmlparse` first, exercise WTF further.

## Status

Builds on its own and passes its tests; linked by every other native crate.
