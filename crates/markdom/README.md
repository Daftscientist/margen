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
| `MARKUP_LAYER` | The engine-thread initializer (`margen_wtf::engine::Initializer`) that registers the crate's markup layer with the DOM; every call above runs after it. |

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
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md), [`cssparse`](../cssparse/README.md), [`htmlparse`](../htmlparse/README.md), [`domtree`](../domtree/README.md) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU), and libxml2 for the XML parser. GLib, HarfBuzz and libxml2 headers must be installed. |

## Build and test

```bash
cargo build -p markdom   # compiles
cargo test -p markdom    # links and passes
```

Setup (clang 20 and the GLib, ICU, HarfBuzz and libxml2 development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

Tests: [tests/parse.rs](tests/parse.rs) (6 tests: implied document structure, error recovery, `innerHTML` in different contexts, character references and raw text, XML case and namespaces, XHTML).

## Status

**Builds and passes its tests on its own** (`margen-build markdom`, 2026-12-17: 7 tests, `parse.rs` 6 and a doctest). The crate registers its markup layer with `domtree`'s layer registry once, before its first call (its `MARKUP_LAYER` initializer), and runs its C functions on the process's one engine thread ([`margen_wtf::engine`](../internal/margen-wtf/README.md#the-engine-thread)). The XML parser links libxml2. How the tests were made to pass: [docs/plans/stage1-link.md](../../docs/plans/stage1-link.md) ("The tests pass").
