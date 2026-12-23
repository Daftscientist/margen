# margen

**The `Window` and the web API (the DOM, the HTML elements, the CSS object model) for Rust, and `libmargen`, the shared library that C, C++, Python and Bun load.**

[![Language bindings](https://img.shields.io/badge/bindings-Rust_·_C_·_C%2B%2B_·_Python_·_Bun-B6DE39?labelColor=181B17)](../../bindings/README.md)
[![Status: first part works](https://img.shields.io/badge/status-first_part_works-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#what-is-in-the-crate)

A program that uses Margen creates one object, the `Window` a browser gives a page, with the content, the settings of a browser window and the engines it wants. From then on everything is the standard web API: `document.querySelector`, `element.classList.add`, `addEventListener`, `getComputedStyle`, with the web's names in each language's spelling. The design is in [docs/BINDINGS.md](../../docs/BINDINGS.md#the-public-api-decided-2026-12-21).

The functions themselves are generated from WebKit's WebIDL by [`margen-bindgen`](../internal/margen-bindgen/README.md) and compiled into the crates that own their C++: the DOM and events into [`domtree`](../domtree/README.md), the HTML elements into [`markdom`](../markdom/README.md), the CSS object model into [`cssstyle`](../cssstyle/README.md). This crate adds the `Window` and puts them together, as a Rust library and as one C library.

## Example

Rust. This is the documentation example in [src/lib.rs](src/lib.rs), so `cargo test -p margen` runs it.

```rust
use margen::{Engine, Window, WindowInit};

let window = Window::new(WindowInit {
    html: Some("<style>h1 { color: rebeccapurple }</style><article class=card><h1>Hello</h1><a href=leo>Profile</a></article>".into()),
    base_url: Some("https://example.com/users/".into()),
    engines: vec![Engine::Style],
    ..Default::default()
})
.unwrap();
let document = window.document();
let card = document.query_selector(".card").unwrap().unwrap();
card.class_list().add(&["active"]).unwrap();
assert_eq!(card.class_name(), "card active");
let heading = card.query_selector("h1").unwrap().unwrap();
let style = window.get_computed_style(&heading, None).unwrap();
assert_eq!(style.get_property_value("color").unwrap(), "rgb(102, 51, 153)");
```

C++, with the header-only layer over the C API ([include/margen/margen.hpp](include/margen/margen.hpp)). A failing call throws `margen::DomException`; handles release themselves.

```cpp
#include <margen/margen.hpp>

margen::Window window({ .html = "<article class=card><h1>Hello</h1></article>", .engines = { margen::Engine::Style } });
margen::Document document = window.document();
std::optional<margen::Element> card = document.query_selector(".card");
card->class_list().add({ "active", "wide" });
std::string color = window.get_computed_style(*card).get_property_value("color");
```

C: `margen_window_new` with a `margen_window_init`, then the web API as `margen_<interface>_<member>` ([include/margen/margen.h](include/margen/margen.h)). In C every handle and every returned string is yours to release, and every status is yours to check; the rules are in [docs/BINDINGS.md](../../docs/BINDINGS.md).

## What it takes and gives

| Takes | Gives |
|---|---|
| The content: `html` (parsed as a browser parses a page; leave it out for an empty document to build with the DOM), `content_type` (`text/html`, `application/xhtml+xml` or `application/xml`) and `base_url` | `window.document`, a document made from it; relative URLs resolve against the base URL |
| The settings of a browser window: `width` and `height` (the viewport in CSS pixels), `device_pixel_ratio`, `media_type` (`screen` or `print`), `color_scheme` (`light` or `dark`) | `inner_width`, `inner_height`, `device_pixel_ratio`; media queries, viewport units and `light-dark()` follow them |
| The engines to run: `Style` | `get_computed_style(element)`, live: it follows changes to the document and its style sheets |
| Calls of the web API | The DOM, the HTML elements and the CSS object model, as generated from WebIDL (some 1,800 functions); the [coverage report](../internal/margen-bindgen/COVERAGE.md) lists what each group has and what it leaves out |

A setting the window refuses fails with the web's error for it: `TypeError` for an unknown colour scheme, `NotSupportedError` for an engine that is not built yet. A member whose engine is not in the list fails with `NotSupportedError`, naming the engine to add.

**Nothing is fetched and no script runs** ([DECISIONS.md](../../docs/DECISIONS.md), "fonts, style sheets and other resources, and scripts"). Style sheets, fonts and images named by URL are not loaded; inline `<style>`, `style` attributes and `data:` URLs apply. `<script>` elements stay in the document as inert elements, with their text, and `onclick` and the other handler attributes stay attributes. The window's own test checks all of this ([tests/window.rs](tests/window.rs)).

## The languages

The supported languages run the same 34-case [conformance suite](../../bindings/conformance/README.md) against this library, in CI (the engine job of [`.github/workflows/bindings.yml`](../../.github/workflows/bindings.yml), on Depot through [`scripts/margen-bindings`](../../scripts/margen-bindings)):

| Language | How it reaches the engine | Runner |
|---|---|---|
| Rust | this crate: `margen::Window`, `margen::dom`, `margen::html`, `margen::cssom` | [tests/conformance.rs](tests/conformance.rs) |
| C | `libmargen.so` and `#include <margen/margen.h>` | [bindings/c](../../bindings/c/test/conformance.c) |
| C++ | the same library and `#include <margen/margen.hpp>`, header-only C++20 | [bindings/cpp](../../bindings/cpp/test/conformance.cpp) |
| Python | [bindings/python](../../bindings/python/README.md) loads `libmargen.so` | [test_conformance.py](../../bindings/python/tests/test_conformance.py) |
| Bun | [bindings/js](../../bindings/js/README.md) calls `libmargen.so` through `bun:ffi` | [conformance.mjs](../../bindings/js/test/conformance.mjs) |

Node, Go, C# and Swift are not supported yet; they keep building, and run the suite against both the engine and the C test double ([bindings/README.md](../../bindings/README.md)).

## Installing it without compiling the engine

The engine is WebKit's C++, so building this crate from the repository takes a long time. A release publishes it prebuilt: the C and C++ SDK archive, a Python wheel (`margen-engine`), npm packages for Bun, and Rust crates (`margen` and `margen-abi`, with no C++ in them) whose build downloads `libmargen`, checks its SHA-256 and links it, or builds the engine from source when there is none for your machine. One package per language, not one per crate: this crate's library is the one file all of them load. **Nothing is published yet**; what is, and how to install each language, is in [docs/INSTALL.md](../../docs/INSTALL.md), and how a release is made is in [docs/DISTRIBUTION.md](../../docs/DISTRIBUTION.md). [`distribution/package.py`](../../distribution/package.py) stages the published crates from this one.

## What works today, and what is planned

**Works today:**

- The `Window` with its content, settings and the `Style` engine, in Rust, C, C++, Python and Bun.
- The DOM, events and mutation observers, the HTML elements and the CSS object model, as far as the generator covers them.
- `libmargen.so` exports the C API and nothing else: the names the headers declare, checked by [tests/exports.rs](tests/exports.rs). WebKit's and Rust's own symbols stay inside it.
- Calls from any thread: a `Window` and every object are `Send` and `Sync`, a call from a thread other than the engine's is handed to it, a listener runs on the thread that dispatched, and `window.batch(f)` runs many calls in one hop (Rust, C++ and Python; `margen_run_on_document_thread` in C). Python has coroutines and Bun promises for every call. The engine's thread is one Margen starts, so each call your program makes, from its main thread too, is handed over: from Rust that costs about 3 microseconds, against about 40 nanoseconds for a call inside `batch`; other languages are in [bindings/README.md](../../bindings/README.md#on-and-off-the-document-thread), and the rules in [docs/BINDINGS.md](../../docs/BINDINGS.md#18-threading).
- The test counters (`margen_testing_*` in `margen/abi.h`) that the conformance suite uses to see that no object or string leaks and that no call touches the engine from the wrong thread.

**Planned** (each listed with its owner in [docs/STUBS.md](../../docs/STUBS.md), "Bindings on the real engine"):

- The `Layout` engine, `boxes`, `record` and `rasterize`, when `boxlayout` and the painting crates join the window.
- The `Load` engine, through which the host loads a page's style sheets, fonts and images (today nothing is loaded, the decided default), `fonts` with Margen's bundled fonts by default, and a clock on the window.
- One package per crate, as the design asks; today `margen` holds everything.
- Python as a generated CPython extension, for speed.
- Windows and macOS packages of the library. The crate builds it there and its tests pass ([docs/PLATFORMS.md](../../docs/PLATFORMS.md)); no package or other language uses those builds yet.

## What is in the crate

| Path | What |
|---|---|
| [src/lib.rs](src/lib.rs) | The Rust API: `Window`, `WindowInit`, `Engine`, `init`, and the generated `dom`, `html`, `cssom` modules |
| [tests/semantics.rs](tests/semantics.rs) | Rust's own rules applied to the library's types: ownership and drop order, `Send` and `Sync`, closures, errors |
| [tests/threads.rs](tests/threads.rs) | Threads: eight threads on one document, a window made, used and dropped on three, listeners on the dispatching thread, batches, concurrent re-entrant listeners, and what a call costs on and off the document thread |
| [tests/own_thread.rs](tests/own_thread.rs) | A program that gives the engine a thread of its own: direct calls there, an error elsewhere |
| [include/margen/margen.h](include/margen/margen.h) | The C API in one include, and `margen_init` |
| [include/margen/window.h](include/margen/window.h) | The Window's C API |
| [include/margen/margen.hpp](include/margen/margen.hpp) | The C++ Window, over the generated C++ layer in `webapi/margen/web.hpp` |
| [shim/window.cpp](shim/window.cpp) | The Window, in C++ on WebCore |
| [build.rs](build.rs) | Compiles the shim and links `libmargen.so` so that it exports exactly the C API |
| [webapi/](webapi/) | Generated by `scripts/margen-bindgen`: the C++ layer (`web.hpp`, `web_runtime.hpp`). Do not edit |
| [tests/](tests/) | The window, the library's exports, and Rust's conformance runner |

```bash
cargo test -p margen                       # the window, the exports and the conformance suite, in Rust
cargo build --release -p margen            # target/release/libmargen.so
sh bindings/conformance/run-engine.sh target/release/libmargen.so build/reports   # C, C++, Python and Bun
```

## License

Licensed file by file: what Margen's contributors wrote is `MIT OR Apache-2.0`, and the files taken from WebKit keep their licences (BSD, and the LGPL for part of them). The `license` field of this crate's [Cargo.toml](Cargo.toml) is the exact expression for all its files, and [docs/LICENSING.md](../../docs/LICENSING.md#the-crates) says what it asks of a program that uses the crate.
