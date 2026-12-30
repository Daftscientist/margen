# margen

**The `Window` and the web API (the DOM, the HTML elements, the CSS object model) for Rust, and `libmargen`, the shared library that C, C++, Python and Bun load.**

[![Language bindings](https://img.shields.io/badge/bindings-Rust_·_C_·_C%2B%2B_·_Python_·_Bun-B6DE39?labelColor=181B17)](../../bindings/README.md)
[![Status: first part works](https://img.shields.io/badge/status-first_part_works-536F0A?labelColor=181B17)](#what-works-today-and-what-is-planned)
[![Rust and C++](https://img.shields.io/badge/Rust_%2B_C%2B%2B-353C2D?labelColor=181B17)](#what-is-in-the-crate)

A program that uses Margen creates one object, the `Window` a browser gives a page, with the content, the settings of a browser window and the engines it wants. From then on everything is the standard web API: `document.querySelector`, `element.classList.add`, `addEventListener`, `getComputedStyle`, with the web's names in each language's spelling. The design is in [docs/BINDINGS.md](../../docs/BINDINGS.md#the-public-api-decided-2026-12-21).

The functions themselves are generated from WebKit's WebIDL by [`margen-bindgen`](../internal/margen-bindgen/README.md) and compiled into the crates that own their C++: the DOM and events into [`domtree`](../domtree/README.md), the HTML elements into [`markdom`](../markdom/README.md), the CSS object model into [`cssstyle`](../cssstyle/README.md), the geometry of elements into [`boxlayout`](../boxlayout/README.md). This crate adds the `Window` and puts them together, as a Rust library and as one C library.

## Example

Rust. These are the documentation examples of [src/lib.rs](src/lib.rs), so `cargo test -p margen` runs them.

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

With `Layout` in the engines, elements have geometry in the window's viewport:

```rust
use margen::cssom_view::{ElementCssomView, HtmlElementCssomView};
use margen::{html::HtmlElement, Engine, Window, WindowInit};

let window = Window::new(WindowInit {
    html: Some("<!doctype html><style>body { margin: 10px } div { width: 50%; height: 40px }</style><div></div>".into()),
    width: 800,
    engines: vec![Engine::Style, Engine::Layout],
    ..Default::default()
})
.unwrap();
let div = window.document().query_selector("div").unwrap().unwrap();
let rect = div.get_bounding_client_rect().unwrap();
assert_eq!((rect.x(), rect.y(), rect.width(), rect.height()), (10.0, 10.0, 390.0, 40.0));
div.set_attribute("style", "margin-top: 25px").unwrap();
assert_eq!(HtmlElement::downcast(&div).unwrap().offset_top().unwrap(), 25);
```

With `Animations` in the engines, the window has a clock that your program moves. Nothing else moves it:

```rust
use margen::{Engine, Window, WindowInit};

let window = Window::new(WindowInit {
    html: Some("<style>div { opacity: 1; transition: opacity 1s linear } .out { opacity: 0 }</style><div>Hello</div>".into()),
    engines: vec![Engine::Style, Engine::Animations],
    ..Default::default()
})
.unwrap();
let div = window.document().query_selector("div").unwrap().unwrap();
div.set_class_name("out").unwrap(); // the transition starts
window.advance(250.0).unwrap(); // a quarter of a second later
assert_eq!(window.get_computed_style(&div, None).unwrap().get_property_value("opacity").unwrap(), "0.75");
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
| The engines to run: `Style`, `Layout` and `Animations` (which both need `Style`), and `Load` with your hook | `Style`: `get_computed_style(element)`, live: it follows changes to the document and its style sheets. `Layout`: where elements are (`get_bounding_client_rect`, `offset_top`), also live. `Animations`: CSS animations, transitions and `animate`, at the time of the window. `Load`: the page's style sheets, `@import`, fonts and images, each from your hook; `loaded()` waits for them |
| Time, when you call `advance(ms)` | The animated values at that time, and the events of animations and transitions |
| Calls of the web API | The DOM, the HTML elements, the CSS object model, the geometry of elements and the Web Animations API, as generated from WebIDL (some 1,800 functions); the [coverage report](../internal/margen-bindgen/COVERAGE.md) lists what each group has and what it leaves out |

A setting the window refuses fails with the web's error for it: `TypeError` for an unknown colour scheme, `NotSupportedError` for `Layout` without `Style`. A member whose engine is not in the list fails with `NotSupportedError`, naming the engine to add.

**Nothing is fetched on its own and no script runs** ([DECISIONS.md](../../docs/DECISIONS.md), "fonts, style sheets and other resources, and scripts"). Without the `Load` engine, style sheets, fonts and images named by URL are not loaded; inline `<style>`, `style` attributes and `data:` URLs apply. With it, a function of yours answers each request ([docs/LOADING.md](../../docs/LOADING.md), tested in [tests/loading.rs](tests/loading.rs)). `<script>` elements stay in the document as inert elements, with their text, and `onclick` and the other handler attributes stay attributes. The window's own test checks all of this ([tests/window.rs](tests/window.rs)).

## The languages

The supported languages run the same two [conformance suites](../../bindings/conformance/README.md) (94 cases) against this library, in CI on GitHub's runners (the engine job of [`.github/workflows/bindings.yml`](../../.github/workflows/bindings.yml)):

| Language | How it reaches the engine | Runner |
|---|---|---|
| Rust | this crate: `margen::Window`, `margen::dom`, `margen::html`, `margen::cssom`, `margen::cssom_view`, `margen::web_animations` | [tests/conformance.rs](tests/conformance.rs) |
| C | `libmargen.so` and `#include <margen/margen.h>` | [bindings/c](../../bindings/c/test/conformance.c) |
| C++ | the same library and `#include <margen/margen.hpp>`, header-only C++20 | [bindings/cpp](../../bindings/cpp/test/conformance.cpp) |
| Python | [bindings/python](../../bindings/python/README.md) loads `libmargen.so` | [test_conformance.py](../../bindings/python/tests/test_conformance.py) |
| Bun | [bindings/js](../../bindings/js/README.md) calls `libmargen.so` through `bun:ffi` | [conformance.mjs](../../bindings/js/test/conformance.mjs) |

Node, Go, C# and Swift are not supported yet; they keep building, and run the suite against both the engine and the C test double ([bindings/README.md](../../bindings/README.md)).

## Installing it without compiling the engine

The engine is WebKit's C++, so building this crate from the repository takes a long time. A release publishes it prebuilt: the C and C++ SDK archive, a Python wheel (`margen-engine`), npm packages for Bun, and Rust crates (`margen` and `margen-abi`, with no C++ in them) whose build downloads `libmargen`, checks its SHA-256 and links it, or builds the engine from source when there is none for your machine. One package per language, not one per crate: this crate's library is the one file all of them load. **Nothing is published yet**; what is, and how to install each language, is in [docs/INSTALL.md](../../docs/INSTALL.md), and how a release is made is in [docs/DISTRIBUTION.md](../../docs/DISTRIBUTION.md). [`distribution/package.py`](../../distribution/package.py) stages the published crates from this one.

## What works today, and what is planned

**Works today:**

- The `Window` with its content, settings and engines, in Rust, C, C++, Python and Bun: `Style` for `getComputedStyle()`, `Layout` for the geometry of elements, `Animations` for what moves and `Load` for the files a page names.
- Loading: with `Load`, a function of yours answers for each style sheet, `@import`, web font and image; `window.loaded()` waits for them, and layout follows what arrives ([docs/LOADING.md](../../docs/LOADING.md), with what it does not load yet).
- Geometry, answered by [`boxlayout`](../boxlayout/README.md) when you list `Style` and `Layout`: `getBoundingClientRect()` and `getClientRects()` of elements and ranges, `offsetParent`, `offset*`, `client*`, `scroll*`, `checkVisibility()`, and what is at a point (`elementFromPoint()`). The document is laid out when you ask, in the window's viewport: flexbox, grid, columns, tables, form controls, shadow trees and the rest of what a browser lays out. After a change, only what changed is styled and laid out again. With `Layout`, `getComputedStyle()` gives the size a box really has (`width` is `390px`, not `50%`). Text is measured with the fonts Margen bundles, so the numbers are the same on every machine. An engine that is missing from the list, a document with something `boxlayout` cannot lay out (`content-visibility: auto`, or a `shape-outside` that is an image) and a member it does not answer (scrolling) are errors that say so; the limits are in [docs/STUBS.md](../../docs/STUBS.md), "The Layout engine on the Window".
- CSS animations, CSS transitions and the Web Animations API, run by [`animtimeline`](../animtimeline/README.md) when you list `Style` and `Animations`: `element.animate()`, `getAnimations()`, `Animation`, `KeyframeEffect`, the timelines and the events. `window.advance(ms)` is one frame, `ms` milliseconds later. No timer and no thread moves the time, so the same steps always give the same result. With `Layout` too, an animated `width` moves what is around it. The limits are in [docs/STUBS.md](../../docs/STUBS.md), "The Animations engine on the Window".
- The DOM, events and mutation observers, the HTML elements and the CSS object model, as far as the generator covers them.
- Focus, popovers, form validation and submission (the events fire and nothing is sent), and date, time, colour, month and week inputs, as in a browser. `<template shadowrootmode>` in the HTML makes a shadow tree. Not there: `<dialog>`, and moving the focus with the Tab key. The list is in [docs/STUBS.md](../../docs/STUBS.md#the-dom-and-html-through-the-window-2026-12-23).
- What the engine does a moment later: `run_tasks()` calls mutation observers and fires `slotchange` and `toggle`; `advance()` and the loading functions do so too. Nothing runs behind the program's back.
- `match_media()`, with its `change` event when `resize_to()` changes the answer. It needs `Style`.
- `libmargen.so` exports the C API and nothing else: the names the headers declare, checked by [tests/exports.rs](tests/exports.rs). WebKit's and Rust's own symbols stay inside it.
- Calls from any thread: a `Window` and every object are `Send` and `Sync`, a call from a thread other than the engine's is handed to it, a listener runs on the thread that dispatched, and `window.batch(f)` runs many calls in one hop (Rust, C++ and Python; `margen_run_on_document_thread` in C). Python has coroutines and Bun promises for every call. The engine's thread is one Margen starts, so each call your program makes, from its main thread too, is handed over: from Rust that costs about 3 microseconds, against about 40 nanoseconds for a call inside `batch`; other languages are in [bindings/README.md](../../bindings/README.md#on-and-off-the-document-thread), and the rules in [docs/BINDINGS.md](../../docs/BINDINGS.md#18-threading).
- The test counters (`margen_testing_*` in `margen/abi.h`) that the conformance suite uses to see that no object or string leaks and that no call touches the engine from the wrong thread.

**Planned** (each listed with its owner in [docs/STUBS.md](../../docs/STUBS.md), "Bindings on the real engine"):

- The output functions `boxes`, `record` and `rasterize`, when the painting crates join the window.
- A choice of `fonts` (today the bundled ones, and those a page loads with `@font-face` through the `Load` engine).
- One package per crate, as the design asks; today `margen` holds everything.
- Windows and macOS packages of the library. The crate builds it there and its tests pass ([docs/PLATFORMS.md](../../docs/PLATFORMS.md)), on Windows only with [a linker option](../../docs/PLATFORMS.md#the-linker-option-on-windows) that you set; no package or other language uses those builds yet.

## What is in the crate

| Path | What |
|---|---|
| [src/lib.rs](src/lib.rs) | The Rust API: `Window`, `WindowInit`, `Engine`, `init`, and the generated `dom`, `html`, `cssom`, `cssom_view`, `web_animations` modules |
| [src/layout.rs](src/layout.rs) | The `Layout` engine: connects `boxlayout` to the DOM's questions about geometry |
| [tests/geometry.rs](tests/geometry.rs) | The `Layout` engine: the shared geometry cases, changes, a document that outlives its window, and what is refused |
| [tests/animations.rs](tests/animations.rs) | The `Animations` engine: the clock, transitions, events and their order, geometry of an animated element, and what is refused |
| [tests/web_animations.rs](tests/web_animations.rs) | The Web Animations API: the shared animation cases, and every group of members |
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
