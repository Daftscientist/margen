# htmlparse

**WebKit's HTML tokenizer on its own: HTML text in, a list of tokens out.**

[![Pipeline 1 of 4 · Document](https://img.shields.io/badge/pipeline-1_of_4_%C2%B7_Document-B6DE39?labelColor=181B17)](../../README.md)
[![Status: done](https://img.shields.io/badge/status-done-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-compiles)

Where it sits: **Document** › Style › Layout › Paint (the first stage of reading HTML). See the [pipeline graphic](../../README.md) at the top of the main README.

The HTML Standard parses a page in two stages. First a tokenizer turns the text into tokens (start tags with their attributes, end tags, text, comments, processing instructions, doctypes), decoding character references such as `&amp;` along the way. Then a tree builder turns the tokens into a DOM tree, fixing up broken markup as it goes. This crate is the first stage only, taken from WebKit. It is small: the tokenizer, the table of named character references and the input buffer it reads from. There is no DOM and no tree building. If you want a tree, use [`markdom`](../markdom/README.md), which builds on this crate.

Stop here when you only need the tokens: syntax highlighting, text extraction, markup checks.

## Example

Tokenize a paragraph: the start tag, with its attribute, and the text with `&amp;` decoded. This is the documentation example in [src/lib.rs](src/lib.rs), so `cargo test -p htmlparse` runs it.

```rust
use htmlparse::{tokenize, Token};
let tokens = tokenize("<p class=a>Hi &amp; bye</p>");
assert!(matches!(&tokens[0], Token::StartTag { name, .. } if name == "p"));
assert!(tokens.iter().any(|t| matches!(t, Token::Characters(s) if s == "Hi & bye")));
```

```bash
cargo test -p htmlparse
```

## What it takes and gives

| Takes | Gives |
|---|---|
| HTML text (a document or a fragment) | A `Vec<Token>`, ending with `Token::Eof`, with the place of each token in the text if you ask for it |

## What works today, and what is planned

**Works today:** the whole HTML tokenizer, tested on doctypes and tags, attributes, character references, comments, processing instructions (`<?target data>`), the raw text of `<script>` and `<style>`, `<title>`, and empty input. One job normally done by the tree builder is done here too: after `<script>`, `<style>`, `<title>`, `<textarea>`, `<xmp>`, `<iframe>`, `<noembed>`, `<noframes>` and `<plaintext>`, the tokenizer switches mode so their contents come back as text rather than as tags.

`tokenize_spanned` also says which bytes of the input each token came from, so a tool can point at the source or change one token and keep the rest of the file as it was.

**Not here, by decision:** a list of parse errors. The tokenizer repairs broken markup as the HTML Standard says, but WebKit's does not note that it did, and a browser has no use for it ([decision](../../docs/DECISIONS.md)).

**Planned:** nothing further.

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `tokenize(html) -> Vec<Token>` | Tokenize the input. |
| `tokenize_spanned(html) -> Vec<SpannedToken>` | The same tokens, each with the `span` of bytes it was read from. The spans follow each other from 0 to the end of the input. |
| `Token::Doctype { name, public_id, system_id, force_quirks }` | A `<!DOCTYPE>`. |
| `Token::StartTag { name, attributes, self_closing }` | A start tag. `attributes` is a list of `(name, value)` pairs. |
| `Token::EndTag { name }` | An end tag. |
| `Token::Comment(text)` | A comment. |
| `Token::ProcessingInstruction { target, data }` | A processing instruction, `<?target data>`. The target is a letter or `_` followed by letters, digits, `-` and `_`; the data has no leading white space and no `?` at its end. Anything else after `<?` (a target with another character, one that starts with `xml` in any letter case, one that starts with a digit) is a `Token::Comment` with the text `?` followed by the rest, and input that ends inside a processing instruction gives no token for it. |
| `Token::Characters(text)` | A run of text. Adjacent character tokens are merged into one. |
| `Token::Eof` | End of input. Always the last token. |

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`webnames`](../internal/webnames/README.md) (headers only: the HTML name table and `QualifiedName`) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU). GLib, HarfBuzz and libxml2 headers must be installed. |

## Inside: the C++ it compiles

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

The C functions that Rust calls in the C++ are declared once, in [include/margen/htmlparse.h](include/margen/htmlparse.h). The C++ shim includes that header, so the compiler rejects a definition that does not match, and the Rust declarations in the `sys` module are generated from it when the crate builds ([architecture](../../docs/ARCHITECTURE.md#the-c-header)).

## Build and test

```bash
cargo test -p htmlparse
```

Setup (clang 20 and the GLib, ICU, HarfBuzz and libxml2 development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

Tests: [tests/tokenize.rs](tests/tokenize.rs) covers doctypes and tags, attributes, character references, comments, processing instructions and their lookalikes, raw text in `<script>` and `<style>`, `<title>` and empty input. The example above runs as a documentation test.

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
