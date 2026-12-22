# margen-wtf

WebKit's base C++ library built on its own, the engine thread every crate runs its native calls on, and the run loop your program drives.

An internal crate: plumbing that every crate with C++ links. Nobody needs to pick it directly.

## What it is

WTF ("Web Template Framework") is the standard library WebKit is written against: its own strings, containers, reference-counted pointers, threads, locks, Unicode helpers and number formatting. All of WebCore assumes it is there, so every Margen crate needs it, the way every Rust crate needs `std`. The upstream bmalloc and libpas allocators are left out; the system allocator is used instead.

Next to WTF the crate carries the WebCore and PAL files that every layer reaches: the per-thread state (`ThreadGlobalData`), timers, the text encoding registry and codecs, the common atom strings, SHA-2 hashing (no crypto library needed) and the log channels.

## The engine thread

WebKit's engine belongs to one thread, its main thread: atom strings live in a table of the thread that made them, and documents count their references without locks. So the process has one *engine thread* ([src/engine.rs](src/engine.rs)), and every Margen crate whose native code touches that state runs it there. It starts on first use. Calls from any thread are sent to it and wait for their result, so a program can use several crates' Rust APIs from any of its threads.

```rust
use margen_wtf::engine::{self, Initializer};

fn build_tables() { /* one-time native set-up, run on the engine thread */ }
static TABLES: Initializer = Initializer::new("example tables", build_tables);

// Runs on the engine thread, after `build_tables` has run there once.
let answer = TABLES.run(|| 6 * 7);
assert_eq!(answer, 42);
assert!(!engine::is_engine_thread());
assert!(engine::run(engine::is_engine_thread));
```

`engine::run(job)` runs a job on the engine thread; `engine::Initializer` is the set-up a crate needs once before its native code runs; `engine::is_engine_thread()` and `engine::start()` do what they say.

## The host-driven run loop

WebKit's timers and main-thread work run on a run loop ([src/host_loop.rs](src/host_loop.rs)). In a browser that loop owns the thread. Margen leaves the event loop to your program (a native window, a game engine, a test), so this loop never blocks and never runs on its own: you call `run_pending(now)` from your loop, it fires the timers that are due and runs the work dispatched so far, and it tells you when to call it next.

```rust
use std::sync::mpsc;
use std::time::Instant;
use margen_wtf::HostLoop;

let host = HostLoop::attach().expect("the first thread to use WebKit");
let (wake, woken) = mpsc::channel::<()>();
host.set_waker(move || { let _ = wake.send(()); });
loop {
    match host.run_pending(Instant::now()) {
        Some(deadline) => { let _ = woken.recv_timeout(deadline.saturating_duration_since(Instant::now())); }
        None => { let _ = woken.recv(); }
    }
}
```

This example attaches on the calling thread, which is right for a program that uses only this crate. In a program that also uses other Margen crates, attach inside `engine::run(|| HostLoop::attach())` instead, because the engine thread is WebKit's main thread and no other thread can be.

`HostLoop` also has `set_waker`, `set_clock` (a fake clock makes timing deterministic in tests), `dispatcher` (queue work from any thread), `Timer` and `Observer`. The same entry points exist as C functions (`margen_run_pending_work` and others; see [src/host_loop.cpp](src/host_loop.cpp)). GLib's main loop is not used.

## The platform

WTF asks [`margen-platform`](../margen-platform/README.md), not the operating system, for its threads, thread-local storage, locks and conditions, clocks, memory pages and their protection, stack bounds and random bytes ([native/Source/WTF/wtf/margen/](native/Source/WTF/wtf/margen/) and the `USE(MARGEN_PLATFORM)` branches next to WTF's POSIX code). The crate's Rust is `#![no_std]`, on `core` and `alloc`: the engine thread, its job queue and the run loop use only `margen_platform` (its threads, `Mutex`, `Condvar` and `Once`), so the engine thread is a platform thread too. `run_pending` takes any clock reading that implements `LoopTime`: `margen_platform::Instant` always, and `std::time::Instant` with the `std-host` feature, as in the example above. WTF's platform headers (`wtf/Platform*.h`) describe the one configuration Margen builds, WebKit's GTK port on Linux, without the branches for the other ports. The default feature `std-host` links [`margen-host-std`](../../hosts/margen-host-std/README.md), which installs itself when the program starts, so nothing needs setting up on Linux, macOS or Windows.

To use another host, install it with `margen_platform::install` before the engine is first used; to leave margen-host-std out of the build, depend on this crate with `default-features = false`. Every crate above it has the same `std-host` default feature and passes it on, so a program that turns default features off on the crates it uses builds the whole chain without margen-host-std. A host may have no threads: the program's one thread is then the engine thread, `engine::run` runs each job directly, and the run loop works as before. Code that must run once across threads uses `WTF::callOnce` with a `WTF::OnceFlag` (`wtf/Threading.h`), not `std::call_once`, whose C++ library may have no threads on such a target. What WTF still takes from the system directly (GLib, ICU, files, memory and process queries, logging) is listed in [docs/STUBS.md](../../../docs/STUBS.md) ("platforms").

Crates above this one write `extern crate margen_wtf;` (or use `margen_wtf::LINKED`) so the static library ends up in the final binary.

## Crates it pulls in

[`margen-platform`](../margen-platform/README.md), and [`margen-host-std`](../../hosts/margen-host-std/README.md) with the default `std-host` feature. Build: [`margen-build`](../margen-build/README.md), `cc`, `pkg-config`. System libraries: GLib (for WTF's file-system, URL and time-zone helpers), ICU, `libatomic` and `pthread`.

Its C++ is listed in [native/sources.txt](native/sources.txt) (WTF, PAL and a few WebCore platform files); [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit. Edit the files here. WTF's GLib helpers still link GLib ([docs/STUBS.md](../../../docs/STUBS.md)).

## Build and test

```bash
cargo test -p margen-wtf
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). Each test file is its own test binary, because WebKit has one main thread per process: [engine_thread.rs](tests/engine_thread.rs) (jobs, initializers, the host driving the loop), the run loop tests ([fake_clock_ordering.rs](tests/fake_clock_ordering.rs), [cross_thread_wake.rs](tests/cross_thread_wake.rs), [nothing_runs_without_run_pending.rs](tests/nothing_runs_without_run_pending.rs), [run_loop_observers.rs](tests/run_loop_observers.rs), [no_glib_main_loop.rs](tests/no_glib_main_loop.rs)) the platform tests ([platform.rs](tests/platform.rs): WTF's clock, engine thread and thread-local keys come from the installed host, and its locks hold under contention; [platform_without_threads.rs](tests/platform_without_threads.rs): the engine on a host without threads) and tests of the WebCore and PAL globals ([timer.rs](tests/timer.rs), [thread_global.rs](tests/thread_global.rs), [text_encoding.rs](tests/text_encoding.rs), [atoms.rs](tests/atoms.rs)). The rest of WTF is exercised by the tests of the crates above it.
