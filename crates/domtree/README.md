# domtree

**WebKit's DOM on its own: documents, elements, text, attributes, tree changes, selectors and serialization.**

[![Pipeline 1 of 4 · Document](https://img.shields.io/badge/pipeline-1_of_4_%C2%B7_Document-B6DE39?labelColor=181B17)](../../README.md)
[![Status: done](https://img.shields.io/badge/status-done-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#inside-the-c-it-compiles)

Where it sits: **Document** › Style › Layout › Paint (the document every later step reads). The main README shows [the four parts](../../README.md#use-all-of-it-or-one-part).

The DOM is the tree of nodes a browser builds from a page and that scripts change through calls like `appendChild`, `setAttribute` and `querySelector`. This crate is WebKit's implementation of that tree, cut away from everything above it. No style computation, no layout, no painting, no loading.

It holds more than bare nodes. It also carries the HTML element classes (so a `<textarea>` is a real `HTMLTextAreaElement` with its own behaviour), the CSS object model objects attached to the document (`element.style`, `document.styleSheets`), and the selector matching behind `querySelector` and `matches`.

Some DOM operations normally ask a higher part of the engine a question: does this element have a layout box, what is its computed style, please schedule a style update. In this crate those questions go to a "layer registry", a table of interfaces that higher crates fill in when they are linked. With nothing registered, each interface gives a neutral answer (no box, no style, nothing to schedule), so the DOM works on its own.

Stop here when you want a DOM to build, query and write out as markup. It does not parse HTML: use [`markdom`](../markdom/README.md) for that.

## Example

Build an element, give it a class and some text, write it out as markup and match it against a selector. This is the documentation example in [src/lib.rs](src/lib.rs), so `cargo test -p domtree` runs it.

```rust
use domtree::Document;
let doc = Document::new("http://example.test/");
let body = doc.create_element("div").unwrap();
body.set_attribute("class", "a b").unwrap();
body.append_child(&doc.create_text("hi")).unwrap();
assert_eq!(body.serialize_node(), "<div class=\"a b\">hi</div>");
assert!(body.matches("div.a").unwrap());
```

```bash
cargo test -p domtree
```

## What it takes and gives

| Takes | Gives |
|---|---|
| API calls (create, append, set attribute, query, ...) | A DOM tree you can build, change, query and serialize |
| Optionally, a user-strings provider and a locale provider from your program | The text the engine shows (button labels, validation messages) in the user's language, and numbers and dates written the way the user's locale writes them |

## What works today, and what is planned

**Works today:**

- Building and changing trees: elements, text, attributes, `cloneNode`, and the errors the DOM specifies (`HierarchyRequestError` and so on).
- Selectors: `querySelector`, `querySelectorAll` and `matches`.
- Shadow trees: attach a shadow root to an element, fill it, and select inside it.
- A document is freed when the last handle to it or to one of its nodes goes, whatever was done with it before.
- Serializing back to markup (`outerHTML`, `innerHTML`), and the value of a text control such as `<textarea>`.
- Your program's own words and number formats for the text the engine shows (see below).
- The geometry of elements (`offsetTop`, `getBoundingClientRect()` and the like) from a layout engine that a crate above registers with `domtree::geometry`; without one every size is 0.
- It works alone, with no style, layout or painting code linked.

**Planned:** nothing further. The Rust API is small on purpose: what you need to build, change, search and write a tree. The full DOM API, generated from WebIDL, is in [`margen`](../margen/README.md), in every supported language.

## Rust API

Everything is in [src/lib.rs](src/lib.rs), over a small C bridge ([shim/domtree_ffi.cpp](shim/domtree_ffi.cpp)). It covers the basics below and nothing else.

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
| `Node::query_selector`, `query_selector_all`, `matches` | Selector matching. `query_selector_all_count` returns the number of matches without making a handle for each. |
| `Node::attach_shadow(mode)`, `shadow_root()` | `attachShadow` and the shadow root of an element, open or closed (`ShadowRootMode`). |
| `Document::downgrade() -> WeakDocument` | A handle that does not keep the document alive; `is_alive()` says whether it still exists. |
| `Node::serialize_node`, `serialize_children` | `outerHTML` and `innerHTML`. |
| `Node::set_control_value`, `set_inner_text_value`, `control_value` | Value of a text control such as `<textarea>`. |
| `Node::as_ptr`, `unsafe Node::from_raw` | The underlying `WebCore::Node*`, for the crates built on this one (`markdom`, `svgdom`). |
| `DomError(i32)` | A DOMException code (3 HierarchyRequestError, 8 NotFoundError, 12 SyntaxError, ...), or `-1` when the operation does not apply to the node. |
| `DOM` | The engine-thread initializer (`margen_wtf::engine::Initializer`) the native DOM needs: it has `webnames` build the name tables. Every call above runs after it; `markdom` and `svgdom` ensure it from their own initializers. |

### Strings and locales: `domtree::localization`

The labels and messages the engine shows ("Submit", "Choose File", "Use at least 5 characters") and the way it writes numbers and dates in form controls depend on the user's language, which only the application knows. The application can install two providers, in [src/localization.rs](src/localization.rs), or through the C functions in [include/margen/localization.h](include/margen/localization.h). With neither installed the engine shows WebKit's English and writes numbers and dates the plain way (`1234.5`, `2026-12-17`, `09:05`).

| Item | What it does |
|---|---|
| `trait UserStrings` | `translate(english, context)` returns the text to show for an English string, or `None` to keep the English. `context` tells apart strings with the same English (the "Submit" of an image input's alt text has `Some("Submit (input element)")`). `translate_plural(singular, plural, count)` does the same for a message with a count. |
| `trait LocaleProvider`, `LocaleData` | `locale(identifier)` describes a locale (`"fr-FR"`): digits, separators, signs, LDML date and time patterns, month names, AM/PM labels, writing direction. Every field is optional; what is left out keeps the plain value. `LocaleData::with_ascii_digits()` is a starting point. |
| `set_user_strings`, `clear_user_strings`, `set_locale_provider`, `clear_locale_provider` | Install, replace or remove a provider for the whole process. A replaced provider is dropped once. |
| `localization::sys` | The raw C declarations, generated from `localization.h`, for hosts that bind the C header themselves. |

```rust
use domtree::localization::{self, LocaleData, LocaleProvider, UserStrings};

struct French;
impl UserStrings for French {
    fn translate(&self, english: &str, _context: Option<&str>) -> Option<String> {
        match english {
            "Submit" => Some("Envoyer".into()),
            "Fill out this field" => Some("Veuillez renseigner ce champ.".into()),
            _ => None, // keep the English
        }
    }
}
impl LocaleProvider for French {
    fn locale(&self, identifier: &str) -> Option<LocaleData> {
        identifier.starts_with("fr").then(|| LocaleData {
            decimal_separator: Some(",".into()),
            group_separator: Some("\u{202f}".into()),
            date_format: Some("dd/MM/y".into()),
            ..LocaleData::with_ascii_digits()
        })
    }
}

localization::set_user_strings(French);
localization::set_locale_provider(French);
// ... create documents ...
localization::clear_user_strings();
localization::clear_locale_provider();
```

A translated message that is a `printf` format (`"Value must be less than or equal to %s"`) must use the same conversions as the English; otherwise the engine keeps the English for that message. Providers may be called from the thread that drives the document, so they must be `Send + Sync`.

`Document` and `Node` hold a reference to the native object and release it on drop. A node stays alive as long as you hold a handle to it, even after its `Document` handle is dropped. Neither type is `Send` or `Sync`: use them from the thread that created them.

## Crates it pulls in

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../internal/margen-wtf/README.md) (also for the engine thread), [`webnames`](../internal/webnames/README.md) (the name tables, built by the `DOM` initializer), [`cssparse`](../cssparse/README.md), [`webdata`](../internal/webdata/README.md), [`resload`](../support/resload/README.md), [`htmlparse`](../htmlparse/README.md), [`margen-abi`](../internal/margen-abi/README.md) (the C conventions of `include/margen/localization.h`), [`fontcore`](../support/fontcore/README.md) (`FontCascade` in form controls, with no font backend). No paint crate: images, drag images and SVG filter effects are handles the paint layer fills ([docs/ARCHITECTURE.md](../../docs/ARCHITECTURE.md#crate-dependencies)) |
| Build | [`margen-build`](../internal/margen-build/README.md), `cc` |
| System libraries | That of `margen-wtf` (ICU). HarfBuzz and libxml2 headers must be installed. |

## Inside: the C++ it compiles

532 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `dom/` | 199 | Nodes, elements, documents, events, ranges, mutation observers |
| `html/` (with `shadow/`, `forms/`, `closewatcher/`) | 157 | The HTML element classes |
| `dom/cssom/` | 135 | CSS object model objects attached to the document |
| `dom/csp/`, `dom/editing/`, `dom/selectors/`, `dom/glib/` | 20 | Content Security Policy, the editing pieces the DOM needs, selector matching, GLib pointer events |
| `platform/` | 13 | `DeprecatedGlobalSettings.cpp`; word and sentence boundaries (`text/TextBoundaries.cpp`); the user-visible strings (`LocalizedStrings.cpp`), the `Locale` base class and WebKit's plain locale (`text/PlatformLocale.cpp`, `text/LocaleNone.cpp`), and the bridge to the application's providers (`margen/HostLocalization.cpp`); the small platform classes the DOM's events and form controls use (`SharedStringHash`, `ScrollAlignment`, `PlatformKeyboardEvent`, `SleepDisabler`, `FileChooser`, `graphics/Icon`) |
| `fileapi/` | 4 | `Blob`, `BlobBuilder`, `File` and `FileList` |
| generated | 3 | `HTMLElementFactory.cpp`, `Settings.cpp` (the page-less settings the DOM reads), `UserAgentStyleSheetsData.cpp` (the built-in style sheets, from `css/make-css-file-arrays.pl`) |

Plus `Source/Margen/DocumentGeometry.cpp` (the geometry questions a layout crate answers), [shim/domtree_ffi.cpp](shim/domtree_ffi.cpp), the bridge between Rust and C++, and [shim/localization.cpp](shim/localization.cpp), the C functions of `include/margen/localization.h`.

The URL, origin and security-policy files that used to be here are now in [`webdata`](../internal/webdata/README.md), and the name tables (including `EventNames`) in [`webnames`](../internal/webnames/README.md); `domtree` uses them through those crates.

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

To check that a few files compile without building all 532, set `MARGEN_NATIVE_ONLY` to a substring of their path, for example `MARGEN_NATIVE_ONLY=dom/Range cargo build -p domtree`. The result cannot be linked; it is only a compile check.

The C functions that Rust calls in the C++ are declared once, in [include/margen/domtree.h](include/margen/domtree.h). The C++ shim includes that header, so the compiler rejects a definition that does not match, and the Rust declarations in the `sys` module are generated from it when the crate builds ([architecture](../../docs/ARCHITECTURE.md#the-c-header)).

## Build and test

```bash
cargo build -p domtree   # compiles
cargo test -p domtree    # links and passes
```

Setup (clang 20 and the ICU, HarfBuzz and libxml2 development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

Tests: [tests/tree.rs](tests/tree.rs) covers building and serializing, mutation and its errors, attributes and clones, selectors, and the text-control path. [tests/localization.rs](tests/localization.rs) covers the English and plain-locale defaults, a user-strings provider and a locale provider used by the engine, translated formats with the wrong conversions refused, providers released once, the `<details>` shadow style sheet, and [tests/c/localization_test.c](tests/c/localization_test.c), the same through the C header. The localization tests call the engine through a test-only library ([tests/fixture](tests/fixture)). The examples in this file run as documentation tests.

Every native call runs on the process's one engine thread ([`margen_wtf::engine`](../internal/margen-wtf/README.md#the-engine-thread)), which every Margen crate shares: it is WebKit's main thread, and the crate's `DOM` initializer has `webnames` build the name tables there before the first call, because WebKit's atom strings belong to the thread that made them. `markdom` and `svgdom` use the same thread, as do the other crates' Rust APIs, so a program can use them all together ([engine-tests](../internal/engine-tests/README.md) does). How the tests were made to pass: [docs/plans/stage1-link.md](../../docs/plans/stage1-link.md) ("The tests pass").

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
