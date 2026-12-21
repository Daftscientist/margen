# margen-wtf

WebKit's base C++ library, built on its own, the run loop the application drives, and the few WebCore globals that every layer above it needs. Every other Margen crate that contains C++ links it.

## What it is

WTF ("Web Template Framework") is the standard library WebKit is written against: its own strings (`WTF::String`, atom strings), containers (`Vector`, `HashMap`), reference-counted smart pointers, threads, locks, Unicode helpers and number formatting. All of WebCore assumes it is there, so every Margen crate needs it, the way every Rust crate needs `std`.

Upstream, WTF allocates memory through bmalloc and libpas, WebKit's own allocators. This crate leaves them out and uses the system allocator instead, through a small file, [shim/allocator_shim.cpp](shim/allocator_shim.cpp).

Next to WTF the crate carries a small set of WebCore and PAL files that are not tied to any one layer but that every layer reaches:

- **Per-thread state.** `WebCore::ThreadGlobalData` and its PAL base class: one object per thread that holds the thread's timers, its text-converter cache and the per-thread caches that upper layers register in it.
- **Timers.** `WebCore::Timer` and the per-thread timer heap (`ThreadTimers`), fired from the main thread's run loop (the host-driven loop below) through `MainThreadSharedTimer`.
- **Text encodings.** PAL's text codecs and the encoding registry: UTF-8, UTF-16, the single-byte encodings, the CJK encodings and the replacement encoding, with WebKit's encoding names and labels.
- **Common atom strings.** `WebCore::initializeCommonAtomStrings()` and the interned strings it creates (`"*"`, `"none"`, `"text/html"`, ...).
- **SHA-2 hashing.** PAL's `CryptoDigest` (SHA-1, SHA-224, SHA-256, SHA-384, SHA-512) is built in (`pal/crypto/margen/CryptoDigestMargen.cpp`), so no crypto library is needed. Subresource Integrity in `resload` uses it.
- **Log channels.** PAL's log channels (`Logging.cpp`), which the encoding registry reports to.

## What it takes and gives

It takes nothing and gives three things: the compiled `margen_wtf` static library and its headers, for other crates to build against, the engine thread every crate runs its native calls on, and the host-driven run loop (both below). Crates above it reach the headers through [`margen-build`](../margen-build/README.md), which reads the `DEP_MARGEN_WTF_ROOTS` variable Cargo sets because this crate declares `links = "margen_wtf"`.

## Rust API

### The engine thread

WebKit's engine belongs to one thread, its main thread: atom strings (and with them every element, attribute and font family name) live in a table of the thread that made them, the name tables are built once, and documents count their references without locks. So the process has one *engine thread* ([src/engine.rs](src/engine.rs)), and every Margen crate whose native code touches that state runs it there. The thread starts on first use, becomes WebKit's main thread and builds the common atom strings before its first job. Calls from any thread are sent to it and wait for their result, so a program can use the Rust APIs of several crates (parse CSS, build a DOM, decode an image, shape text) from any of its threads.

```rust
use margen_wtf::engine::{self, Initializer};

fn build_tables() { /* one-time native set-up, on the engine thread */ }
static TABLES: Initializer = Initializer::new("my crate: tables", build_tables);

let answer = TABLES.run(|| 6 * 7);        // on the engine thread, after build_tables has run there once
assert_eq!(answer, 42);
```

| Item | What it does |
|---|---|
| `engine::run(job)` | Runs `job` on the engine thread and returns its result. Jobs may borrow from the caller; one called on the engine thread (from another job, or from a native callback during one) runs in place; a panic is resumed on the caller. |
| `engine::Initializer` | Set-up a crate needs once on the engine thread before its native code runs: `webnames`' name tables, `domtree`'s DOM, the DOM layers `markdom` and `svgdom` register. A crate declares it as a `static` and runs its jobs through it (`run`), or calls `ensure()`; an initializer that builds on another calls that one's `ensure()` first. It runs once per process, whichever thread asks. |
| `engine::NativePtr` | A pointer to an engine object, carried into a job (it is only dereferenced there). |
| `engine::is_engine_thread()`, `engine::start()` | Whether the calling thread is the engine thread; start it now, so that no other thread can become WebKit's main thread first. |
| `engine::run_pending(now)` | One pass of the run loop below, on the engine thread. |

The engine thread only runs jobs. It has no event loop: WebKit's timers and the functions dispatched to its main thread run when the host runs the loop, as below. Since the engine thread is WebKit's main thread, attach the run loop inside a job (`engine::run(|| HostLoop::attach())`); a thread of the host's own that attaches first takes the role, and the engine thread then cannot start (every `run` fails with a message saying so).

