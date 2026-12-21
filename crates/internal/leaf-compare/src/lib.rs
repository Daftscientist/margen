//! Nothing to use here: this crate exists for its tests, which run the standards' test data through `webdata` (WebKit's
//! URL parser and text decoders, as the engine uses them) and through `webleaf` (the Rust ecosystem's), so the two are
//! measured on the same input by the same code. The results are recorded in docs/cut/leaf-components.md.
