# domtree

WebKit's DOM on its own: documents, elements, text, attributes, tree mutation, selector matching and serialization back to markup. No style computation, no layout, no painting, no loading.

## What it is

The DOM is the tree of nodes a browser builds from a page and that scripts change through calls like `appendChild`, `setAttribute` and `querySelector`. This crate is WebKit's implementation of that tree, cut away from everything above it.

It holds more than bare nodes. It also carries the HTML element classes (so a `<textarea>` is a real `HTMLTextAreaElement` with its own behaviour), the CSS object model objects attached to the document (`element.style`, `document.styleSheets`), and the selector matching behind `querySelector` and `matches`.

Some DOM operations normally ask a higher part of the engine a question: does this element have a layout box, what is its computed style, please schedule a style update. In this crate those questions go to a "layer registry", a table of interfaces that higher crates fill in when they are linked. With nothing registered, each interface gives a neutral answer (no box, no style, nothing to schedule), so the DOM works on its own.

## What it takes and gives

| Takes | Gives |
|---|---|
| API calls (create, append, set attribute, query, ...) | A DOM tree you can build, change, query and serialize |

It does not parse HTML. To turn markup into a tree, use [`markdom`](../markdom/README.md), which fills a `domtree::Document`.

## Rust API

Everything is in [src/lib.rs](src/lib.rs). The Rust API is a thin, hand-written test surface over a small C bridge ([shim/domtree_ffi.cpp](shim/domtree_ffi.cpp)). It covers the basics below and nothing else. The full DOM API is meant to come later from the WebIDL-generated C ABI described in the [top-level README](../../README.md#web-apis-in-any-language).

| Item | What it does |
|---|---|
| `Document::new(url)` | A new, empty document with default settings. |
| `Document::node()` | The document as a `Node` (the root of the tree). |
| `Document::create_element(name)` | `document.createElement`. Fails with `DomError(5)` (InvalidCharacterError) on a bad name. |
| `Document::create_text(data)` | `document.createTextNode`. |
| `Document::create_textarea()` | A `<textarea>`, for exercising the text-control code path. |
| `Node::append_child`, `insert_before`, `remove_child`, `replace_child` | Tree mutation. Errors are DOMException codes. |
| `Node::set_attribute`, `remove_attribute`, `attribute` | Attributes. |
| `Node::set_text_content`, `text_content` | `textContent`. |
| `Node::clone_node(deep)` | `cloneNode`. |
| `Node::parent`, `first_child`, `next_sibling` | Walking the tree. |
| `Node::kind() -> NodeKind`, `node_name()` | `nodeType` (`Element`, `Text`, `Comment`, `Document`, `Other(n)`) and `nodeName`. |
| `Node::query_selector`, `query_selector_all_count`, `matches` | Selector matching. `query_selector_all_count` returns only the number of matches. |
| `Node::serialize_node`, `serialize_children` | `outerHTML` and `innerHTML`. |
| `Node::set_control_value`, `set_inner_text_value`, `control_value` | Value of a text control such as `<textarea>`. |
| `Node::as_ptr`, `unsafe Node::from_raw` | The underlying `WebCore::Node*`, for the crates built on this one (`markdom`, `svgdom`). |
| `DomError(i32)` | A DOMException code (3 HierarchyRequestError, 8 NotFoundError, 12 SyntaxError, ...), or `-1` when the operation does not apply to the node. |

```rust
use domtree::Document;
let doc = Document::new("http://example.test/");
let div = doc.create_element("div").unwrap();
div.set_attribute("class", "a b").unwrap();
div.append_child(&doc.create_text("hi")).unwrap();
assert_eq!(div.serialize_node(), "<div class=\"a b\">hi</div>");
assert!(div.matches("div.a").unwrap());
```

`Document` and `Node` hold a reference to the native object and release it on drop. A node stays alive as long as you hold a handle to it, even after its `Document` handle is dropped. Neither type is `Send` or `Sync`: use them from the thread that created them.

## What C++ it compiles

515 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `dom/` | 200 | Nodes, elements, documents, events, ranges, mutation observers |
| `html/` (with `shadow/`, `forms/`, `closewatcher/`) | 157 | The HTML element classes |
| `dom/cssom/` | 135 | CSS object model objects attached to the document |
| `dom/csp/`, `dom/editing/`, `dom/selectors/`, `dom/glib/` | 20 | Content Security Policy, the editing pieces the DOM needs, selector matching, GLib pointer events |
| `platform/` | 1 | `DeprecatedGlobalSettings.cpp` |
| generated | 2 | `HTMLElementFactory.cpp`, `Settings.cpp` (the page-less settings the DOM reads) |

Plus [shim/domtree_ffi.cpp](shim/domtree_ffi.cpp), the bridge between Rust and C++.

The URL, origin and security-policy files that used to be here are now in [`webdata`](../webdata/README.md), and the name tables (including `EventNames`) in [`webnames`](../webnames/README.md); `domtree` uses them through those crates.

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

To check that a few files compile without building all 515, set `MARGEN_NATIVE_ONLY` to a substring of their path, for example `MARGEN_NATIVE_ONLY=dom/Range cargo build -p domtree`. The result cannot be linked; it is only a compile check.

## Dependencies

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../margen-wtf/README.md), [`cssparse`](../cssparse/README.md), [`webdata`](../webdata/README.md), [`htmlparse`](../htmlparse/README.md) |
| Build | [`margen-build`](../margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU). GLib, HarfBuzz and libxml2 headers must be installed. |

