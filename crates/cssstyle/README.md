# cssstyle

WebKit's style resolution on a [`domtree`](../domtree/README.md) document: selector matching, the cascade, the style builder and computed style, with media queries and viewport units measured against a viewport you give. No render tree, layout, painting or page.

## What it is

A style sheet says what should apply; computing style decides what does. For every element, WebKit collects the rules whose selectors match it, orders the declarations by origin, importance, specificity and order, substitutes custom properties, and turns each value into a computed value: `2em` becomes `32px`, `color: inherit` becomes the parent's colour, a media query decides whether its rules count at all. This crate is that code, the same C++ the browser runs, working on a document from `domtree` and `markdom`.

It also registers the DOM's style layer: once it is linked and initialized, a document collects its style sheets, `<style>` and `style` attributes take effect, and `getComputedStyle`-style queries have answers. Without this crate the DOM answers "no style".

There is no render tree. Style is resolved on demand, element by element, as `getComputedStyle` resolves it for an element that has no box: the values are computed values, never used values that need layout (a `width: 50%` stays `50%`).

## What it takes and gives

| Takes | Gives |
|---|---|
| A document with `<style>` elements and `style` attributes (built with `domtree`, or parsed with `markdom`) | Each element's computed style |
| A viewport size in CSS pixels | Viewport units (`vw`, `vh`, `vmin`, `vmax`, and the small, large and dynamic variants) and the viewport media features (`width`, `height`, `aspect-ratio`, `orientation`, `device-width`...) |
| An element and a property name | The computed value, serialized as `getComputedStyle` serializes it: a longhand, a shorthand, or a custom property |

Fonts come from [`textshape`](../support/textshape/README.md): font-size keywords, `larger` and `smaller`, the default fixed font size of monospace text, and family lists.

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `computed_value(&Node, property) -> Result<String, StyleError>` | The computed value of a property of a connected element. The element's style (and its ancestors', when missing or out of date) is resolved first. Custom properties are named with their `--`. |
| `StyleError` | `NotStyled` (not an element in a document tree) or `UnknownProperty`. |
| `set_viewport(&Document, width, height)` | Gives the document a viewport. Until it has one, viewport units compute to zero and media queries with viewport features do not match. Styles computed so far are resolved again on their next read. |
| `STYLE_LAYER` | The engine-thread initializer (`margen_wtf::engine::Initializer`) that installs the style theme (Adwaita's system colours and form control styles) and registers the style layer. Every call above runs after it. Ensure it, or call `set_viewport`, before inserting style sheets into a document: a style sheet inserted while no style layer is registered is not seen later. |

```rust
use domtree::Document;
let doc = Document::new("http://example.test/");
cssstyle::set_viewport(&doc, 800, 600);
markdom::parse_html_document(&doc, "<style>p { margin-left: 2em; width: 10vw } @media (min-width: 700px) { p { color: green } }</style><p>hi</p>").unwrap();
let p = doc.node().query_selector("p").unwrap().unwrap();
assert_eq!(cssstyle::computed_value(&p, "margin-left").unwrap(), "32px");
assert_eq!(cssstyle::computed_value(&p, "width").unwrap(), "80px");
assert_eq!(cssstyle::computed_value(&p, "color").unwrap(), "rgb(0, 128, 0)");
```

## What C++ it compiles

326 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `style/` | 68 | The resolver, rule sets and selector matching, the cascade, the style builder and adjuster, scopes and invalidation, media query evaluation, the DOM style layer (`StyleDOMServices`), the renderer-free update driver and the standalone viewport |
| `style/conversion/` | 113 | CSS values to style values |
| `style/values/`, `style/calc/` | 81 | The style values that `cssparse` does not already hold |
| `style/computed/` | 35 | Computed style storage and comparison |
| `style/fonts/`, `style/query/`, `style/theme/` | 16 | `@font-face` and the font selector, media and container query evaluation, the Adwaita style theme |
| `platform/`, `loader/cache/` | 8 | The Adwaita theme, composite operations and keyframe interpolation, cached fonts, the CSS resource slots and SVG document references |
| generated | 5 | The style builder, computed style properties, the property extractor, the changed animatable properties and the interpolation wrappers, generated from the CSS property definitions |

Plus [shim/cssstyle_ffi.cpp](shim/cssstyle_ffi.cpp), the bridge between Rust and C++.

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

As in `domtree`, setting `MARGEN_NATIVE_ONLY` to a path substring compiles only the matching files, as a quick compile check.

## Dependencies

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`domtree`](../domtree/README.md), [`svgdom`](../svgdom/README.md) (SVG elements, and the style and animation data headers it holds), [`cssparse`](../cssparse/README.md), [`textshape`](../support/textshape/README.md) (with Skia's headers, which the font headers include), [`resload`](../support/resload/README.md), [`markdom`](../markdom/README.md) (its test build only) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of the crates above. |

## Build and test

```bash
cargo build -p cssstyle   # compiles
cargo test -p cssstyle    # links and passes
```

Setup is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

Tests: [tests/style.rs](tests/style.rs) (12 tests: display from the user agent and author style sheets, colours, font sizes and families, lengths in `em`, `rem`, `%` and viewport units, inheritance, the cascade with specificity and `!important`, structural and attribute pseudo-classes, media queries on the viewport width, custom properties and `var()`, changes to the tree, errors).

## Status

**First part: builds and passes its tests on its own** (`margen-build cssstyle`, 2026-12-17: 13 tests, `style.rs` 12 and a doctest). What it does not do yet, and why, is in [STUBS.md](../../docs/STUBS.md) ("cssstyle"); the plan for the rest is in [docs/plans/cssstyle.md](../../docs/plans/cssstyle.md).
