# margen-abi

The runtime that every Margen C binding is built on: how objects, strings, errors, callbacks and threads cross the C boundary, defined once so that every crate's web APIs work the same way.

An internal crate: plumbing for the language bindings. Nobody needs to pick it directly.

## What it is

Margen has no JavaScript engine. The web APIs (DOM, CSSOM, events, observers) are exported as plain C functions generated from WebKit's WebIDL, one header per group of interfaces, each exported by the crate that implements it. Those functions all share a few conventions: an object is a reference-counted handle, a string is UTF-8 with a length, a failure is a status code plus a message, a callback is a function pointer with user data. This crate is where those conventions live. It names no type of any other crate, so any crate can use it. The design, with the reasons behind each rule, is [docs/BINDINGS.md](../../../docs/BINDINGS.md).

| Part | For | File |
|---|---|---|
| The C header | Anyone who calls Margen from C or binds it from another language | [include/margen/abi.h](include/margen/abi.h) |
| The C++ glue header | Code that implements C functions on top of WebKit's C++ (generated or by hand) | [include/margen/abi_glue.h](include/margen/abi_glue.h) |
| The Rust crate | Rust bindings generated on top of the C functions | [src/](src/) |

## What the C header defines

| Area | What you get |
|---|---|
| Version | `MARGEN_ABI_VERSION` and `margen_abi_version()`; check once at start-up that they agree |
| Strings | `margen_str` (borrowed, in) and `margen_string` (owned, out, free with `margen_string_free`, or copy into your own memory and free in one call with `margen_string_copy_and_free`, for bindings that cannot read native memory); null is not the same as empty; strings coming out are valid UTF-8 and NUL-terminated |
| Errors | `margen_status` codes (`MARGEN_OK`, the `DOMException` codes browsers use, and a few more); after a failure `margen_last_error_message()` and friends describe it, per thread |
| Handles | Each interface is an opaque type with `_retain`, `_release` and `_release_later`; every returned handle is a new reference, every handle passed in is borrowed |
| Callbacks | A struct `{ invoke, user_data, free_user_data }`; `free_user_data` runs exactly once, on the thread whose call dropped the last reference; a callback runs on the thread whose call caused it, while that call waits |
| Threads | Any thread may call any function: on the document thread a call is direct, from any other it is handed over (`MARGEN_ON_DOCUMENT_THREAD`) and the caller waits. `margen_run_on_document_thread()` runs a job there, so its calls are direct (a batch); `margen_post_to_document_thread()` queues one. `margen_init_document_thread()` gives the engine a thread the program owns; `margen_release_later()` queues a release without waiting; `margen_drain_release_queue()` makes the queued releases, and is a call like any other: handed over, and waited for |
| Test counters | `margen_testing_enable()`, then `margen_testing_live_objects()`, `_live_strings()`, `_pending_releases()`, `_wrong_thread_calls()`, `_handed_over_calls()` and `_callbacks_on_caller()`: what the bindings' conformance suite checks after every case. Nothing is counted until it is enabled |

Strings and arrays you receive are allocated with `malloc`, so `margen_string_free` works whichever crate produced them. The document thread is WebKit's main thread: in a program that also uses the crates' Rust APIs, that is the process's engine thread, which the library starts on first use ([`margen_wtf::engine`](../margen-wtf/README.md#the-engine-thread)).

## Rust API

In [src/](src/); the raw declarations are in [src/sys.rs](src/sys.rs), generated from `abi.h` when the crate is built. `Handle<I>` is one reference to an engine object (`Drop` releases, `Clone` retains; `Send` and `Sync`, because a call from any thread is handed to the document thread). `Str`, `OwnedString` and `StringArray` carry strings; `check(status)` turns a status into `Result<(), DomException>`; the `callback` module turns a closure into `user_data`; `init_document_thread`, `run_on_document_thread`, `post_to_document_thread`, `release_later` and `drain_release_queue` cover threads. A call on the document thread costs about 4 ns more than the same call without the check; from another thread, about 3 microseconds ([tests/hand_over.rs](tests/hand_over.rs) measures both). [tests/common/mod.rs](tests/common/mod.rs) has a complete small binding written this way.

A crate that exports C functions depends on `margen-abi` and, in its `build.rs`, adds `.dep("margen_abi")` to its native roots and the directory in `DEP_MARGEN_ABI_INCLUDE` (it holds `margen/abi.h` and `margen/abi_glue.h`) to the include path.

## Crates it pulls in

[`margen-wtf`](../margen-wtf/README.md) (for `WTF::String` and `RefCounted`). Build: [`margen-build`](../margen-build/README.md), `cc`. The runtime is one C++ file, [cxx/abi.cpp](cxx/abi.cpp). No crate uses it yet; the bindings generator's output will.

## Build and test

```bash
cargo test -p margen-abi
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). The tests need an engine object to count references on, so a small test interface in [tests/fixture/](tests/fixture/fixture.h) is written with the glue header exactly as generated glue is. They cover reference counting, strings, errors, callbacks, threads and type layouts, and [tests/c/abi_test.c](tests/c/abi_test.c) covers the same ground from C, compiled as strict C11 with warnings as errors.