## Build and test

```bash
cargo build -p domtree   # compiles
cargo test -p domtree    # does not link yet, see Status
```

Setup (clang 20 and the GLib, ICU, HarfBuzz and libxml2 development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

Tests: [tests/tree.rs](tests/tree.rs) (5 tests: building and serializing, mutation and its errors, attributes and clones, selectors, the text-control path).

## Status

**Compiles, but the test binary does not link yet.** The C++ in this crate calls 153 functions and data items that no crate provides yet. The count is 153 unique undefined symbols (release profile, `margen-build domtree`, 2026-12-17; the linker lists them all). It was 203 on 2026-12-16: the URL, origin, MIME type, text decoding, geometry and colour symbols are gone since `webdata`, `gfxtypes` and `webnames` took over those files, and the page `Settings` object no longer blocks the link (the DOM reads a page-less settings value that `pagerun` will fill in). What is left, in five groups:

| Missing piece | Symbols | Future crate |
|---|---|---|
| Resource loading and files: the resource cache (`CachedResource`, `CachedImage`, `MemoryCache`), requests and responses, `FormData`, blob URLs, `File`, `FileList` and `FileChooser`, integrity digests, the `@import` fetch, private click measurement | 63 | `resload` |
| User-visible strings: form-control labels, validation messages, accessibility labels, the built-in style sheets of `<details>` and `<meter>` | 46 | none yet (platform text) |
| Number, date and locale helpers behind `<input type=number>`, `date` and `time`: `Decimal`, `DateComponents`, `Locale`, `DateTimeFormat` | 37 | none yet (platform helpers) |
| Fonts and scrolling: `FontCascade`, `FontGenericFamilies`, `ScrollAlignment` | 3 | `textshape`; `rendertree` |
| Small platform pieces: `DragData`, `Icon`, `PlatformKeyboardEvent`, `SleepDisabler` | 4 | none yet |

None of them is DOM code. Until those crates exist, the tests are written but cannot run on their own. The earlier analysis, which was written when the count was 203 and the groups were different, is in [docs/cut/G3-design.md](../../docs/cut/G3-design.md) (search for "what blocks the link"). The DOM code itself was tested as part of the whole-engine CMake build described in the [top-level README](../../README.md#status).
