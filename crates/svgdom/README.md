# svgdom

WebKit's SVG elements on top of [`domtree`](../domtree/README.md): the SVG element classes, parsing of their attributes (`viewBox`, `transform`, lengths), and resolving lengths to numbers. No SVG rendering, no filters, no style computation.

## What it is

An SVG element is more than a node with attributes. `<svg viewBox="0 0 100 50">` has a parsed `viewBox`, `<rect transform="rotate(45)">` has a transform matrix, and `width="50%"` means a number that depends on the element's context. WebKit implements each SVG element as its own C++ class that parses and exposes these values. This crate contains those classes, so you can build SVG trees and read their geometry without a renderer.

Where an SVG element would normally ask the rendering or style code something, it asks the layer registry that `domtree` provides, and gets a neutral answer when no rendering crate is linked (see [domtree](../domtree/README.md#what-it-is)).

## What it takes and gives

| Takes | Gives |
|---|---|
| A `domtree::Document` and an SVG element name | An element of the matching SVG class |
| An SVG element | Its parsed `viewBox` or `transform` |
| An SVG length (`"50%"`, `"2em"`, `"10px"`) and an element for context | The length in user units, or its canonical text |

It does not parse SVG files on its own. Build the tree with this crate's `create_svg_element`, or parse markup with [`markdom`](../markdom/README.md).

## Rust API

Everything is in [src/lib.rs](src/lib.rs). It is a thin, hand-written test surface; elements are `domtree::Node`s, so you use the `domtree` API for everything else.

| Item | What it does |
|---|---|
| `create_svg_element(&Document, name) -> Option<Node>` | `document.createElementNS(svgNamespace, name)`. A known name gets its SVG class; an unknown one gets a plain `SVGElement`. |
| `kind(&Node) -> i32` | `2` for an `<svg>` element, `1` for any other SVG element, `0` otherwise. |
| `view_box(&Node) -> Option<[f32; 4]>` | `[x, y, width, height]` of an `<svg>` element's `viewBox`. `None` if missing, malformed or negative. |
| `transform(&Node) -> Option<[f64; 6]>` | The matrix `[a, b, c, d, e, f]` of a graphics element's `transform` (identity when unset). `None` for elements that cannot have one. |
| `resolve_length(&Node, text, LengthMode) -> Option<f32>` | Parse a length and convert it to user units, using the element as context. |
| `LengthMode` | `Width`, `Height` or `Other`: the direction a percentage is measured along. |
| `normalize_length(text) -> Option<String>` | The canonical text of a length, or `None` if it does not parse. |
| `SVG_NAMESPACE` | The engine-thread initializer (`margen_wtf::engine::Initializer`) that registers the SVG namespace with the DOM; every call above runs after it. Ensure it before parsing markup that contains SVG with `markdom`, or the parser makes plain elements. |

```rust
use domtree::Document;
let doc = Document::new("http://example.test/");
let svg = svgdom::create_svg_element(&doc, "svg").unwrap();
svg.set_attribute("viewBox", "0 0 100 50").unwrap();
assert_eq!(svgdom::view_box(&svg), Some([0.0, 0.0, 100.0, 50.0]));
```

## What C++ it compiles

129 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `svg/` | 121 | The SVG element classes, lengths, transforms, path data |
| `svg/properties/`, `svg/animation/` | 7 | Animated-attribute plumbing the element classes are built on |
| generated | 1 | `SVGElementFactory.cpp` |

Plus [shim/svgdom_ffi.cpp](shim/svgdom_ffi.cpp), the bridge between Rust and C++.

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

As in `domtree`, setting `MARGEN_NATIVE_ONLY` to a path substring compiles only the matching files, as a quick compile check.

## Dependencies

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`cssparse`](../cssparse/README.md), [`domtree`](../domtree/README.md), [`markdom`](../markdom/README.md) (its test build only) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU). GLib, HarfBuzz and libxml2 headers must be installed. |

## Build and test

```bash
cargo build -p svgdom   # compiles
cargo test -p svgdom    # links and passes
```

Setup (clang 20 and the GLib, ICU, HarfBuzz and libxml2 development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

Tests: [tests/svg.rs](tests/svg.rs) (4 tests: element classes and serialization, `viewBox`, `transform`, length resolution).

## Status

**Builds and passes its tests on its own** (`margen-build svgdom`, 2026-12-17: 5 tests, `svg.rs` 4 and a doctest). The crate registers the SVG namespace (the SVG element factory and document extensions) once, before its first call (its `SVG_NAMESPACE` initializer; a program that parses SVG markup with `markdom` ensures it first), and runs its C functions on the process's one engine thread ([`margen_wtf::engine`](../internal/margen-wtf/README.md#the-engine-thread)).

The SVG filter primitive elements (`feBlend`, `feFlood`, ...) keep their attributes, but their filter effects are built by the render layer, which is not in a crate yet: without it `filterEffect()` is null ([STUBS.md](../../docs/STUBS.md), "Stage 1 tests"). How the tests were made to pass: [docs/plans/stage1-link.md](../../docs/plans/stage1-link.md) ("The tests pass").
