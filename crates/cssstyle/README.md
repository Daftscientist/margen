# cssstyle

**Computed style for every element: selector matching, the cascade and media queries, resolved the way WebKit does it.**

[![Pipeline step 2 of 4: Style](https://img.shields.io/badge/pipeline-2_of_4_%C2%B7_Style-B6DE39?labelColor=181B17)](../../README.md)
[![Status: works on its own, without layout](https://img.shields.io/badge/status-works_on_its_own%2C_without_layout-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-compiles)

Where it sits: Document › **Style** › Layout › Paint. The main README shows [the four parts](../../README.md#use-all-of-it-or-one-part).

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

The same document through the CSS object model, with the web's names in snake case: `getComputedStyle()`, a constructed and adopted style sheet, and `matchMedia()` with a change listener. The documentation example of the `cssom` module makes the same calls and runs as a test.

```rust
use cssstyle::cssom::{self, StyleSheet, StyleSheetInit};
let style = cssom::get_computed_style(&p, "").unwrap();
let theme = StyleSheet::new(&doc, &StyleSheetInit::default()).unwrap();
theme.replace_sync("p { color: blue }").unwrap();
cssom::set_adopted_style_sheets(&doc.node(), &[theme]).unwrap();
assert_eq!(style.property("color").unwrap(), "rgb(0, 0, 255)");

let wide = cssom::match_media(&doc, "(min-width: 700px)").unwrap();
let _listener = wide.add_change_listener(|change| println!("{} now {}", change.media, change.matches));
cssstyle::set_viewport(&doc, 600, 600); // prints "(min-width: 700px) now false"
```

```bash
cargo test -p cssstyle
```

## What it takes and gives

| Takes | Gives |
|---|---|
| A document with `<style>` elements and `style` attributes (built with `domtree`, or parsed with `markdom`) | Each element's computed style |
| An `Environment`: viewport size, page zoom, device pixel ratio, colour scheme, media type, contrast, reduced motion, forced colours and pointing devices | Viewport units (`vw`, `vh`, `vmin`, `vmax` and the small, large and dynamic variants), the viewport and display media features (`width`, `height`, `resolution`, `prefers-color-scheme`, `prefers-contrast`, `pointer`, `@media print`...), `color-scheme` and `light-dark()`, and borders snapped to device pixels |
| Edits through the CSSOM: `insertRule` and `deleteRule`, a rule's or an element's `style`, a sheet's `disabled` and `media`, constructed sheets (`replaceSync`) and `adoptedStyleSheets`, `CSS.registerProperty()` | Computed styles that follow them |
| An element and a property name | The computed value, written as `getComputedStyle` writes it: a longhand, a shorthand or a custom property |
| An element and a pseudo-element | `getComputedStyle()`: a live, read-only declaration block of every property, and typed values (`computedStyleMap().get()`) |
| A media query | `matchMedia()`: whether it matches now, and a change event each time a new environment changes the answer |

Fonts come from [`fontcore`](../support/fontcore/README.md): font-size keywords, `larger` and `smaller`, the default size of monospace text, and family lists.

There is no box tree here. Style is resolved on demand, element by element, as `getComputedStyle` resolves it for an element that has no box. You get computed values, not used values that need layout: a `width: 50%` stays `50%`. `get_computed_style` also makes the changes that a script sees in a browser and that need no layout: `line-height: 2` reads as a length, and `min-width: auto` as `0px` where it has no effect.

## What works today, and what is planned

The crate is complete, except what needs a laid-out page: the [table below](#what-is-not-here) says what that is, and what else comes from another crate.

**Works today**, tested on its own:

- The user agent and author style sheets, `<style>` elements and `style` attributes.
- Selector matching, including structural and attribute pseudo-classes, specificity, `!important` and the order of rules.
- Inheritance and the computed value of colours, lengths (`em`, `rem`, `%`, viewport units), font sizes and families.
- Custom properties and `var()`.
- Media queries against the environment you give: viewport size, resolution, page zoom, `print`, the user's preferences, `pointer` and `hover`.
- The properties of animations and transitions. [`animtimeline`](../animtimeline/README.md) runs them.
- The environment itself, set by the host and changeable at any time: a dark colour scheme (`color-scheme: light dark`, `light-dark()` and the system colours follow it), the print media type, page zoom, the device pixel ratio, contrast, reduced motion, forced colours, and one or two pointing devices.
- Shadow roots: their `<style>` elements and adopted sheets, `:host`, `::slotted()`, `::part()` and exported parts, and inheritance through slots.
- `@scope`, custom functions (`@function`), and the functions that are replaced before a value is parsed: `var()`, `inherit()`, `env()`, `attr()` and `if()`.
- Edits made only through the CSSOM (`insertRule`, `deleteRule`, a rule's `style` setters, an element's `style`, disabling a sheet): styles already computed are resolved again on their next read.
- Changes to the tree and to `<style>` text: styles already computed are resolved again on their next read.
- The CSS object model, on WebKit's own objects:
  - `getComputedStyle()` for elements and the `::before`, `::after`, `::marker` and other pseudo-elements: every property, `length` and `item()`, live and read-only. Typed values of `computedStyleMap().get()`: keywords, numbers with their unit, calculations, transforms, images and unparsed values.
  - `document.styleSheets`, each sheet's `title`, `href`, `media`, `disabled` and `ownerNode`.
  - `new CSSStyleSheet()` with its `baseURL`, `media` and `disabled` options, `replaceSync()`, and `document.adoptedStyleSheets`, which cascade after the document's own sheets.
  - Rules of every kind with their parts: selectors (`selectorText` can be set), declarations, child rules with their own `insertRule` and `deleteRule` (grouping rules, nested style rules, keyframes), conditions, layer, keyframes and container names, and `@property` descriptors.
  - Declaration blocks: `cssText`, `length` and `item()`, `getPropertyValue`, `getPropertyPriority`, `setProperty` with a priority, and `removeProperty`, which returns the old value.
  - `@media`, `@supports`, `@layer` (statement order, unlayered styles last, the reversed order of `!important`), `@property` and `CSS.registerProperty()` (syntax, inheritance, initial value), and `@container` style queries.
  - `matchMedia()`: `media`, `matches`, and change listeners told when `set_environment` or `set_viewport` changes the answer, after the new environment's styles can be read. A listener stays until it is removed, also when the list is dropped.
  - The `CSS` namespace: `supports()` with a property and value or a condition, and `escape()`.

### What is not here

What this crate leaves out, and where it comes from:

| Not here | Where it comes from |
|---|---|
| Used values (the real width of a `width: 50%` box) | Layout: [`boxlayout`](../boxlayout/README.md) lays boxes out, and does not give these values to style yet |
| Container size queries, anchor positioning and `position-try` | Layout too: they need a laid-out box, so today a size query does not match. Style queries work |
| The files that style asks for: `<link>` and `@import` sheets, web fonts, background images | A `Window` of [`margen`](../margen/README.md) with the `Load` engine loads them ([LOADING.md](../../docs/LOADING.md)). This crate alone fetches nothing: a `<link rel=stylesheet>` has no sheet, a web font never arrives and the family list falls back. A constructed sheet drops `@import`, as on the web |
| `CSSStyleSheet.replace()` | The generator of the web API, `margen-bindgen`: the call returns a promise. `replace_sync` is here |
| `:hover`, `:active` and the other states that follow the events of a pointer | The planned `pagerun` |
| `ident()`, `random-item()`, and `random()` in custom properties | The parser, [`cssparse`](../cssparse/README.md), and the list of features that are switched on |
| Methods on a `Window` and a `Document` | [`margen`](../margen/README.md). Here they are functions of `cssstyle::cssom` that take the element or document, with the web's names |

The precise limits, and why each exists, are in [docs/STUBS.md](../../docs/STUBS.md) ("cssstyle"); the plan for the rest is in [docs/plans/cssstyle.md](../../docs/plans/cssstyle.md).

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `computed_value(&Node, property) -> Result<String, StyleError>` | The computed value of a property of a connected element. The element's style (and its ancestors', when missing or out of date) is resolved first. Custom properties are named with their `--`. |
| `StyleError` | `NotStyled` (not an element in a document tree) or `UnknownProperty`. |
| `Environment`, `ColorScheme`, `MediaType`, `Contrast`, `PointingDevice`, `PointerAccuracy` | The screen and window a document is shown on, and what its user asked for: `width` and `height` (before zoom), `page_zoom`, `device_pixel_ratio`, `color_scheme`, `media_type`, `contrast`, `reduced_motion`, `forced_colors`, `pointer` and `second_pointer`. `Environment::new(width, height)` is a light screen at 100% with a ratio of 1, no preferences and no pointing device. |
| `set_environment(&Document, &Environment)` | Gives the document its environment, replacing an earlier one. Until it has one, viewport units compute to zero and media queries with viewport features do not match. Styles computed so far are resolved again on their next read. Refuses a zoom or ratio that is not above zero. |
| `environment(&Document) -> Option<Environment>` | The environment the document was given. |
| `set_viewport(&Document, width, height)` | Changes the viewport size and keeps the rest of the environment (a light screen at 100% if there was none). |
| `cssom::StyleSheet` | A style sheet: `of(&Node)` for a `<style>` element's, `new(&Document, &StyleSheetInit)` for a constructed one. `replace_sync`, `rule_count`, `rule`, `rules`, `insert_rule`, `delete_rule`, `rule_style`, `disabled` and `set_disabled`, `media_text` and `set_media_text`, `title`, `href`, `owner_node`. |
| `cssom::style_sheets`, `adopted_style_sheets`, `set_adopted_style_sheets` | `styleSheets` and `adoptedStyleSheets` of a document or a shadow root. |
| `cssom::Rule`, `RuleKind`, `PropertyDefinition` | A rule: `kind`, `css_text`, `parent_style_sheet`, `selector_text` and `set_selector_text`, `style`, `rules`, `insert_rule`, `delete_rule`, `condition_text`, `name`, `property_definition`. |
| `cssom::StyleDeclaration`, `inline_style`, `get_computed_style` | A declaration block (a rule's `style`, `element.style`, or the read-only block of `getComputedStyle(element, pseudo)`): `css_text`, `set_css_text`, `len`, `item`, `property` (`getPropertyValue`), `property_priority`, `set_property`, `set_property_with_priority`, `remove_property`. The `style` of a node that is not an element is an empty block that refuses changes. |
| `cssom::computed_typed_value`, `TypedValue`, `MathValue`, `TransformComponent` | `computedStyleMap().get()`: a `Keyword`, a `Unit` (a number and its unit), `Math` (a calculation that needs the layout), `Transform`, `Image`, `Unparsed` (a custom property without a syntax), or `Other`: the text of a value that CSS Typed OM level 1 gives no type, such as a colour. |
| `cssom::match_media`, `MediaQueryList`, `ChangeListener` | `matchMedia()`: `media`, `matches`, `add_change_listener` (a closure, called on the engine thread with a `MediaQueryListChange`) and `remove_change_listener`. A listener stays until it is removed or the document is gone. |
| `cssom::css` | The `CSS` namespace: `supports`, `supports_condition`, `escape`, `register_property`. |
| `cssom::Result`, `DomError`, `NOT_APPLICABLE` | Failures carry the `DOMException` code of the web (12 for `SyntaxError`, 1 for `IndexSizeError`, 7 for `NoModificationAllowedError`; newer names such as `NotAllowedError` from 1000 up), or `NOT_APPLICABLE` when the call does not apply to the object, such as `delete_rule` on a rule that holds no rules. |
| `STYLE_LAYER` | The engine-thread initializer (`margen_wtf::engine::Initializer`) that installs the style theme (Adwaita's system colours and form control styles) and registers the style layer. Every call above runs after it. Ensure it, or call `set_viewport`, before inserting style sheets into a document: a style sheet inserted while no style layer is registered is not seen later. |

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`domtree`](../domtree/README.md), [`svgdom`](../svgdom/README.md) (SVG elements, and the style and animation data headers it holds), [`cssparse`](../cssparse/README.md), [`fontcore`](../support/fontcore/README.md) (fonts; no font backend is needed to compute styles), [`resload`](../support/resload/README.md), [`margen-abi`](../internal/margen-abi/README.md) (the C conventions of the generated web API), [`markdom`](../markdom/README.md) (its test build only) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of the crates above. |

## Inside: the C++ it compiles

330 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `style/` | 69 | The resolver, rule sets and selector matching, the cascade, the style builder and adjuster, scopes and invalidation, media query evaluation, the DOM style layer (`StyleDOMServices`), the renderer-free update driver and the standalone viewport |
| `style/conversion/` | 114 | CSS values to style values |
| `style/values/`, `style/calc/` | 81 | The style values that `cssparse` does not already hold |
| `style/computed/` | 36 | Computed style storage and comparison |
| `style/fonts/`, `style/query/`, `style/theme/` | 16 | `@font-face` and the font selector, media and container query evaluation, the Adwaita style theme |
| `platform/`, `loader/cache/` | 7 | The Adwaita theme, composite operations and keyframe interpolation, cached fonts, the CSS resource slots and SVG document references |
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

Tests: [tests/environment.rs](tests/environment.rs) covers the colour scheme (`prefers-color-scheme`, `color-scheme`, `light-dark()`, system and link colours), the print media type, the device pixel ratio (`resolution` and border snapping), page zoom (viewport units and queries), contrast, motion, forced colours and pointers. [tests/shadow.rs](tests/shadow.rs) covers shadow roots: their rules and sheets, slots, `:host` and parts. [tests/pseudo_elements.rs](tests/pseudo_elements.rs) covers which properties apply to `::first-line`, `::first-letter` and highlights. [tests/substitution.rs](tests/substitution.rs) covers `var()`, `env()`, `attr()`, `if()`, custom functions and `revert-rule`. [tests/cssom.rs](tests/cssom.rs) covers inserted and deleted rules, rule and element declarations, custom properties, disabled sheets and the errors of the CSSOM. [tests/computed.rs](tests/computed.rs) covers `getComputedStyle()`: longhands, shorthands and custom properties, the list of properties, a block that stays up to date, read-only errors, pseudo-elements and typed values. [tests/sheets.rs](tests/sheets.rs) covers `document.styleSheets`, constructed and adopted sheets with their options and errors, rules of every kind and their parts, edits inside grouping and nested rules, and declaration blocks. [tests/conditional.rs](tests/conditional.rs) covers `@supports` and the `CSS` namespace, cascade layers, `@property` and `CSS.registerProperty()`, container queries, media rules and sheets, and `matchMedia()` with its change events. [tests/style.rs](tests/style.rs) covers display from the user agent and author style sheets, colours, font sizes and families, lengths in `em`, `rem`, `%` and viewport units, inheritance, the cascade with specificity and `!important`, structural and attribute pseudo-classes, media queries on the viewport width, custom properties and `var()`, changes to the tree, and errors. The examples above run as documentation tests.

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
