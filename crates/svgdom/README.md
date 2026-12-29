# svgdom

**WebKit's SVG elements on top of the DOM: their classes, attributes and lengths. The crate itself draws nothing.**

[![Pipeline 1 of 4 · Document](https://img.shields.io/badge/pipeline-1_of_4_%C2%B7_Document-B6DE39?labelColor=181B17)](../../README.md)
[![Status: done](https://img.shields.io/badge/status-done-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-compiles)

Where it sits: **Document** › Style › Layout › Paint (the SVG elements; the whole engine draws them, a program built from the crates cannot yet). The main README shows [the four parts](../../README.md#use-all-of-it-or-one-part).

An SVG element is more than a node with attributes. `<svg viewBox="0 0 100 50">` has a parsed `viewBox`, `<rect transform="rotate(45)">` has a transform matrix, and `width="50%"` means a number that depends on the element's context. WebKit implements each SVG element as its own C++ class that parses and exposes these values. This crate contains those classes and the SVG DOM that JavaScript has in a browser, so you can build SVG trees, change them as objects and read their geometry without a renderer. Where an SVG element would normally ask the rendering or style code something, it asks the layer registry that [`domtree`](../domtree/README.md) provides, and gets a neutral answer when no rendering crate is linked.

It has no parser. Build the tree with this crate's `create_svg_element`, or parse markup with [`markdom`](../markdom/README.md). Stop here when you want SVG documents as data: icon tools, geometry readers.

## Example

Create an `<svg>` element, give it a `viewBox` and read the parsed numbers back. This is the documentation example in [src/lib.rs](src/lib.rs), so `cargo test -p svgdom` runs it.

```rust
use domtree::Document;
let doc = Document::new("http://example.test/");
let svg = svgdom::create_svg_element(&doc, "svg").unwrap();
svg.set_attribute("viewBox", "0 0 100 50").unwrap();
assert_eq!(svgdom::view_box(&svg), Some([0.0, 0.0, 100.0, 50.0]));
```

```bash
cargo test -p svgdom
```

## What it takes and gives

| Takes | Gives |
|---|---|
| A `domtree::Document` and an SVG element name | An element of the matching SVG class |
| An SVG element | Its parsed `viewBox` or `transform` |
| An SVG length (`"50%"`, `"2em"`, `"10px"`) and an element for context | The length in user units, or its canonical text |
| An SVG element as an object of the web API | Its interface: `width.baseVal`, `transform.baseVal`, `getTotalLength()`, `getPathData()` and the rest |

## What works today, and what is planned

**Works today:**

- The SVG element classes, their serialization, `viewBox`, `transform` and length resolution.
- **The SVG DOM**, the interfaces of SVG 2 that a browser gives JavaScript: every element's own interface, attributes as objects that follow the markup and change it (`SVGLength`, `SVGTransformList`, `SVGNumberList` and the others), and the values an `<svg>` element makes. It is in the API of Rust, C, C++, Python and Bun, as the group `svg`.
- **Links** (`<a>`) with the parts of their address, as in HTML: `protocol`, `host`, `pathname`, `hash` and the others.
- **Geometry without a renderer**: `getTotalLength()` and `getPointAtLength()` of every shape, also of one that is not in a document.
- **Path data** as a list of commands: `getPathData()`, `setPathData()` and `getPathSegmentAtLength()`.
- **Filter primitives** (`feBlend`, `feFlood` and the rest) as data: everything a filter effect is built from, with its defaults, as text and as objects. The effects draw, so painting builds them.
- It also holds shared headers that lower crates need: the style, render-input and animation data headers that [`cssstyle`](../cssstyle/README.md), [`animtimeline`](../animtimeline/README.md) and [`boxlayout`](../boxlayout/README.md) include. This follows the rule that each file lives in the lowest crate that needs it.

**Drawing SVG works in the whole-engine build, not in a program built from the crates.** The whole engine lays out and paints an `<svg>` in a page, SVG documents and SVG images: shapes, text, gradients, patterns, markers, clip paths, masks, filters and `<foreignObject>`. The engine job runs the web-platform-tests of SVG on it, and the README has [how many pass](../../README.md#web-platform-tests-results). The renderers belong to [`rendertree`](../rendertree/README.md), which builds them, and the painters to [`paintcompose`](../paintcompose/README.md), which does not build on its own yet. What draws, what does not and what comes next is in [the SVG plan](../../docs/plans/svgdom.md).

**Left out by decision** ([docs/DECISIONS.md](../../docs/DECISIONS.md#2026-12-28-the-svg-dom-is-complete-svgdom-complete)):

- SVG's own animation elements (`<animate>`, `<set>` and the others) do not run. CSS animations of SVG elements do, in the whole engine.
- The CSS property `d` is off, as in WebKit. The attribute works.
- What SVG 2 removed: `SVGPathSeg`, `SVGViewSpec`, `SVGFontElement` and `SVGTRefElement`.
- The computed style does not show the `transform` attribute, except on an outermost `<svg>`. The drawing does.

What needs layout (`getBBox()`, `getScreenCTM()`, the text metrics) or the drawing library (`isPointInFill()`) says so with an error when the program does not have it.

## Rust API

The SVG DOM is in `svgdom::web::svg`, generated from WebKit's interface descriptions by [`margen-bindgen`](../internal/margen-bindgen/README.md) into [webapi/](webapi/), with the same rules as the DOM and HTML groups ([docs/BINDINGS.md](../../docs/BINDINGS.md)). Programs normally use it through the [`margen`](../margen/README.md) crate.

[src/lib.rs](src/lib.rs) adds a few functions on `domtree::Node`s, for a program that has no other use for the web API:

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

The crate registers the SVG namespace (the SVG element factory and document extensions) once, before its first call (its `SVG_NAMESPACE` initializer), and runs its C functions on the process's one engine thread ([`margen_wtf::engine`](../internal/margen-wtf/README.md#the-engine-thread)).

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`cssparse`](../cssparse/README.md), [`domtree`](../domtree/README.md), [`markdom`](../markdom/README.md), [`margen-abi`](../internal/margen-abi/README.md) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | That of `margen-wtf` (ICU). HarfBuzz and libxml2 headers must be installed. |

## Inside: the C++ it compiles

135 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `svg/` | 123 | The SVG element classes, lengths, transforms, path data |
| `svg/properties/`, `svg/animation/` | 7 | Animated-attribute plumbing the element classes are built on |
| `animation/` | 1 | `WebAnimationTime.cpp`, the time type of animations (used by `animtimeline`) |
| `layout/` | 3 | Shared layout code that lower crates need: queries on layout boxes, inline display lines and simple text measuring |
| generated | 1 | `SVGElementFactory.cpp` |

Plus [shim/svgdom_ffi.cpp](shim/svgdom_ffi.cpp), the bridge between Rust and C++.

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

As in `domtree`, setting `MARGEN_NATIVE_ONLY` to a path substring compiles only the matching files, as a quick compile check.

The C functions that Rust calls in the C++ are declared once, in [include/margen/svgdom.h](include/margen/svgdom.h). The C++ shim includes that header, so the compiler rejects a definition that does not match, and the Rust declarations in the `sys` module are generated from it when the crate builds ([architecture](../../docs/ARCHITECTURE.md#the-c-header)).

## Build and test

```bash
cargo build -p svgdom   # compiles
cargo test -p svgdom    # links and passes
```

Setup (clang 20 and the ICU, HarfBuzz and libxml2 development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

Tests: [tests/svg.rs](tests/svg.rs) covers element classes and serialization, `viewBox`, `transform` and length resolution; [tests/web_api.rs](tests/web_api.rs) covers the SVG DOM: every interface, animated attributes, links, the geometry of shapes, path data and the filter primitives. The example above runs as a documentation test. How SVG is drawn is tested on the whole engine, in the "SVG" area of the [web-platform-tests](../../tests/wpt/README.md).

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
