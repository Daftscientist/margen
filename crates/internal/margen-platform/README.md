# margen-platform

Everything the engine needs from outside itself, behind one small interface: threads and thread-local storage, locks and condition variables, clocks, memory pages, stack bounds, font discovery, files, the time zone and random bytes.

An internal crate: plumbing that every crate with C++ links through [`margen-wtf`](../margen-wtf/README.md). A program picks a host for it, or gets the ready-made one by default.

## What it is

The engine itself knows no operating system. Whatever it would ask the system for, it asks this crate, and this crate asks the *host* that the program installed. The host is where the operating system lives: [`margen-host-std`](../../hosts/margen-host-std/README.md) implements it with Rust's `std` for Linux, macOS and Windows, and [`margen-host-test`](../../hosts/margen-host-test/README.md) implements it with nothing at all, for tests and to show that the engine runs without an operating system. A host for a microcontroller, a game console or a sandbox implements the same trait.

The crate is `#![no_std]` with `alloc`: it uses no operating system, no `std` and no C library header, and builds for targets such as `thumbv7em-none-eabihf` and `wasm32-unknown-unknown`.

| A host gives | Used for |
|---|---|
| A monotonic clock and the wall clock, in nanoseconds | Timers, animations, `Date` values |
| Random bytes of cryptographic quality, or "none" | Hash salts and identifiers |
| Memory pages: allocate, release, discard, protect | WTF's page allocator |
| The calling thread's stack range, if it knows it | Recursion limits |
| A way to wait (`idle`) | Waiting with no threads to wake it |
| Threads, thread-local storage, mutexes and condition variables (optional) | The engine thread and any helper threads |
| A list of font faces and their bytes (optional) | Font discovery |
| Files: describe, read, list, remove (optional) | A file chosen in a form, a `file:` URL, a blob backed by a file |
| The time zone's offset, memory, the number of processors, the process number (each has a default) | Local time in dates, noticing low memory, how many helper threads to use, messages |

Threads are optional. A host with none runs the engine single-threaded: the program's one thread is the engine thread, locks are flags, and waiting with a timeout is the host's `idle`.

## Rust API

In [src/lib.rs](src/lib.rs): the `Platform` trait a host implements (with `Threads`, `Fonts` and `Files` for the optional parts), `install` and `install_default`, and the services the engine calls: `time` (with `Instant`, a point on the host's monotonic clock), `random`, `pages`, `stack`, `thread`, `tls`, `sync`, `fonts`, `files` and `system` (the time zone and facts about the machine).

`sync` has what the engine's Rust needs in place of `std::sync`, for any host: `Mutex`, `Condvar`, `Once` (runs a function once, however many threads ask) and `OnceLock` (a value set once). `thread::catch_panic` and `thread::resume_panic` carry a panic from one thread to another, as the engine thread does with a job that panics: the host catches it (margen-host-std with `std::panic`), and a host with no threads catches nothing, since the panic is already on the caller's thread.

A host for a board with no operating system, in outline (the methods left out have the same shape):

```rust,ignore
use core::ptr::NonNull;
use margen_platform::{install, Platform, StackRange, Unavailable};

struct Board;

impl Platform for Board {
    fn monotonic_nanos(&self) -> u64 { board::timer_ticks() * board::NANOS_PER_TICK }
    fn wall_nanos(&self) -> i64 { board::rtc_nanos() }
    fn fill_random(&self, buffer: &mut [u8]) -> Result<(), Unavailable> { board::trng_fill(buffer) }
    fn page_size(&self) -> usize { 4096 }
    fn allocate_pages(&self, size: usize, alignment: usize) -> Option<NonNull<u8>> { board::heap_alloc(size, alignment) }
    fn current_stack(&self) -> Option<StackRange> { Some(board::main_stack()) }
    fn idle(&self, nanos: u64) { board::sleep_until(self.monotonic_nanos() + nanos) }
    // release_pages and discard_pages likewise; no threads() and no fonts(): the defaults say there are none.
}

static HOST: Board = Board;

fn main() {
    install(&HOST).expect("installed before the engine is used");
    // ... use the engine ...
}
```

`install` sets the host; it fails once the host in use is fixed. A host crate may offer itself as the default with `install_default` (margen-host-std does, when the program starts): a default stays replaceable until something first uses it, so a program can still install its own first thing in `main`.

## The C interface

The engine's C++ uses [include/margen/platform.h](include/margen/platform.h): plain C with only `<stdbool.h>`, `<stddef.h>` and `<stdint.h>`. Its functions are the Rust functions in [src/ffi.rs](src/ffi.rs), so nothing here is compiled from C. The build script publishes the header's directory and the definition `USE_MARGEN_PLATFORM=1`, which margen-build passes to every crate above margen-wtf; with it, WTF's threads, locks, clocks, pages, stack bounds and random bytes come from here (WTF's `wtf/margen/` files and the `USE(MARGEN_PLATFORM)` branches next to its POSIX code).

## Crates it pulls in

None. [`scripts/check-core-portable.py`](../../../scripts/check-core-portable.py) fails if this crate uses `std`, an operating-system `cfg` or an OS header.

Original Margen code, licensed MIT OR Apache-2.0.

## Build and test

```bash
cargo test -p margen-platform
cargo build -p margen-platform --target thumbv7em-none-eabihf
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). [tests/single_threaded.rs](tests/single_threaded.rs) runs every service, and the C functions, on a minimal host with no threads; [tests/install.rs](tests/install.rs) and [tests/used_default.rs](tests/used_default.rs) cover replacing a default host and a default that was already used. The hosts' own tests run the same services with threads.
