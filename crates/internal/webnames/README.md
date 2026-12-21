# webnames

WebKit's name tables: every element and attribute name of HTML, SVG, MathML and XML, as the engine knows them. Lookups here answer exactly as WebKit does when it parses a document, because they run the engine's own generated tables.

## What it is

When WebKit reads `<svg viewBox="0 0 10 10">`, it does not keep the strings `svg` and `viewBox`. It looks them up in tables generated from WebKit's name lists and keeps a small number (a `NodeName`) and a shared qualified name (prefix, local name, namespace URI). The tokenizer, the tree builder, the DOM, CSS selectors and style all compare those numbers. This crate holds those tables and nothing else, so every crate above it shares one copy.

| Table | Answers |
|---|---|
| Element and attribute names (`HTMLNames`, `SVGNames`, `MathMLNames`, `XLinkNames`, `XMLNames`, `XMLNSNames`) | The qualified name of every known element and attribute, per namespace |
| `NodeName` | Which known element or attribute a name is, in a given namespace |
| `TagName` | One id per element local name across HTML, SVG and MathML, for the HTML tree builder |
| `Namespace` | Which known namespace a URI is |
| `QualifiedName` and its cache | The shared prefix / local name / namespace triple, for known and unknown names alike |
| `EventNames` | The DOM event type names (`click`, `DOMContentLoaded`, ...) and which attributes are event handlers |
| `WebKitFontFamilyNames` | The names the engine maps the CSS generic font families to |

CSS property names are not here yet: the generated property table also carries parser behaviour (which properties are enabled by settings, which are inherited, shorthand data), so it stays in [`cssparse`](../../cssparse/README.md) until its generator splits the name part out. See [docs/DECISIONS.md](../../../docs/DECISIONS.md) ("webnames, the name tables crate").

## What it takes and gives

| Takes | Gives |
|---|---|
| A namespace and an element local name | The element's `NodeName`, or `None` |
| A namespace and an attribute local name | The attribute's `NodeName`, or `None` |
| A `NodeName` | Its qualified name (prefix, local name, namespace URI) and namespace |
| A namespace URI | The `Namespace`, or `None` for a URI the engine has no table for |
| An element local name | Its `TagName`, or `None` |
| An event type name | Its `EventType`, or `None`; whether `on<name>` is an event handler attribute |

Results are plain Rust values. No engine objects escape the crate.

## Rust API

Everything is in [src/lib.rs](src/lib.rs).

| Item | What it does |
|---|---|
| `Namespace` | The known namespaces: `Null` (no namespace), `Html`, `MathMl`, `Svg`, `XLink`, `Xml`, `Xmlns`. `uri()` and `from_uri()` go through the engine's tables. |
| `element(namespace, local_name) -> Option<NodeName>` | Find an element. Only `Html`, `Svg` and `MathMl` have elements. Case-sensitive. |
| `attribute(namespace, local_name) -> Option<NodeName>` | Find an attribute. HTML, SVG and MathML attributes are in `Namespace::Null`; `xlink:href`, `xml:lang` and `xmlns` are in their own namespaces. |
| `NodeName` | A known element or attribute: `qualified_name()`, `local_name()`, `namespace()`, `id()`. |
| `QualifiedName` | `prefix`, `local_name`, `namespace_uri`; displays as `prefix:local`. Names from the tables have no prefix: `xlink:href` is `href` in the XLink namespace. |
| `tag(local_name) -> Option<TagName>` | The namespace-independent tag id, looked up as the HTML tree builder does (lowercased names); `TagName::name()` gives it back as text and `TagName::adjusted_for_svg()` maps a lowercased SVG tag to its SVG spelling (`foreignobject` to `foreignObject`). |
| `event_type(name) -> Option<EventType>` | A known DOM event type; `EventType::name()` gives it back. |
| `is_event_handler_attribute(name) -> bool` | Whether `name` is an event handler attribute such as `onclick`. |
| `generic_font_families() -> Vec<String>` | `-webkit-serif`, `-webkit-sans-serif`, ..., `math`, in table order. |
| `NAME_TABLES` | The engine-thread initializer that builds the tables (a `margen_wtf::engine::Initializer`). Other crates run their native calls through it, or ensure it from their own initializer. |

```rust
use webnames::{attribute, element, Namespace};

let circle = element(Namespace::Svg, "circle").unwrap();
assert_eq!(circle.qualified_name().namespace_uri.as_deref(), Some("http://www.w3.org/2000/svg"));
assert_eq!(attribute(Namespace::XLink, "href").unwrap().namespace(), Namespace::XLink);
assert_eq!(element(Namespace::Html, "circle"), None);
```

