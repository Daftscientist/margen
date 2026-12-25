# markdom

**WebKit's HTML and XML parsers: markup in, a DOM tree out, built exactly as a browser builds it.**

[![Pipeline 1 of 4 · Document](https://img.shields.io/badge/pipeline-1_of_4_%C2%B7_Document-B6DE39?labelColor=181B17)](../../README.md)
[![Status: done](https://img.shields.io/badge/status-done-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-compiles)

Where it sits: **Document** › Style › Layout › Paint (turns text into the document that later steps read). See the [pipeline graphic](../../README.md) at the top of the main README.

Turning HTML into a DOM tree takes more than tokenizing. The HTML Standard's tree builder decides where every token goes: it adds the `<html>`, `<head>` and `<body>` you left out, closes a `<p>` when the next one starts, puts table rows inside an implied `<tbody>`, and repairs misnested tags like `<b><i>x</b>y</i>`. This crate is WebKit's tree builder, fed by the tokenizer from [`htmlparse`](../htmlparse/README.md), and it fills a [`domtree`](../domtree/README.md) document. It also includes the fragment parser behind `innerHTML`, and WebKit's XML parser (built on libxml2) for XML and XHTML. Unlike HTML, XML keeps the case of names and treats well-formedness errors as fatal; like a browser, the parser then produces an error document instead.

Nothing here does style, layout or loading. Stop here when you want a correct DOM from real-world HTML: scrapers, converters, checkers.

## Example

Parse sloppy HTML (no `<html>` or `<body>`, unclosed paragraphs) and read the repaired body back as markup. This is the documentation example in [src/lib.rs](src/lib.rs), so `cargo test -p markdom` runs it.

```rust
use domtree::Document;
let doc = Document::new("http://example.test/");
markdom::parse_html_document(&doc, "<!doctype html><title>t</title><p class=a>Hi<p>there").unwrap();
let body = doc.node().query_selector("body").unwrap().unwrap();
assert_eq!(body.serialize_children(), "<p class=\"a\">Hi</p><p>there</p>");
```

```bash
cargo test -p markdom
```

## What it takes and gives

| Takes | Gives |
|---|---|
| An HTML document as text, and a `domtree::Document` | That document, filled in |
| An HTML document as bytes in any encoding, and a `domtree::Document` | That document, filled in, and the name of the encoding |
| An HTML fragment and an element | The element's children replaced by the parsed fragment (`innerHTML`) |
| An XML or XHTML document as text | An `XmlDocument` holding the tree |

You read and change the result with the [`domtree`](../domtree/README.md) API.

## What works today, and what is planned

**Works today:**

- Whole HTML documents, with the implied structure and the error recovery of the HTML Standard.
- Bytes whose encoding you do not know. It is found as a browser finds it: from a byte order mark, from what the server said, from the `<meta charset>` or XML declaration in the document, and else it is windows-1252.
- `innerHTML` in different contexts (a `<td>` inside a table context is a table cell).
- Character references, and raw text in elements such as `<script>` and `<style>`.
- Processing instructions: `<?target data>` makes a processing instruction node, inserted wherever a comment would go. Markup that does not fit the rule (see [htmlparse](../htmlparse/README.md#rust-api)) stays a comment.
- XML and XHTML documents, with the case and namespaces of names kept. Comments and processing instructions between the brackets of a `<!DOCTYPE html [ ... ]>` are not nodes of the document.
- It runs on its own with no style or layout code linked.

**Not here, by decision:** the markup is parsed as in a browser where scripts do not run, so what is inside `<noscript>` becomes elements ([decision](../../docs/DECISIONS.md)).

**Planned:** nothing further for parsing. Loading is outside this crate: when markup refers to a style sheet or an image, your program supplies the bytes when the crate that needs them asks.

## Rust API

Everything is in [src/lib.rs](src/lib.rs). You read and change the result with the `domtree` API.

| Item | What it does |
|---|---|
| `parse_html_document(&Document, markup) -> Result<(), DomError>` | Parse a whole HTML document into `document`, replacing what was there. |
| `parse_html_bytes(&Document, bytes, transport_encoding) -> Result<String, DomError>` | The same for bytes: finds the encoding, decodes, parses, and returns the name of the encoding. |
| `declared_encoding(bytes) -> Option<String>` | The encoding the document names in its first 1024 bytes, without parsing it. |
| `set_inner_html(&Node, markup) -> Result<(), DomError>` | `element.innerHTML = markup`, using the element as the parsing context (so `<td>` inside a table context is handled as a table cell). |
| `XmlDocument::new(url, xhtml)` | A new XML document. With `xhtml` true, elements in the XHTML namespace are HTML elements. |
| `XmlDocument::node()` | The document as a `domtree::Node`. |
| `XmlDocument::parse(markup) -> Result<(), DomError>` | Parse an XML document into it. |
| `MARKUP_LAYER` | The engine-thread initializer (`margen_wtf::engine::Initializer`) that registers the crate's markup layer with the DOM; every call above runs after it. |


## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`cssparse`](../cssparse/README.md), [`htmlparse`](../htmlparse/README.md), [`domtree`](../domtree/README.md), [`margen-abi`](../internal/margen-abi/README.md) (the C conventions of the generated web API) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU), and libxml2 for the XML parser. GLib, HarfBuzz and libxml2 headers must be installed. |

## Inside: the C++ it compiles

15 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `html/parser/` | 11 | Tree builder, document and fragment parsing, the element stack and formatting list, the fast path for simple markup, plain-text documents |
| `xml/`, `xml/parser/` | 4 | The libxml2-based XML parser and its error reporting |

Plus [shim/markdom_ffi.cpp](shim/markdom_ffi.cpp), the bridge between Rust and C++.

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

As in `domtree`, setting `MARGEN_NATIVE_ONLY` to a path substring compiles only the matching files, as a quick compile check.

The C functions that Rust calls in the C++ are declared once, in [include/margen/markdom.h](include/margen/markdom.h). The C++ shim includes that header, so the compiler rejects a definition that does not match, and the Rust declarations in the `sys` module are generated from it when the crate builds ([architecture](../../docs/ARCHITECTURE.md#the-c-header)).

## Build and test

```bash
cargo build -p markdom   # compiles
cargo test -p markdom    # links and passes
```

Setup (clang 20 and the GLib, ICU, HarfBuzz and libxml2 development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

Tests: [tests/parse.rs](tests/parse.rs) covers implied document structure, error recovery, `innerHTML` in different contexts, character references and raw text, bytes in several encodings, that a parsed document is freed with its last handle, XML case and namespaces, and XHTML. The example above runs as a documentation test.

The crate registers its markup layer with `domtree`'s layer registry once, before its first call (its `MARKUP_LAYER` initializer), and runs its C functions on the process's one engine thread ([`margen_wtf::engine`](../internal/margen-wtf/README.md#the-engine-thread)).

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
