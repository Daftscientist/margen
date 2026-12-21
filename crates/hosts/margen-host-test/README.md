# margen-host-test

A [`margen-platform`](../../internal/margen-platform/README.md) host with no operating system and no `std`: everything it gives is made up and under the test's control.

A host crate, for tests. It is also the proof that the engine's platform layer needs no operating system: it builds for `thumbv7em-none-eabihf` and `wasm32-unknown-unknown`, and its tests run every service through it.

## What it gives

| Service | How |
|---|---|
| Clocks | Both start at fixed values (the wall clock at `DEFAULT_WALL_START`, 2026-01-01) and move only when the test calls `advance` or `set_wall`, or when the engine waits (`idle` advances the clock by the time asked) |
| Random bytes | A seeded generator (`seed`), so runs repeat. Not of cryptographic quality, which is fine for tests. `without_random()` makes a host that has none, to test that path |
| Memory pages | Zeroed, aligned allocations from the global allocator |
| Stack bounds | `DEFAULT_STACK_SIZE` (256 KiB, or `set_stack_size`) below the point of the first query |
| Threads | None: the engine runs single-threaded on it |
| Fonts | The ones the test adds with `add_font` |

## Rust API

In [src/lib.rs](src/lib.rs): `TestHost`, with `new`, `without_random`, `advance`, `set_wall`, `seed`, `set_stack_size` and `add_font`.

```rust
use margen_host_test::TestHost;

static HOST: TestHost = TestHost::new();
margen_platform::install(&HOST).unwrap();
HOST.advance(1_000_000);
assert_eq!(margen_platform::time::monotonic_nanos(), 1_000_000);
```

## Crates it pulls in

Only [`margen-platform`](../../internal/margen-platform/README.md).

Original Margen code, licensed MIT OR Apache-2.0.

## Build and test

```bash
cargo test -p margen-host-test
cargo build -p margen-host-test --target thumbv7em-none-eabihf
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). [tests/no_os.rs](tests/no_os.rs) runs every service, the single-threaded locks, conditions and thread-local storage, and the C functions through this host.
