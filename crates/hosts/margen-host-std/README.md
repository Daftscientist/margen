# margen-host-std

The ready-made [`margen-platform`](../../internal/margen-platform/README.md) host for Linux, macOS and Windows, built on Rust's `std`.

A host crate: it gives the engine what it needs from the operating system. The engine links it by default (the `std-host` feature of [`margen-wtf`](../../internal/margen-wtf/README.md)), so a program on one of these systems needs no set-up.

## What it gives

| Service | How |
|---|---|
| Clocks | `Instant` (monotonic, from the first reading) and `SystemTime` (nanoseconds since 1970) |
| Random bytes | The operating system's generator, through the `getrandom` crate |
| Memory pages | Zeroed, aligned allocations from the global allocator; discarding writes zeros. Memory protection is not offered |
| Stack bounds | Exact for the threads this host starts (it knows their size). For other threads, such as the program's main thread, a range of `FOREIGN_STACK_SIZE` (256 KiB) below the first query, smaller than any real stack, so recursion limits stop early rather than late |
| Threads | `std::thread`, with handles to join or detach; a panic in a thread is reported to the joiner, and a panic in an engine job is caught and raised again on the thread that sent it (`std::panic`) |
| Thread-local storage | Keys with destructors that run when a thread ends, up to four rounds for values set again by a destructor, as POSIX threads do |
| Locks and conditions | Built on `std::sync::Mutex` and `Condvar`, so one thread can lock and another unlock, as the engine's C++ expects |
| Fonts | The system's font directories (per operating system), scanned once for `.ttf`, `.otf`, `.ttc` and `.otc` files. Only each face's name, OS/2 and head tables are read: family, weight, width and style. `SystemFonts::with_directories` scans directories of your choice |
| Files | `std::fs`. On Windows a file has no number that tells it from others, because stable Rust does not expose one |
| Time zone and memory | Each system's own calls, since `std` has none: the C library's local time, and `/proc`, `sysctl` or the Windows memory functions |
| Processors, process number | `std::thread::available_parallelism` and `std::process::id` |

## Rust API

In [src/lib.rs](src/lib.rs): `HOST` (the host) and `install()`, for programs that turn off the `auto-install` feature or want to be sure the host is set, and `Instant`, `std`'s own clock reading, which `margen_wtf::HostLoop::run_pending` accepts as well as `margen_platform::Instant`. With `auto-install` (the default) the crate installs `HOST` as the default host before `main` runs, through a start-up constructor; a program can still install a host of its own before it first uses the engine.

```rust
// Nothing to do with the default features. Without auto-install:
margen_host_std::install().expect("no other host is in use");
assert!(margen_platform::thread::available());
```

## Crates it pulls in

[`margen-platform`](../../internal/margen-platform/README.md) and [`getrandom`](https://crates.io/crates/getrandom).

Original Margen code, licensed MIT OR Apache-2.0.

## Build and test

```bash
cargo test -p margen-host-std
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). [tests/services.rs](tests/services.rs) covers clocks, random bytes, pages, stack bounds, files, the time zone and memory; [tests/threads.rs](tests/threads.rs) threads, joining after a panic, detaching, thread-local destructors, and locks and conditions under eight contending threads; the unit tests in [src/threads.rs](src/threads.rs) `Once` and `OnceLock` under eight threads, a `Once` that panics and is tried again, and a panic carried from one thread to another; [tests/fonts.rs](tests/fonts.rs) reads synthetic font files; [tests/auto_install.rs](tests/auto_install.rs) checks the host is installed before `main`. CI runs them on Linux, macOS and Windows ([platforms.yml](../../../.github/workflows/platforms.yml)).
