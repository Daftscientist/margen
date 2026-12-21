# leaf-compare

Runs the standards' test data through WebKit's own parsers and through the Rust ecosystem's, side by side.

An internal crate with no library code: it is its tests. They take the URL Standard's and the Encoding Standard's data (from [`webleaf`](../../support/webleaf/README.md)'s [tests/data](../../support/webleaf/tests/data)) and give each case to [`webdata`](../webdata/README.md), which is WebKit's URL parser and text decoders as the engine uses them, and to `webleaf`, which wraps the `url` and `encoding_rs` crates. Each test prints how many cases each side gets right and fails if either number changes, so the figures in [docs/cut/leaf-components.md](../../../docs/cut/leaf-components.md) stay true.

| Test | Compares |
|---|---|
| [tests/url.rs](tests/url.rs) | Whether an input parses and what it serializes to, for the URL constructor data and the two international domain name files |
| [tests/encoding.rs](tests/encoding.rs) | Every character of every legacy encoding's index table, through the decoders |

## Build and test

```bash
cargo test -p leaf-compare
```

It needs everything `webdata` needs (the engine's C++ is built), so on a laptop use `scripts/margen-build leaf-compare`.
