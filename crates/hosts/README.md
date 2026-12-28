# Hosts

What the engine takes from the operating system, implemented outside the engine. The crates under [`crates/`](../) know no operating system: they ask [`margen-platform`](../internal/margen-platform/README.md) for threads, locks, clocks, memory pages, stack bounds, fonts, files, the time zone and random bytes, and a host answers. Window, input and drawing adapters are hosts too, in the wider sense of [ARCHITECTURE.md](../../docs/ARCHITECTURE.md#hosts-windows-and-platforms-stay-outside); the ones here are the platform hosts.

| Crate | What it does |
|---|---|
| [`margen-host-std`](margen-host-std/README.md) | The ready-made host for Linux, macOS and Windows, on Rust's `std`. The engine links it by default and it installs itself when the program starts |
| [`margen-host-test`](margen-host-test/README.md) | A host with no operating system and no `std`: a clock you move, seeded random bytes, fonts you add. For tests, and the proof that the engine runs without an operating system |

A program for another kind of target (a microcontroller, a console, a sandbox) writes its own host: one `impl margen_platform::Platform`, installed with `margen_platform::install` before the engine is used. Build the engine without the default host with `default-features = false` on `margen-wtf` and on each Margen crate the program uses: each has a `std-host` default feature that passes the host on.

Hosts may use anything; the core crates may not depend on them. [`scripts/check-core-portable.py`](../../scripts/check-core-portable.py) enforces both sides.
