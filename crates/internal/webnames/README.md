# webnames

WebKit's name tables: every element and attribute name of HTML, SVG, MathML and XML, as the engine knows them.

An internal crate: plumbing that the pipeline crates share. Nobody needs to pick it directly.

## What it is

When WebKit reads `<svg viewBox="0 0 10 10">`, it does not keep the strings `svg` and `viewBox`. It looks them up in tables generated from WebKit's name lists and keeps a small number and a shared qualified name (prefix, local name, namespace URI). The tokenizer, the tree builder, the DOM, selectors and style all compare those numbers. This crate holds the tables, so every crate above it shares one copy. It also has the DOM event type names, the namespaces and the names of the generic font families. CSS property names are not here yet: they stay in [`cssparse`](../../cssparse/README.md) ([docs/DECISIONS.md](../../../docs/DECISIONS.md), "webnames, the name tables crate").

| Takes | Gives |
|---|---|
| A namespace and an element or attribute local name | The known name (or `None`), with its qualified name and namespace |
| A namespace URI | The `Namespace`, or `None` |
| An element local name | Its tag id, as the HTML tree builder uses it |
| An event type name | Its `EventType`, and whether `on<name>` is an event handler attribute |

## Rust API

In [src/lib.rs](src/lib.rs): `element`, `attribute`, `tag`, `event_type`, `is_event_handler_attribute`, `generic_font_families`, `Namespace`, `NodeName`, `QualifiedName` and the `NAME_TABLES` initializer. Names are atom strings that belong to one thread, so lookups run on the process's one engine thread ([`margen_wtf::engine`](../margen-wtf/README.md#the-engine-thread)); you can call them from any thread.

```rust
use webnames::{element, attribute, Namespace};
let div = element(Namespace::Html, "div").unwrap();
assert_eq!(div.local_name(), "div");
assert_eq!(div.namespace(), Namespace::Html);
let href = attribute(Namespace::XLink, "href").unwrap();
assert_eq!(href.namespace(), Namespace::XLink);
assert_eq!(href.qualified_name().namespace_uri.as_deref(), Some("http://www.w3.org/1999/xlink"));
```

## Crates it pulls in

Only [`margen-wtf`](../margen-wtf/README.md). Used by [`cssparse`](../../cssparse/README.md) and [`textshape`](../../support/textshape/README.md), and through them by the DOM crates.

Its C++ is listed in [native/sources.txt](native/sources.txt); [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit. The tables under `native/generated/` are generated from WebKit's name lists and committed, so building needs neither Perl nor Python. After changing a name list, run [regenerate-tables.sh](regenerate-tables.sh); `regenerate-tables.sh --check` fails if a committed table is out of date.

## Build and test

```bash
cargo test -p webnames
```

Setup is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). [tests/names.rs](tests/names.rs) covers elements and attributes per namespace (known, unknown and misplaced), qualified names, namespace URIs, tag ids, event types, generic font families, and lookups from many threads.
