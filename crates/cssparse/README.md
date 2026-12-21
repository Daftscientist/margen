# cssparse

WebKit's CSS parser, usable on its own: CSS text in, parsed and re-serialized CSS out. No DOM, no style resolution, no layout.

## What it is

This is the code Safari uses to read CSS: the tokenizer from the CSS Syntax specification, the parsers for property values, declaration lists, selectors and whole style sheets, and the serializer that turns a parsed value back into canonical CSS text (so `RED` becomes `red` and `calc(1px + 2px)` becomes `calc(3px)`).

To parse values correctly the parser needs WebKit's CSS object model and value types, so the crate carries those too. It does not carry anything that needs a document: nothing here matches selectors against elements, computes styles, or loads files. An `@import` is reported as a rule and never fetched.

## What it takes and gives

| Takes | Gives |
|---|---|
| CSS text | A list of tokens |
| A property name and a value | The value's canonical serialization, or `None` if it is invalid |
| A declaration list (like a `style` attribute) | The list serialized, invalid declarations dropped |
| A selector list | The selector list serialized, or `None` if it is invalid |
| A whole style sheet | Its top-level rules, in order |

Results are plain Rust values (`String`, `Vec`, small structs). No engine objects escape the crate.

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `tokenize(css) -> Vec<Token>` | Split CSS into tokens. The last token is always `TokenKind::Eof`. |
| `Token` | One token: `kind`, `text`, `number`, `is_integer`, `unit`, `delimiter`, `hash_is_id`. |
| `TokenKind` | The token types of the CSS Syntax specification (`Ident`, `Function`, `Dimension`, `Whitespace`, ...). |
| `parse_value(property, value) -> Option<String>` | Parse a value for one property and return it serialized. |
| `parse_declarations(css) -> Option<String>` | Parse a declaration list and return it serialized. |
| `parse_selector_list(css) -> Option<String>` | Parse a selector list and return it serialized. |
| `parse_stylesheet(css) -> Vec<Rule>` | Parse a style sheet and return its top-level rules. |
| `Rule` | One top-level rule: `rule_type`, `selector`, `declarations`, `href`, `namespace_prefix`, `namespace_uri`, `layers`, `import_layer`. |
| `rule_type::*` | Constants for the rule types reported (`STYLE`, `IMPORT`, `MEDIA`, `NAMESPACE`, `SUPPORTS`, `LAYER_BLOCK`, `LAYER_STATEMENT`). These are WebCore's own numbers. |

```rust
assert_eq!(cssparse::parse_value("color", "RED").as_deref(), Some("red"));

let rules = cssparse::parse_stylesheet("@import url(a.css); a{color:red}");
assert_eq!((rules[0].rule_type, rules[0].href.as_str()), (cssparse::rule_type::IMPORT, "a.css"));
assert_eq!((rules[1].selector.as_str(), rules[1].declarations.as_str()), ("a", "color: red;"));
```

Rules nested inside `@media`, `@supports` or `@layer` blocks are not returned; only the top level is. There is no API yet for walking a parsed value or rule tree; you get serialized text.

**Threading.** WebKit's name tables belong to the thread that created them, so the four `parse_*` functions all run on the process's one engine thread ([`margen_wtf::engine`](../internal/margen-wtf/README.md#the-engine-thread)), which every Margen crate shares, after `webnames`' `NAME_TABLES` initializer has built the tables there. You can call them from any thread; calls are serialized. `tokenize` runs on the calling thread.

## What C++ it compiles

434 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `style/values/` | 166 | Typed CSS values (lengths, colours, images, ...) |
| `css/` | 97 | The CSS object model: rules, style sheets, property sets |
| `css/values/` | 78 | Parsed value representations |
| `css/parser/` | 60 | The tokenizer and parsers |
| `css/calc/`, `style/calc/` | 17 | `calc()` |
| `css/query/` | 7 | Media and container query parsing |
| `platform/graphics/` | 1 | `FontFeatureValues.cpp`. The colour, geometry and name-table code that used to be here is now in [`gfxtypes`](../internal/gfxtypes/README.md) and [`webnames`](../internal/webnames/README.md); per-thread state, timers and text codecs are in `margen-wtf` |
| generated | 8 | Property and keyword tables WebKit generates at build time (`CSSPropertyNames.cpp`, `CSSValueKeywords.cpp`, ...) |

Plus the bridge between Rust and C++, [shim/cssparse_ffi.cpp](shim/cssparse_ffi.cpp).

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

## Dependencies

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`webnames`](../internal/webnames/README.md), [`webdata`](../internal/webdata/README.md), [`gfxtypes`](../internal/gfxtypes/README.md), [`resload`](../support/resload/README.md) (loader options and cached resources), [`textshape`](../support/textshape/README.md) (font values) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU). GLib, HarfBuzz and libxml2 headers must be installed. |

## Build and test

```bash
cargo test -p cssparse
```

Setup (clang 20 and the GLib, ICU, HarfBuzz and libxml2 development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build). The first build compiles several hundred WebKit files and takes a while.

Tests: [tests/tokenize.rs](tests/tokenize.rs) (5 tests) and [tests/parse.rs](tests/parse.rs) (12 tests: value and declaration serialization, selectors, rule order, `@import`, `@namespace` and `@layer` handling). `cargo test` also runs one documentation example from `src/lib.rs`, so it reports 18.

## Status

Builds and passes its tests on its own (as recorded in the [top-level README](../../README.md#status)). `domtree`, `markdom` and `svgdom` build on top of it.
