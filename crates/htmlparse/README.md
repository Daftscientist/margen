# htmlparse

WebKit's HTML tokenizer, usable on its own: HTML text in, a list of tokens out. No DOM and no tree building.

## What it is

The HTML Standard parses a page in two stages. First a tokenizer turns the text into tokens (start tags with their attributes, end tags, text, comments, doctypes), decoding character references such as `&amp;` along the way. Then a tree builder turns the tokens into a DOM tree, fixing up broken markup as it goes.

This crate is the first stage only, taken from WebKit. It is small: the tokenizer, the table of named character references and the input buffer it reads from. If you want a DOM tree, use [`markdom`](../markdom/README.md), which builds on this crate.

## What it takes and gives

| Takes | Gives |
|---|---|
| HTML text (a document or a fragment) | A `Vec<Token>`, ending with `Token::Eof` |

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `tokenize(html) -> Vec<Token>` | Tokenize the input. |
| `Token::Doctype { name, public_id, system_id, force_quirks }` | A `<!DOCTYPE>`. |
| `Token::StartTag { name, attributes, self_closing }` | A start tag. `attributes` is a list of `(name, value)` pairs. |
| `Token::EndTag { name }` | An end tag. |
| `Token::Comment(text)` | A comment. |
| `Token::Characters(text)` | A run of text. Adjacent character tokens are merged into one. |
| `Token::Eof` | End of input. Always the last token. |

```rust
use htmlparse::{tokenize, Token};
let tokens = tokenize("<p class=a>Hi &amp; bye</p>");
assert!(matches!(&tokens[0], Token::StartTag { name, .. } if name == "p"));
assert!(tokens.iter().any(|t| matches!(t, Token::Characters(s) if s == "Hi & bye")));
```

One thing normally done by the tree builder is done here too: after `<script>`, `<style>`, `<title>`, `<textarea>`, `<xmp>`, `<iframe>`, `<noembed>`, `<noframes>` and `<plaintext>`, the tokenizer switches mode so their contents come back as text rather than as tags.

## What C++ it compiles

6 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| File | What |
|---|---|
| `html/parser/HTMLTokenizer.cpp` | The tokenizer |
| `html/parser/HTMLEntityParser.cpp`, `HTMLEntitySearch.cpp` | Character reference decoding |
| `html/parser/HTMLParserOptionsDefault.cpp` | `HTMLParserOptions`' default constructor (no document), the one definition in the engine; `markdom` adds the Document-based one |
| `platform/text/SegmentedString.cpp` | The input buffer the tokenizer reads from |
| generated `HTMLEntityTable.cpp` | The table of named character references |

Plus the bridge between Rust and C++, [shim/htmlparse_ffi.cpp](shim/htmlparse_ffi.cpp).

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

## Dependencies

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`cssparse`](../cssparse/README.md) (for headers they share) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU). GLib, HarfBuzz and libxml2 headers must be installed. |

## Build and test

```bash
cargo test -p htmlparse
```

Setup (clang 20 and the GLib, ICU, HarfBuzz and libxml2 development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

Tests: [tests/tokenize.rs](tests/tokenize.rs) (7 tests: doctypes and tags, attributes, character references, comments, raw text in `<script>` and `<style>`, `<title>`, empty input). `cargo test` also runs one documentation example from `src/lib.rs`, so it reports 8.

## Status

Builds and passes its tests on its own (as recorded in the [top-level README](../../README.md#status)). `markdom` uses it as the first stage of its HTML parser.
