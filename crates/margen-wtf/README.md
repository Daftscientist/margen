# margen-wtf

WebKit's base C++ library, built on its own, and the run loop the application drives. Every other Margen crate that contains C++ links it.

## What it is

WTF ("Web Template Framework") is the standard library WebKit is written against: its own strings (`WTF::String`, atom strings), containers (`Vector`, `HashMap`), reference-counted smart pointers, threads, locks, Unicode helpers and number formatting. All of WebCore assumes it is there, so every Margen crate needs it, the way every Rust crate needs `std`.

Upstream, WTF allocates memory through bmalloc and libpas, WebKit's own allocators. This crate leaves them out and uses the system allocator instead, through a small file, [shim/allocator_shim.cpp](shim/allocator_shim.cpp).

## What it takes and gives

It takes nothing and gives two things: the compiled `margen_wtf` static library and its headers, for other crates to build against, and the host-driven run loop (below). Crates above it reach the headers through [`margen-build`](../margen-build/README.md), which reads the `DEP_MARGEN_WTF_ROOT` variable Cargo sets because this crate declares `links = "margen_wtf"`.

## Rust API

The Rust API is the run loop that WebKit's timers and main-thread work run on ([src/host_loop.rs](src/host_loop.rs)). In a browser that loop owns the thread and blocks in the operating system's event loop. Margen leaves the event loop to the application (the *host*: a native window, a game engine, a remote surface, a test), so this loop never blocks and never runs on its own:

```rust
use std::time::Instant;
use margen_wtf::HostLoop;

let host = HostLoop::attach()?;           // this thread becomes WebKit's main thread
host.set_waker(|| { /* tell the host's thread to call run_pending */ });
loop {
    match host.run_pending(Instant::now()) {
        Some(deadline) => { /* wait until `deadline` or the waker, whichever comes first */ }
        None => { /* nothing scheduled: wait for the waker */ }
    }
}
```

| Item | What it does |
|---|---|
| `HostLoop::attach()` | Makes the calling thread WebKit's main thread (the first caller wins) and returns a handle to its run loop. |
| `HostLoop::run_pending(now)` | Fires every timer due by `now`, earliest first, then runs the functions dispatched before the call. Returns when to call it next: `Some(now)` if work is already waiting, the earliest timer deadline, or `None` when nothing is scheduled. One pass; never waits. |
| `HostLoop::set_waker(f)` / `clear_waker()` | `f` is called, possibly from another thread, when the loop gets work that needs an earlier call: a dispatched function, or a timer that is now the first to fire. |
| `HostLoop::set_clock(f)` / `clear_clock()` / `now()` | The clock timers are scheduled against; a fake clock makes timing deterministic in tests. |
| `HostLoop::dispatcher()` → `Dispatcher::dispatch(f)` | Queues `f` from any thread to run on the loop's thread in a later `run_pending`. |
| `Timer::new(&host, f)` | A `RunLoop::Timer`: `start_one_shot`, `start_repeating`, `stop`, `is_active`, `set_priority`. Dropping it stops it. |

The same entry points exist as C functions (`margen_run_pending_work`, `margen_host_loop_set_waker`, ...; see [src/host_loop.cpp](src/host_loop.cpp)) for hosts written in other languages.

The loop is WTF's generic `RunLoop` backend ([`generic/RunLoopGeneric.cpp`](native/Source/WTF/wtf/generic/RunLoopGeneric.cpp)) with a non-blocking entry point added. GLib's main loop is not used: `glib/RunLoopGLib.cpp` is still in the crate but compiles to nothing unless a build defines `USE_MARGEN_HOST_EVENT_LOOP` to 0. A host that already runs a GLib main loop can drive this loop from a GLib source of its own (call `run_pending` from it and wake the GLib context from the waker); that adapter belongs to the host, not to this crate.

Crates above this one still write `extern crate margen_wtf;` (or use `margen_wtf::LINKED`) so the static library ends up in the final binary.

## What C++ it compiles

185 `.cpp` files, all from `Source/WTF/wtf/` (general code, `text/`, `glib/`, `dtoa/`, `posix/`, `unicode/` and a few others), plus the allocator shim and the C entry points of the run loop ([src/host_loop.cpp](src/host_loop.cpp)). The full list is [native/sources.txt](native/sources.txt).

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

## Dependencies

| Kind | What |
|---|---|
| Margen crates | none |
| Build | `margen-build`, `cc`, `pkg-config` |
| System libraries (linked) | GLib (`glib-2.0`, `gio-2.0`, `gobject-2.0`) for WTF's file-system, URL and time-zone helpers (not for the run loop), ICU (`icu-uc`, `icu-i18n`), `libatomic`, `pthread` |

## Build and test

```bash
cargo build -p margen-wtf
```

Setup (clang 20 and the system development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup); this crate itself needs only the GLib and ICU ones. To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

```bash
cargo test -p margen-wtf
```

The tests cover the run loop, each in its own test binary because WebKit has one main thread per process:

| Test | Checks |
|---|---|
| [tests/fake_clock_ordering.rs](tests/fake_clock_ordering.rs) | Under a fake clock, timers fire only once the host's time reaches them; those due in the same call fire by priority, then deadline, then the order they were started; repeating timers, timers started from callbacks, cancelled and dropped timers. |
| [tests/cross_thread_wake.rs](tests/cross_thread_wake.rs) | Work dispatched from other threads calls the waker and runs on the loop's thread, each thread's work in order, exactly once; the waker is called for a new earliest timer only; work scheduled inside `run_pending` does not call it. |
| [tests/nothing_runs_without_run_pending.rs](tests/nothing_runs_without_run_pending.rs) | Overdue timers and dispatched work wait for `run_pending`; only one thread can attach the loop. |
| [tests/no_glib_main_loop.rs](tests/no_glib_main_loop.rs) | A binary that drives the loop contains no `g_main_loop_*`, `g_main_context_*` or `g_source_*` symbol (runs `nm` on itself). |

The rest of WTF is exercised by the tests of the crates above it, `cssparse` and `htmlparse` first.

## Status

Builds on its own; its run-loop tests pass. It is linked by the `cssparse` and `htmlparse` test binaries, which pass (see the [top-level README](../../README.md#status)).

Not done yet: WebCore's `RunLoopObserver` (which schedules rendering updates) still has only a GLib implementation and is not in any crate; when a crate needs it, it needs a host-loop version built on `run_pending`. WTF's other GLib helpers (file system, URLs, time zones, `GRefPtr`) still link GLib.