A few calls stay on the caller's thread because they touch no thread-bound state: `cssparse::tokenize`, `htmlparse::tokenize`, the `gfxtypes` value types, `webnames::is_event_handler_attribute` and `TagName::adjusted_for_svg`, and `domtree`'s localization providers (which have their own lock).

### The host-driven run loop

The run loop is the one that WebKit's timers and main-thread work run on ([src/host_loop.rs](src/host_loop.rs)). In a browser that loop owns the thread and blocks in the operating system's event loop. Margen leaves the event loop to the application (the *host*: a native window, a game engine, a remote surface, a test), so this loop never blocks and never runs on its own:

```rust
use std::time::Instant;
use margen_wtf::{engine, HostLoop};

// The loop belongs to WebKit's main thread, the engine thread: set it up there.
engine::run(|| HostLoop::attach().unwrap().set_waker(|| { /* tell the host's thread to call run_pending */ }));
loop {
    match engine::run_pending(Instant::now()) {
        Some(deadline) => { /* wait until `deadline` or the waker, whichever comes first */ }
        None => { /* nothing scheduled: wait for the waker */ }
    }
}
```

| Item | What it does |
|---|---|
| `HostLoop::attach()` | Makes the calling thread WebKit's main thread (the first caller wins) and returns a handle to its run loop. Call it on the engine thread, inside `engine::run`, in a program that uses other Margen crates. |
| `HostLoop::run_pending(now)` | Fires every timer due by `now`, earliest first, then runs the functions dispatched before the call. Returns when to call it next: `Some(now)` if work is already waiting, the earliest timer deadline, or `None` when nothing is scheduled. One pass; never waits. |
| `HostLoop::set_waker(f)` / `clear_waker()` | `f` is called, possibly from another thread, when the loop gets work that needs an earlier call: a dispatched function, or a timer that is now the first to fire. |
| `HostLoop::set_clock(f)` / `clear_clock()` / `now()` | The clock timers are scheduled against; a fake clock makes timing deterministic in tests. |
| `HostLoop::dispatcher()` → `Dispatcher::dispatch(f)` | Queues `f` from any thread to run on the loop's thread in a later `run_pending`. |
| `Timer::new(&host, f)` | A `RunLoop::Timer`: `start_one_shot`, `start_repeating`, `stop`, `is_active`, `set_priority`. Dropping it stops it. |
| `Observer::new(&host, activities, order, repeating, f)` | A `RunLoop` activity observer, the hook `WebCore::RunLoopObserver` uses: called around each `run_pending` pass (`Entry` and `AfterWaiting` before its work, `BeforeWaiting` and `Exit` after it), once per pass, lower `order` first. Dropping it unregisters it. |

The same entry points exist as C functions (`margen_run_pending_work`, `margen_host_loop_set_waker`, ...; see [src/host_loop.cpp](src/host_loop.cpp)) for hosts written in other languages.

The loop is WTF's generic `RunLoop` backend ([`generic/RunLoopGeneric.cpp`](native/Source/WTF/wtf/generic/RunLoopGeneric.cpp)) with a non-blocking entry point added. GLib's main loop is not used: `glib/RunLoopGLib.cpp` is still in the crate but compiles to nothing unless a build defines `USE_MARGEN_HOST_EVENT_LOOP` to 0. A host that already runs a GLib main loop can drive this loop from a GLib source of its own (call `run_pending` from it and wake the GLib context from the waker); that adapter belongs to the host, not to this crate.

Crates above this one still write `extern crate margen_wtf;` (or use `margen_wtf::LINKED`) so the static library ends up in the final binary.

## What C++ it compiles

[native/sources.txt](native/sources.txt) lists every file. They fall into three groups, and [build.rs](build.rs) compiles each with the flags the engine uses for it:

| Group | Files | Flags |
|---|---|---|
| WTF | 185 `.cpp` files from `Source/WTF/wtf/` (general code, `text/`, `glib/`, `generic/`, `dtoa/`, `posix/`, `unicode/` and a few others) | WTF's own |
| PAL | `Source/WebCore/PAL/pal/`: `ThreadGlobalData.cpp`, `Logging.cpp` and twelve files from `text/` (`TextEncoding`, `TextEncodingRegistry`, `TextCodec` and the codecs, `EncodingTables`) | WebCore's, with PAL's own directory searched first for quoted includes, so `"Logging.h"` and `"ThreadGlobalData.h"` find PAL's headers |
| WebCore | `Source/WebCore/platform/`: `ThreadGlobalData.cpp`, `Timer.cpp`, `ThreadTimers.cpp`, `MainThreadSharedTimer.cpp`, `CommonAtomStrings.cpp` | WebCore's |

