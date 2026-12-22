# Internal crates

Plumbing. Everything here is modular and tested like any other crate, but nobody needs to pick one directly: they come in with the crates that need them.

| Crate | What it does |
|---|---|
| [`margen-wtf`](margen-wtf/README.md) | WebKit's C++ standard library (strings, containers, smart pointers), the engine thread and the run loop your program drives |
| [`webnames`](webnames/README.md) | Tables of HTML, SVG and XML element and attribute names |
| [`webdata`](webdata/README.md) | URLs, MIME types, origins, HTTP values, text decoding |
| [`gfxtypes`](gfxtypes/README.md) | Geometry, colours, colour spaces, transforms, paths and filter operations: the drawing values, without drawing |
| [`fontvalues`](fontvalues/README.md) | Font values: font descriptions, families, weights, feature settings, text flags. No fonts are loaded here |
| [`margen-skia`](margen-skia/README.md) | The Skia graphics library (the one Chrome and Android draw with), built once for the crates that draw |
| [`margen-platform`](margen-platform/README.md) | Everything the engine takes from outside itself, as one `no_std` interface a host implements: clocks, random bytes, memory pages, stack bounds, and optionally threads, locks and fonts. The hosts are in [`crates/hosts/`](../hosts/README.md) |
| [`margen-build`](margen-build/README.md) | The build helper every crate's `build.rs` uses to compile its C++ |
| [`margen-abi`](margen-abi/README.md) | The C ABI runtime the language bindings share: handles, strings, errors, callbacks, threads |
| [`margen-bindgen`](margen-bindgen/README.md) | The generator that turns WebIDL into the C ABI and the language bindings |
| [`margen-docgen`](margen-docgen/README.md) | The generator of the API reference site, per-language pages, editor files and `llms.txt`, from `docs/reference` and the WebIDL |
| [`engine-tests`](engine-tests/README.md) | Tests that run several crates together in one program |
| [`leaf-compare`](leaf-compare/README.md) | Tests that run the standards' URL and text encoding data through WebKit's parsers and through the Rust ecosystem's |

The READMEs here are short and plain on purpose. The crates you use are listed under [the crates](../../README.md#the-crates) in the main README, and the [support crates](../support/README.md) (fonts, images, resource loading) have their own page.
