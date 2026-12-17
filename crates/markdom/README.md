# markdom

WebKit's HTML and XML parsers, building a [`domtree`](../domtree/README.md) document. Markup in, a DOM tree out, exactly as a browser would build it. No style, no layout, no loading.

## What it is

Turning HTML into a DOM tree takes more than tokenizing. The HTML Standard's tree builder decides where every token goes: it adds the `<html>`, `<head>` and `<body>` you left out, closes a `<p>` when the next one starts, puts table rows inside an implied `<tbody>`, and repairs misnested tags like `<b><i>x</b>y</i>`. This crate is WebKit's tree builder, fed by the tokenizer from [`htmlparse`](../htmlparse/README.md). It also includes the fragment parser behind `innerHTML`, which parses markup in the context of an existing element.

It also contains WebKit's XML parser, built on libxml2, for XML and XHTML documents. Unlike HTML, XML keeps the case of names and treats well-formedness errors as fatal; like a browser, the parser then produces an error document instead.

## What it takes and gives

| Takes | Gives |
|---|---|
| An HTML document as text, and a `domtree::Document` | That document, filled in |
| An HTML fragment and an element | The element's children replaced by the parsed fragment (`innerHTML`) |
| An XML or XHTML document as text | An `XmlDocument` holding the tree |

## Rust API

Everything is in [src/lib.rs](src/lib.rs). Like `domtree`'s, the Rust API is a thin test surface; you read and change the result with the `domtree` API.

| Item | What it does |
|---|---|
| `parse_html_document(&Document, markup) -> Result<(), DomError>` | Parse a whole HTML document into `document`, replacing what was there. |
| `set_inner_html(&Node, markup) -> Result<(), DomError>` | `element.innerHTML = markup`, using the element as the parsing context (so `<td>` inside a table context is handled as a table cell). |
| `XmlDocument::new(url, xhtml)` | A new XML document. With `xhtml` true, elements in the XHTML namespace are HTML elements. |
| `XmlDocument::node()` | The document as a `domtree::Node`. |
| `XmlDocument::parse(markup) -> Result<(), DomError>` | Parse an XML document into it. |

```rust
use domtree::Document;
let doc = Document::new("http://example.test/");
markdom::parse_html_document(&doc, "<!doctype html><title>t</title><p class=a>Hi<p>there").unwrap();
let body = doc.node().query_selector("body").unwrap().unwrap();
assert_eq!(body.serialize_children(), "<p class=\"a\">Hi</p><p>there</p>");
```

## What C++ it compiles

15 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `html/parser/` | 11 | Tree builder, document and fragment parsing, the element stack and formatting list, the fast path for simple markup, plain-text documents |
| `xml/`, `xml/parser/` | 4 | The libxml2-based XML parser and its error reporting |

Plus [shim/markdom_ffi.cpp](shim/markdom_ffi.cpp), the bridge between Rust and C++.

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

As in `domtree`, setting `MARGEN_NATIVE_ONLY` to a path substring compiles only the matching files, as a quick compile check.

## Dependencies

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../margen-wtf/README.md), [`cssparse`](../cssparse/README.md), [`htmlparse`](../htmlparse/README.md), [`domtree`](../domtree/README.md) |
| Build | [`margen-build`](../margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU), and libxml2 for the XML parser. GLib, HarfBuzz and libxml2 headers must be installed. |

## Build and test

```bash
cargo build -p markdom   # compiles
cargo test -p markdom    # does not link yet, see Status
```

Setup (clang 20 and the GLib, ICU, HarfBuzz and libxml2 development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

Tests: [tests/parse.rs](tests/parse.rs) (6 tests: implied document structure, error recovery, `innerHTML` in different contexts, character references and raw text, XML case and namespaces, XHTML).

## Status

**Compiles, but the test binary does not link yet.** The count is 155 unique undefined symbols (release profile, `margen-build markdom`, 2026-12-17; it was 205 on 2026-12-16):

- the same 153 that block [`domtree`](../domtree/README.md#status): resource loading and files, user-visible strings, number, date and locale helpers, a few font and platform pieces, all belonging to crates that do not exist yet;
- two more, `Document::open` and `Document::implicitClose`, which are still defined in WebKit's page-level code and need to be split so the DOM part can live in `domtree`.

The analysis from when the count was 203 is in [docs/cut/G3-design.md](../../docs/cut/G3-design.md) (search for "what blocks the link"). The parsers were tested as part of the whole-engine CMake build described in the [top-level README](../../README.md#status).