All of it goes into one static library, together with the allocator shim, the C entry points of the run loop ([src/host_loop.cpp](src/host_loop.cpp)) and a small C interface over the WebCore and PAL globals ([shim/webcore_base_ffi.cpp](shim/webcore_base_ffi.cpp)) that the crate's tests use. No file depends on the DOM, CSS, style, HTML, loading, page, rendering or SVG code.

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); the PAL and WebCore files above moved here from `cssparse` and `webkit/` on 2026-12-16 (see [DECISIONS.md](../../../docs/DECISIONS.md)), and the crates above reach their headers through this crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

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

Setup (clang 20 and the system development packages) is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup); this crate itself needs only the GLib and ICU ones. To build remotely instead, see [`scripts/margen-build`](../../../scripts/margen-build).

```bash
cargo test -p margen-wtf
```

Each test file is its own test binary, because WebKit has one main thread per process. The engine thread:

| Test | Checks |
|---|---|
| [tests/engine_thread.rs](tests/engine_thread.rs) | Jobs from every thread run on one thread, which is WebKit's main thread with the common atoms in its table; jobs borrow and nest; a panicking job fails its caller only; an initializer runs once, on the engine thread, before the jobs that need it, and may build on another; native pointers cross into jobs; the host drives the run loop on the engine thread: timers fire and dispatched work runs there only when it calls `run_pending`, and the waker is called. |

The run loop:

| Test | Checks |
|---|---|
| [tests/fake_clock_ordering.rs](tests/fake_clock_ordering.rs) | Under a fake clock, timers fire only once the host's time reaches them; those due in the same call fire by priority, then deadline, then the order they were started; repeating timers, timers started from callbacks, cancelled and dropped timers. |
| [tests/cross_thread_wake.rs](tests/cross_thread_wake.rs) | Work dispatched from other threads calls the waker and runs on the loop's thread, each thread's work in order, exactly once; the waker is called for a new earliest timer only; work scheduled inside `run_pending` does not call it. |
| [tests/nothing_runs_without_run_pending.rs](tests/nothing_runs_without_run_pending.rs) | Overdue timers and dispatched work wait for `run_pending`; only one thread can attach the loop. |
| [tests/run_loop_observers.rs](tests/run_loop_observers.rs) | Observers are called once per `run_pending` pass, in `order`: `Entry` and `AfterWaiting` before the pass's work, `BeforeWaiting` and `Exit` after it; never while the host does not call `run_pending`. |
| [tests/no_glib_main_loop.rs](tests/no_glib_main_loop.rs) | A binary that drives the loop contains no `g_main_loop_*`, `g_main_context_*` or `g_source_*` symbol (runs `nm` on itself). |

The WebCore and PAL globals, through the C interface in [shim/webcore_base_ffi.cpp](shim/webcore_base_ffi.cpp):

| Test | Checks |
|---|---|
| [tests/timer.rs](tests/timer.rs) | A one-shot WebCore timer fires exactly once when the host runs the main loop's pending work; a stopped timer never fires. All timer work runs on one dedicated main thread. |
| [tests/thread_global.rs](tests/thread_global.rs) | Each thread has exactly one `ThreadGlobalData`, the same object seen from WebCore and from PAL. |
| [tests/text_encoding.rs](tests/text_encoding.rs) | Round trips through UTF-8, windows-1252, Shift_JIS, GBK and UTF-16LE; the replacement encoding; encoding labels and canonical names. |
| [tests/atoms.rs](tests/atoms.rs) | `initializeCommonAtomStrings()` creates the common atoms, interned in the thread's atom table. |

The rest of WTF is exercised by the tests of the crates above it, `cssparse` and `htmlparse` first.

## Status

Builds on its own; its run-loop, timer, per-thread data, text-encoding and atom tests pass. The engine crates link it, and their tests pass (see the [top-level README](../../../README.md#status)).

WebCore's `RunLoopObserver` (which schedules rendering updates) compiles against the host-driven loop's observers, but its own file (`RunLoopObserverGLib.cpp`) is not in any crate yet: it stays in `webkit/` until the crate that takes it is built. WTF's other GLib helpers (file system, URLs, time zones, `GRefPtr`) still link GLib; see [STUBS.md](../../../docs/STUBS.md).
