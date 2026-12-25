# cssparse

**CSS text in, parsed and canonically re-serialized CSS out, with the parser Safari uses.**

[![Pipeline 2 of 4 · Style](https://img.shields.io/badge/pipeline-2_of_4_%C2%B7_Style-B6DE39?labelColor=181B17)](../../README.md)
[![Status: done](https://img.shields.io/badge/status-done-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-compiles)

Where it sits: Document › **Style** › Layout › Paint (the first crate of the Style step, with no document needed). See the [pipeline graphic](../../README.md) at the top of the main README.

This is the code WebKit uses to read CSS: the tokenizer from the CSS Syntax specification, the parsers for property values, declaration lists, selectors and whole style sheets, and the serializer that turns a parsed value back into canonical CSS text (so `RED` becomes `red` and `calc(1px + 2px)` becomes `calc(3px)`). To parse values correctly the parser needs WebKit's CSS object model and value types, so the crate carries those too. It carries nothing that needs a document: nothing here matches selectors against elements, computes styles or loads files. An `@import` is reported as a rule and never fetched.

Stop here when you want to read, check or normalize CSS: linters, formatters, tools that rewrite style sheets.

## Example

Tokenize a rule and find the `10px`. This is the documentation example in [src/lib.rs](src/lib.rs), so `cargo test -p cssparse` runs it.

```rust
use cssparse::{tokenize, TokenKind};
let tokens = tokenize("a { width: 10px }");
assert!(tokens.iter().any(|t| t.kind == TokenKind::Dimension && t.unit.as_deref() == Some("px")));
```

Parsing a value gives its canonical form, or `None` when it is invalid. These assertions are also in [tests/parse.rs](tests/parse.rs) (`value_is_serialized_canonically`):

```rust
assert_eq!(cssparse::parse_value("color", "RED").as_deref(), Some("red"));
assert_eq!(cssparse::parse_value("width", "calc(1px + 2px)").as_deref(), Some("calc(3px)"));
```

```bash
cargo test -p cssparse
```

## What it takes and gives

| Takes | Gives |
|---|---|
| CSS text | A list of tokens |
| A property name and a value | The value's canonical serialization, as text or as a tree to walk, or `None` if it is invalid |
| A declaration list (like a `style` attribute) | The list serialized, invalid declarations dropped |
| A selector list | The selector list serialized, or `None` if it is invalid |
| A whole style sheet | Its rules in order, each with the rules inside it |

Results are plain Rust values (`String`, `Vec`, small structs). No engine objects escape the crate.

## What works today, and what is planned

**Works today:**

- Tokenizing, and parsing and serializing values, declaration lists and selector lists.
- Walking a value: a tree of tokens, functions and blocks (the "component values" of CSS Syntax), of any CSS text or of a value that was checked against its property.
- Reading a style sheet with all its rules: those in `@media`, `@supports`, `@layer`, `@container`, `@scope` and `@starting-style`, nested style rules, the frames of `@keyframes`, and `@font-face`, `@page`, `@property`, `@counter-style`, `@function` and the others with their name and descriptors.
- Everything runs on its own: no document is needed. [`domtree`](../domtree/README.md), [`markdom`](../markdom/README.md) and [`svgdom`](../svgdom/README.md) build on this crate, and so does [`cssstyle`](../cssstyle/README.md).

**Planned:** nothing further. Newer drafts of CSS that WebKit 2.54.3 does not have are listed, with what each needs, in [the groups of CSS parsing](../../docs/plans/gaps/script-css-parsing.md).

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `tokenize(css) -> Vec<Token>` | Split CSS into tokens. The last token is always `TokenKind::Eof`. |
| `Token` | One token: `kind`, `text`, `number`, `is_integer`, `unit`, `delimiter`, `hash_is_id`. |
| `TokenKind` | The token types of the CSS Syntax specification (`Ident`, `Function`, `Dimension`, `Whitespace`, ...). |
| `parse_value(property, value) -> Option<String>` | Parse a value for one property and return it serialized. |
| `parse_value_components(property, value) -> Option<Vec<ComponentValue>>` | The same, as a tree to walk. |
| `parse_component_values(css) -> Vec<ComponentValue>` | Split any CSS text into such a tree, with no property to check it against. |
| `ComponentValue` | `Token(Token)`, `Function { name, arguments }` or `Block { open, contents }`. |
| `parse_declarations(css) -> Option<String>` | Parse a declaration list and return it serialized. |
| `parse_selector_list(css) -> Option<String>` | Parse a selector list and return it serialized. |
| `parse_stylesheet(css) -> Vec<Rule>` | Parse a style sheet and return its rules. |
| `Rule` | One rule: `rule_type`, `selector`, `prelude` (what stands before the block of an at-rule), `declarations`, `rules` (the rules inside it), `href`, `namespace_prefix`, `namespace_uri`, `layers`, `import_layer`. |
| `rule_type::*` | Constants for the rule types reported (`STYLE`, `IMPORT`, `MEDIA`, `KEYFRAMES`, `CONTAINER` and so on). These are WebCore's own numbers. |

**Threading.** WebKit's name tables belong to the thread that created them, so the functions that parse with the engine (`parse_value`, `parse_value_components`, `parse_declarations`, `parse_selector_list`, `parse_stylesheet`) all run on the process's one engine thread ([`margen_wtf::engine`](../internal/margen-wtf/README.md#the-engine-thread)), which every Margen crate shares, after `webnames`' `NAME_TABLES` initializer has built the tables there. You can call them from any thread; calls are serialized. `tokenize` and `parse_component_values` run on the calling thread.

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`webnames`](../internal/webnames/README.md), [`webdata`](../internal/webdata/README.md), [`gfxtypes`](../internal/gfxtypes/README.md), [`resload`](../support/resload/README.md) (loader options and cached resources), [`fontvalues`](../internal/fontvalues/README.md) (font values). No Skia, paint crate, font backend or fontconfig |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU). GLib, HarfBuzz and libxml2 headers must be installed. |

## Inside: the C++ it compiles

436 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `style/values/` | 166 | Typed CSS values (lengths, colours, images, ...) |
| `css/` | 97 | The CSS object model: rules, style sheets, property sets |
| `css/values/` | 78 | Parsed value representations |
| `css/parser/` | 60 | The tokenizer and parsers |
| `css/calc/`, `style/calc/` | 17 | `calc()` |
| `css/query/` | 7 | Media and container query parsing |
| `platform/animation/` | 1 | `TimingFunction.cpp`. The colour, geometry, path, filter operation and name-table code that used to be here is now in [`gfxtypes`](../internal/gfxtypes/README.md) and [`webnames`](../internal/webnames/README.md), the font values in [`fontvalues`](../internal/fontvalues/README.md); per-thread state, timers and text codecs are in `margen-wtf` |
| `loader/cache/` | 2 | `CachedCSSStyleSheet.cpp` and `CachedStyleSheetImport.cpp`: the style sheet cache entries |
| generated | 8 | Property and keyword tables WebKit generates at build time (`CSSPropertyNames.cpp`, `CSSValueKeywords.cpp`, ...) |

Plus the bridge between Rust and C++, [shim/cssparse_ffi.cpp](shim/cssparse_ffi.cpp).

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

The C functions that Rust calls in the C++ are declared once, in [include/margen/cssparse.h](include/margen/cssparse.h). The C++ shim includes that header, so the compiler rejects a definition that does not match, and the Rust declarations in the `sys` module are generated from it when the crate builds ([architecture](../../docs/ARCHITECTURE.md#the-c-header)).

## Build and test

```bash
cargo test -p cssparse
```

Setup (clang 20 and the GLib, ICU, HarfBuzz and libxml2 development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build). The first build compiles several hundred WebKit files and takes a while.

Tests: [tests/tokenize.rs](tests/tokenize.rs) covers the tokenizer, and [tests/parse.rs](tests/parse.rs) covers value and declaration serialization, values as trees, selectors, rule order, nested rules, and the at-rules with their preludes and descriptors. The example above runs as a documentation test.

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
