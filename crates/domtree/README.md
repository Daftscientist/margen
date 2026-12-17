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
| Optionally, a user-strings provider and a locale provider from the application | The text the engine shows (button labels, validation messages) in the user's language, and numbers and dates written the way the user's locale writes them |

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

### Strings and locales: `domtree::localization`

The labels and messages the engine shows ("Submit", "Choose File", "Use at least 5 characters") and the way it writes numbers and dates in form controls depend on the user's language, which only the application knows. The application can install two providers, in [src/localization.rs](src/localization.rs), or through the C functions in [include/margen/localization.h](include/margen/localization.h). With neither installed the engine shows WebKit's English and writes numbers and dates the plain way (`1234.5`, `2026-12-17`, `09:05`).

| Item | What it does |
|---|---|
| `trait UserStrings` | `translate(english, context)` returns the text to show for an English string, or `None` to keep the English. `context` tells apart strings with the same English (the "Submit" of an image input's alt text has `Some("Submit (input element)")`). `translate_plural(singular, plural, count)` does the same for a message with a count. |
| `trait LocaleProvider`, `LocaleData` | `locale(identifier)` describes a locale (`"fr-FR"`): digits, separators, signs, LDML date and time patterns, month names, AM/PM labels, writing direction. Every field is optional; what is left out keeps the plain value. `LocaleData::with_ascii_digits()` is a starting point. |
| `set_user_strings`, `clear_user_strings`, `set_locale_provider`, `clear_locale_provider` | Install, replace or remove a provider for the whole process. A replaced provider is dropped once. |
| `localization::sys` | The raw C declarations, for hosts that bind the C header themselves. |

```rust
use domtree::localization::{self, UserStrings};

struct French;
impl UserStrings for French {
    fn translate(&self, english: &str, _context: Option<&str>) -> Option<String> {
        match english {
            "Submit" => Some("Envoyer".into()),
            _ => None,
        }
    }
}
localization::set_user_strings(French);
```

A translated message that is a `printf` format (`"Value must be less than or equal to %s"`) must use the same conversions as the English; otherwise the engine keeps the English for that message. Providers may be called from the thread that drives the document, so they must be `Send + Sync`.

`Document` and `Node` hold a reference to the native object and release it on drop. A node stays alive as long as you hold a handle to it, even after its `Document` handle is dropped. Neither type is `Send` or `Sync`: use them from the thread that created them.

## What C++ it compiles

520 `.cpp` files, listed in [native/sources.txt](native/sources.txt):

| Directory (under `Source/WebCore/`) | Files | What |
|---|---|---|
| `dom/` | 200 | Nodes, elements, documents, events, ranges, mutation observers |
| `html/` (with `shadow/`, `forms/`, `closewatcher/`) | 157 | The HTML element classes |
| `dom/cssom/` | 135 | CSS object model objects attached to the document |
| `dom/csp/`, `dom/editing/`, `dom/selectors/`, `dom/glib/` | 20 | Content Security Policy, the editing pieces the DOM needs, selector matching, GLib pointer events |
| `platform/` | 5 | `DeprecatedGlobalSettings.cpp`; the user-visible strings (`LocalizedStrings.cpp`), the `Locale` base class and WebKit's plain locale (`text/PlatformLocale.cpp`, `text/LocaleNone.cpp`), and the bridge to the application's providers (`margen/HostLocalization.cpp`) |
| generated | 3 | `HTMLElementFactory.cpp`, `Settings.cpp` (the page-less settings the DOM reads), `UserAgentStyleSheetsData.cpp` (the built-in style sheets, from `css/make-css-file-arrays.pl`) |

Plus [shim/domtree_ffi.cpp](shim/domtree_ffi.cpp), the bridge between Rust and C++, and [shim/localization.cpp](shim/localization.cpp), the C functions of `include/margen/localization.h`.

The URL, origin and security-policy files that used to be here are now in [`webdata`](../webdata/README.md), and the name tables (including `EventNames`) in [`webnames`](../webnames/README.md); `domtree` uses them through those crates.

The code under `native/` is this crate's own source: edit it here. Each file lives in exactly one crate (the lowest one that needs it); headers that belong to a lower crate are reached through that crate's include roots. [native/PROVENANCE.tsv](native/PROVENANCE.tsv) records where each file came from in WebKitGTK 2.54.3.

To check that a few files compile without building all 515, set `MARGEN_NATIVE_ONLY` to a substring of their path, for example `MARGEN_NATIVE_ONLY=dom/Range cargo build -p domtree`. The result cannot be linked; it is only a compile check.

## Dependencies

| Kind | What |
|---|---|
| Margen crates | [`margen-wtf`](../margen-wtf/README.md), [`cssparse`](../cssparse/README.md), [`webdata`](../webdata/README.md), [`htmlparse`](../htmlparse/README.md), [`margen-abi`](../margen-abi/README.md) (the C conventions of `include/margen/localization.h`) |
| Build | [`margen-build`](../margen-build/README.md), `cc` |
| System libraries | Those of `margen-wtf` (GLib, ICU). GLib, HarfBuzz and libxml2 headers must be installed. |

## Build and test

```bash
cargo build -p domtree   # compiles
cargo test -p domtree --test localization   # links and passes
cargo test -p domtree    # the tree test does not link yet, see Status
```

Setup (clang 20 and the GLib, ICU, HarfBuzz and libxml2 development packages) is described once, in [CONTRIBUTING.md](../../CONTRIBUTING.md#setup). To build remotely instead, see [`scripts/margen-build`](../../scripts/margen-build).

Tests: [tests/tree.rs](tests/tree.rs) (5 tests: building and serializing, mutation and its errors, attributes and clones, selectors, the text-control path); [tests/localization.rs](tests/localization.rs) (8 tests: the English and plain-locale defaults, a user-strings provider and a locale provider used by the engine, translated formats with the wrong conversions refused, providers released once, the `<details>` shadow style sheet, and [tests/c/localization_test.c](tests/c/localization_test.c), the same through the C header). The localization tests call the engine through a test-only library ([tests/fixture](tests/fixture)), so they link and pass today.

## Status

**Compiles; the localization tests pass, but the `tree` test binary does not link yet.** The C++ in this crate calls 70 functions and data items that no crate provides yet. The count is 70 unique undefined symbols (release profile, `margen-build domtree`, 2026-12-17; the linker lists them all). It was 203 on 2026-12-16 and 153 earlier on 2026-12-17: the URL, origin, MIME type, text decoding, geometry and colour symbols are gone since `webdata`, `gfxtypes` and `webnames` took over those files, the page `Settings` object no longer blocks the link (the DOM reads a page-less settings value that `pagerun` will fill in), and the user-visible strings (46) and the number, date and locale helpers (37) are now in this crate and in `webdata`. What is left, in three groups:

| Missing piece | Symbols | Future crate |
|---|---|---|
| Resource loading and files: the resource cache (`CachedResource`, `CachedImage`, `MemoryCache`), requests and responses, `FormData`, blob URLs, `File`, `FileList` and `FileChooser`, integrity digests, the `@import` fetch, private click measurement | 63 | `resload` |
| Fonts and scrolling: `FontCascade`, `FontGenericFamilies`, `ScrollAlignment` | 3 | `textshape`; `rendertree` |
| Small platform pieces: `DragData`, `Icon`, `PlatformKeyboardEvent`, `SleepDisabler` | 4 | none yet (see [STUBS.md](../../docs/STUBS.md)) |

None of them is DOM code. Until those crates exist, the `tree` tests are written but cannot run on their own. The earlier analysis, which was written when the count was 203 and the groups were different, is in [docs/cut/G3-design.md](../../docs/cut/G3-design.md) (search for "what blocks the link"). The DOM code itself was tested as part of the whole-engine CMake build described in the [top-level README](../../README.md#status).