The ids (`NodeName::id()`, `TagName::id()`, `EventType::id()`) are the engine's numbers. They are stable for the life of a process, not across engine versions.

**Threading.** WebKit's names are atom strings, which belong to the thread that created them, so every lookup runs on the process's one engine thread ([`margen_wtf::engine`](../margen-wtf/README.md#the-engine-thread)), which every Margen crate shares. The tables are built there once, before the first lookup, by the crate's `NAME_TABLES` initializer; crates whose native code reads the tables (`cssparse`, `domtree`, `textshape`) run their calls through it too. You can call the functions from any thread; calls are serialized. `is_event_handler_attribute` and `TagName::adjusted_for_svg` read no atom strings and run on the calling thread.

## What C++ it compiles

13 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| File (under `native/`) | What |
|---|---|
| `Source/WebCore/platform/names/QualifiedName.cpp`, `QualifiedNameCache.cpp` | Qualified names and the per-thread cache that shares them |
| `generated/WebCore/DerivedSources/{HTML,SVG,MathML,XLink,XML,XMLNS}Names.cpp` | One table per namespace |
| `generated/WebCore/DerivedSources/{NodeName,TagName,Namespace}.cpp` | The lookups over all namespaces |
| `generated/WebCore/DerivedSources/EventNames.cpp` | Event type names |
| `generated/WebCore/DerivedSources/WebKitFontFamilyNames.cpp` | Generic font family names |

Plus the bridge between Rust and C++, [shim/webnames_ffi.cpp](shim/webnames_ffi.cpp).

These files live here and nowhere else, and are edited here. They were moved from the crates that held them before this one existed: `QualifiedName`, its cache and the element and attribute tables from `cssparse`, `EventNames` from `domtree`. The crates above reach the headers through this crate's include root. [native/forwarding.tsv](native/forwarding.tsv) lists the `<WebCore/X.h>` names that other code uses for the headers, and [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKit.

### How the tables are generated

The files under `native/generated/` are generated C++, committed so that building needs neither Perl nor Python. Their inputs are WebKit's name lists. Those are still in `webkit/` (the code no crate has claimed yet), because the same lists also generate the element factories that `domtree` and `svgdom` hold; they move when that generation has an owner too:

| Input (under `webkit/Source/WebCore/`) | Generator | Tables |
|---|---|---|
| `html/HTMLTagNames.in`, `html/HTMLAttributeNames.in`, `svg/svgtags.in`, `svg/svgattrs.in`, `mathml/mathtags.in`, `mathml/mathattrs.in`, `svg/xlinkattrs.in`, `xml/xmlattrs.in`, `xml/xmlnsattrs.in` | `dom/make_names.pl` | the per-namespace tables, `NodeName`, `TagName`, `Namespace` |
| `css/WebKitFontFamilyNames.in` | `dom/make_names.pl --fonts` | `WebKitFontFamilyNames` |
| `dom/EventNames.json` | `dom/make-event-names.py` | `EventNames` |

After changing a name list, run [regenerate-tables.sh](regenerate-tables.sh); `regenerate-tables.sh --check` fails if a committed table is out of date. It runs the same commands as WebKit's CMake build (`webkit/Source/WebCore/WebCoreMacros.cmake`) and needs Perl and Python 3.

## Dependencies

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../margen-wtf/README.md): WTF, plus the WebCore base the tables use (per-thread data, common atom strings, WebCore's `config.h`) |
| Build | [`margen-build`](../margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU) |

Crates that use it: [`textshape`](../../support/textshape/README.md) (generic family names) and [`cssparse`](../../cssparse/README.md), and through `cssparse`'s include roots `htmlparse` and the DOM crates.

## Build and test

```bash
cargo test -p webnames
```

Setup (clang 20 and the GLib, ICU, HarfBuzz and libxml2 development packages) is described once, in [CONTRIBUTING.md](../../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../../scripts/margen-build).

Tests: [tests/names.rs](tests/names.rs) (11 tests: elements per namespace, unknown and misplaced elements, attributes per namespace, unknown and misplaced attributes, element qualified names, namespace URIs, tag ids, event types, event handler attributes, generic font families, lookups from many threads). `cargo test` also runs the documentation example in `src/lib.rs`.

## Status

New. Builds and passes its tests on its own, on top of `margen-wtf` (which carries the three things the tables use from the WebCore base: WebCore's `config.h`, the per-thread data `ThreadGlobalData` and the common atom strings). `cssparse` links it for its own C++ (see [docs/DECISIONS.md](../../../docs/DECISIONS.md), "webnames, the name tables crate").

CSS property names are not here yet (see above and [docs/STUBS.md](../../../docs/STUBS.md)).
