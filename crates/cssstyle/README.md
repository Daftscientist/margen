# cssstyle

**Computed style for every element: selector matching, the cascade and media queries, resolved the way WebKit does it.**

[![Pipeline step 2 of 4: Style](https://img.shields.io/badge/pipeline-2_of_4_%C2%B7_Style-B6DE39?labelColor=181B17)](../../README.md)
[![Status: first part works](https://img.shields.io/badge/status-first_part_works-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-compiles)

Where it sits: Document › **Style** › Layout › Paint. See the [pipeline graphic](../../README.md) at the top of the main README.

A style sheet says what should apply; computing style decides what does. For every element, this crate collects the rules whose selectors match, orders the declarations by origin, importance, specificity and order, substitutes custom properties, and turns each value into a computed value: `2em` becomes `32px`, `color: inherit` becomes the parent's colour, and a media query decides whether its rules count at all. It is the same C++ that WebKit runs, working on a document from [`domtree`](../domtree/README.md) and [`markdom`](../markdom/README.md).

Stop here when you want computed styles without any layout: linters, scrapers, theming tools.

## Example

Parse a page, find an element with a selector, and read its computed style for an 800 by 600 viewport. This is the documentation example in [src/lib.rs](src/lib.rs), so `cargo test -p cssstyle` runs it.

```rust
use domtree::Document;
let doc = Document::new("http://example.test/");
cssstyle::set_viewport(&doc, 800, 600);
markdom::parse_html_document(&doc, "<style>p { margin-left: 2em; width: 10vw } \
    @media (min-width: 700px) { p { color: green } }</style><p>hi</p>").unwrap();
let p = doc.node().query_selector("p").unwrap().unwrap();
assert_eq!(cssstyle::computed_value(&p, "display").unwrap(), "block");
assert_eq!(cssstyle::computed_value(&p, "margin-left").unwrap(), "32px");
assert_eq!(cssstyle::computed_value(&p, "width").unwrap(), "80px");
assert_eq!(cssstyle::computed_value(&p, "color").unwrap(), "rgb(0, 128, 0)");
```

```bash
cargo test -p cssstyle
```

## What it takes and gives

| Takes | Gives |
|---|---|
| A document with `<style>` elements and `style` attributes (built with `domtree`, or parsed with `markdom`) | Each element's computed style |
| An `Environment`: viewport size, page zoom, device pixel ratio, colour scheme and media type | Viewport units (`vw`, `vh`, `vmin`, `vmax` and the small, large and dynamic variants), the viewport and display media features (`width`, `height`, `resolution`, `prefers-color-scheme`, `@media print`...), `color-scheme` and `light-dark()`, and borders snapped to device pixels |
| Edits through the CSSOM (`insertRule`, `deleteRule`, a rule's or an element's `style`, a sheet's `disabled`) | Computed styles that follow them |
| An element and a property name | The computed value, written as `getComputedStyle` writes it: a longhand, a shorthand or a custom property |

Fonts come from [`textshape`](../support/textshape/README.md): font-size keywords, `larger` and `smaller`, the default size of monospace text, and family lists.

There is no box tree here. Style is resolved on demand, element by element, as `getComputedStyle` resolves it for an element that has no box. You get computed values, not used values that need layout: a `width: 50%` stays `50%`.

## What works today, and what is planned

**Works today** (the first part, tested on its own):

- The user agent and author style sheets, `<style>` elements and `style` attributes.
- Selector matching, including structural and attribute pseudo-classes, specificity, `!important` and the order of rules.
- Inheritance and the computed value of colours, lengths (`em`, `rem`, `%`, viewport units), font sizes and families.
- Custom properties and `var()`.
- Media queries against the environment you give: viewport size, `prefers-color-scheme`, `print`, resolution, page zoom.
- The environment itself, set by the host and changeable at any time: a dark colour scheme (`color-scheme: light dark`, `light-dark()` and the system colours follow it), the print media type, page zoom and the device pixel ratio.
- Edits made only through the CSSOM (`insertRule`, `deleteRule`, a rule's `style` setters, an element's `style`, disabling a sheet): styles already computed are resolved again on their next read.
- Changes to the tree and to `<style>` text: styles already computed are resolved again on their next read.

**Planned:**

- Used values (the real width of a `width: 50%` box). They come from [`boxlayout`](../boxlayout/README.md) once layout feeds them back.
- Container queries, anchor positioning and `position-try`. Today they behave as for elements that have no box.
- Interaction pseudo-classes such as `:hover` and `:active`, which need the events of the planned `pagerun`.
- More environment settings: forced colours, contrast and motion preferences, a pointer and hover. Today the screen is an 8-bit sRGB display with no pointer.
- Loads that style starts (`@font-face` sources, `background-image` URLs, `@import`). Nothing is fetched yet, so a web font never arrives and the family list falls back.
- Animations and transitions: their properties are computed, and [`animtimeline`](../animtimeline/README.md) runs them.

The precise limits, and why each exists, are in [docs/STUBS.md](../../docs/STUBS.md) ("cssstyle"); the plan for the rest is in [docs/plans/cssstyle.md](../../docs/plans/cssstyle.md).

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `computed_value(&Node, property) -> Result<String, StyleError>` | The computed value of a property of a connected element. The element's style (and its ancestors', when missing or out of date) is resolved first. Custom properties are named with their `--`. |
| `StyleError` | `NotStyled` (not an element in a document tree) or `UnknownProperty`. |
| `Environment`, `ColorScheme`, `MediaType` | The screen and window a document is shown on: `width` and `height` (before zoom), `page_zoom`, `device_pixel_ratio`, `color_scheme` and `media_type`. `Environment::new(width, height)` is a light screen at 100% with a ratio of 1. |
| `set_environment(&Document, &Environment)` | Gives the document its environment, replacing an earlier one. Until it has one, viewport units compute to zero and media queries with viewport features do not match. Styles computed so far are resolved again on their next read. Refuses a zoom or ratio that is not above zero. |
| `environment(&Document) -> Option<Environment>` | The environment the document was given. |
| `set_viewport(&Document, width, height)` | Changes the viewport size and keeps the rest of the environment (a light screen at 100% if there was none). |
| `cssom::StyleSheet`, `cssom::StyleDeclaration`, `cssom::inline_style` | The CSSOM edits that change style: `insert_rule`, `delete_rule`, `disabled` and `set_disabled` of a `<style>` element's sheet, and `set_property`, `remove_property` and `property` of a rule's `style` or of `element.style`. Failures carry the `DOMException` code of the web (12 for `SyntaxError`, 1 for `IndexSizeError`). |
| `STYLE_LAYER` | The engine-thread initializer (`margen_wtf::engine::Initializer`) that installs the style theme (Adwaita's system colours and form control styles) and registers the style layer. Every call above runs after it. Ensure it, or call `set_viewport`, before inserting style sheets into a document: a style sheet inserted while no style layer is registered is not seen later. |

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`domtree`](../domtree/README.md), [`svgdom`](../svgdom/README.md) (SVG elements, and the style and animation data headers it holds), [`cssparse`](../cssparse/README.md), [`textshape`](../support/textshape/README.md) (with Skia's headers, which the font headers include), [`resload`](../support/resload/README.md), [`markdom`](../markdom/README.md) (its test build only) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of the crates above. |

## Inside: the C++ it compiles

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

The C functions that Rust calls in the C++ are declared once, in [include/margen/cssstyle.h](include/margen/cssstyle.h). The C++ shim includes that header, so the compiler rejects a definition that does not match, and the Rust declarations in the `sys` module are generated from it when the crate builds ([architecture](../../docs/ARCHITECTURE.md#the-c-header)).

## Build and test

```bash
cargo build -p cssstyle   # compiles
cargo test -p cssstyle    # links and passes
```

Setup is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

Tests: [tests/environment.rs](tests/environment.rs) covers the colour scheme (`prefers-color-scheme`, `color-scheme`, `light-dark()`, system and link colours), the print media type, the device pixel ratio (`resolution` and border snapping) and page zoom (viewport units and queries). [tests/cssom.rs](tests/cssom.rs) covers inserted and deleted rules, rule and element declarations, custom properties, disabled sheets and the errors of the CSSOM. [tests/style.rs](tests/style.rs) covers display from the user agent and author style sheets, colours, font sizes and families, lengths in `em`, `rem`, `%` and viewport units, inheritance, the cascade with specificity and `!important`, structural and attribute pseudo-classes, media queries on the viewport width, custom properties and `var()`, changes to the tree, and errors. The example above runs as a documentation test.
