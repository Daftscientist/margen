<p align="center">
  <a href="https://github.com/Daftscientist/margen">
    <picture>
      <source media="(prefers-color-scheme: dark)" srcset="docs/assets/brand/github/margen-readme-dark.svg">
      <img alt="margen: HTML and CSS, without the browser" src="docs/assets/brand/github/margen-readme-light.svg" width="720">
    </picture>
  </a>
</p>

<p align="center">
  <b>HTML and CSS as a native software primitive. Any language. Any renderer. No browser required.</b>
</p>

<p align="center">
  WebKit's HTML and CSS engine, split into small crates you link: parsing, the DOM, style, layout and painting.<br>
  No JavaScript engine, no networking, no windows of its own. Your program owns those.
</p>

<p align="center">
  <a href="https://github.com/Daftscientist/margen/actions/workflows/checks.yml"><img alt="Checks on main" src="https://img.shields.io/github/actions/workflow/status/Daftscientist/margen/checks.yml?branch=main&label=checks&logo=github&labelColor=181B17"></a>
  <a href="#status"><img alt="Status: early development" src="https://img.shields.io/badge/status-early_development-B6DE39?labelColor=181B17"></a>
  <a href="LICENSE.md"><img alt="Licence: LGPL-2.1-or-later" src="https://img.shields.io/badge/license-LGPL--2.1--or--later-536F0A?labelColor=181B17"></a>
  <a href="https://github.com/Daftscientist/margen/commits/main"><img alt="Last commit on main" src="https://img.shields.io/github/last-commit/Daftscientist/margen/main?labelColor=181B17"></a>
  <br>
  <img alt="Language: Rust" src="https://img.shields.io/badge/language-Rust-353C2D?logo=rust&labelColor=181B17">
  <a href="NOTICE.md"><img alt="Based on WebKitGTK 2.54.3" src="https://img.shields.io/badge/based_on-WebKitGTK_2.54.3-536F0A?labelColor=181B17"></a>
  <img alt="Platform: Linux" src="https://img.shields.io/badge/platform-Linux-353C2D?logo=linux&logoColor=white&labelColor=181B17">
  <img alt="Compiler: clang 20" src="https://img.shields.io/badge/clang-20-353C2D?logo=llvm&logoColor=white&labelColor=181B17">
  <br>
  <!-- readme-stats:begin -->
  <img alt="24 crates" src="https://img.shields.io/badge/crates-24-536F0A?labelColor=181B17">
  <img alt="462 test functions in the crates" src="https://img.shields.io/badge/tests-462-536F0A?labelColor=181B17">
  <img alt="1,409,854 lines of code in the crates" src="https://img.shields.io/badge/lines_of_code-1%2C409%2C854-536F0A?labelColor=181B17">
  <img alt="counted on 2026-12-21" src="https://img.shields.io/badge/counted-2026--12--21-353C2D?labelColor=181B17">
  <!-- readme-stats:end -->
</p>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/crate-stack-dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="docs/assets/crate-stack-light.svg">
    <img alt="The Margen crates as a stack of layers, from the base crates at the bottom to live pages at the top, with the language bindings on the side" src="docs/assets/crate-stack-light.svg" width="880">
  </picture>
</p>

<p align="center">
  <sub>The crates, bottom to top; each uses only crates below it. The build helper <code>margen-build</code> and the cross-crate tests <code>engine-tests</code> are not drawn.<br>The counts in the badges are made by <a href="scripts/readme-stats.py"><code>scripts/readme-stats.py</code></a>.</sub>
</p>

> **Early development, not released.** 24 crates exist and pass their tests. The DOM works on its own, and the first parts of style, layout, animation and drawing work. Painting whole pages and live interaction are still planned, and the language bindings have so far run only against a test double. See [Status](#status).

## Contents

- [What Margen is](#what-margen-is)
- [Quick look](#quick-look)
- [What you can build with it](#what-you-can-build-with-it)
- [Status](#status)
- [Web APIs in any language](#web-apis-in-any-language)
- [The crates](#the-crates)
- [What is not included](#what-is-not-included)
- [Repository layout](#repository-layout)
- [Building](#building)
- [Contributing](#contributing)
- [License](#license)

## What Margen is

Margen is WebKit's WebCore with everything that isn't HTML and CSS taken out (no JavaScript engine, no networking, no media), then split into small crates you can use on their own or combine. You get exactly how a browser parses, styles, lays out and paints a page, without shipping a browser.

- **Native primitive.** Parsing, the DOM, style, layout and painting are libraries you link, not a browser you embed. Take only the pieces you need.
- **Any language.** The standard web APIs (DOM, CSSOM, events, selection, observers and so on), with the same names and behaviour as in JavaScript, through a C ABI that any language can call.
- **Any renderer.** Margen produces layout geometry and a backend-neutral display list. Draw them with the included Skia rasterizer, or with your own GPU, terminal or game renderer.
- **No browser required.** No JavaScript engine, no networking, no windows of its own. Your program owns those.

## Quick look

**What runs today.** Each crate has a small Rust API, which its tests use. This is the documentation example of `cssstyle`, which runs as one of its tests: parse a page, find an element with a selector, and read its computed style for an 800 by 600 viewport.

```rust
use domtree::Document;

let doc = Document::new("http://example.test/");
cssstyle::set_viewport(&doc, 800, 600);
let page = "<style>p { margin-left: 2em; width: 10vw } \
    @media (min-width: 700px) { p { color: green } }</style><p>hi</p>";
markdom::parse_html_document(&doc, page).unwrap();

let p = doc.node().query_selector("p").unwrap().unwrap();
assert_eq!(cssstyle::computed_value(&p, "display").unwrap(), "block");
assert_eq!(cssstyle::computed_value(&p, "margin-left").unwrap(), "32px");
assert_eq!(cssstyle::computed_value(&p, "width").unwrap(), "80px");
assert_eq!(cssstyle::computed_value(&p, "color").unwrap(), "rgb(0, 128, 0)");
```

```bash
cargo test -p cssstyle     # this example and the crate's other tests
cargo test -p boxlayout    # layout: box positions, sizes and text lines
cargo test -p pixpaint     # display lists drawn into pixels
```

These Rust APIs are deliberately small. They exist to test each crate, and they will change.

**The target API (does not run yet).** The API that programs are meant to use is the web platform's own, generated from WebIDL. In Rust it is designed to read like this (the design is in [docs/BINDINGS.md](docs/BINDINGS.md#20-rust)):

```rust
// Target API: not available yet.
let button = document.query_selector("button.primary")?.expect("a button");
button.class_list().add(&["busy"])?;

let listener = EventListener::new(|event: &Event| println!("{}", event.type_()));
button.add_event_listener("click", Some(&listener), None)?;

let rect = button.get_bounding_client_rect()?;
println!("{} x {}", rect.width(), rect.height());
```

The generator ([`margen-bindgen`](crates/margen-bindgen/README.md)) and packages for Python, Node, Go, C# and Swift ([`bindings/`](bindings/README.md)) exist, but so far they are tested against a small stand-in library, not against the engine. See [Web APIs in any language](#web-apis-in-any-language).

## What you can build with it

- **Native app UI in HTML and CSS, with your own language.** Something like Electron, but with no Chromium and no JavaScript: your app logic is in Rust, Go, Python or whatever you like, and drives the page through `document.querySelector(...)`, `element.addEventListener(...)`, `element.style.setProperty(...)`.
- **Server-side rendering.** HTML and CSS in; PNG, layout data or (later) PDF out. Rendering that matches a browser, without running a headless browser.
- **A layout engine for your own renderer.** Use just the parsing, style and layout crates and read back box positions and sizes; draw them yourself (games, terminals, GPU UIs).
- **Parsers and tooling.** Spec-correct HTML and CSS parsers, computed styles for linters and scrapers, an accessibility tree for audits.

Each of these uses only the crates it needs. They are what Margen is being built for; the [Status](#status) table says how far each part is.

## Status

The engine is being split into crates from the bottom up. 24 crates exist today and pass their tests; 4 more are planned. Most planned crates have a written plan in [`docs/plans/`](docs/plans/) and a "prep" change that cut their dependencies in the old code. The [roadmap](docs/ROADMAP.md) has the detail.

| Stage | Crates | State |
|---|---|---|
| Foundations | `margen-build`, `margen-wtf`, `gfxtypes`, `webdata`, `webnames`, `resload` | **Done.** Build and pass their tests on their own |
| Graphics and text | `margen-skia`, `textshape`, `imgcodec` | **Done.** Skia is built once; fonts are matched and text is shaped; images are decoded |
| | `paintlist` | **First part.** Display lists are recorded, dumped and replayed, with no rasterizer |
| | `pixpaint` | **First part.** Display lists are drawn into pixels by Skia on the CPU |
| Stage 1: the DOM on its own | `cssparse`, `htmlparse`, `domtree`, `markdom`, `svgdom` | **Done** (2026-12-17). Parse, query, change and serialize HTML with no style or layout code linked |
| Stage 2: computed styles | `cssstyle` | **First part.** Selector matching, the cascade and computed style, measured against a viewport you give |
| Stage 3: layout | `boxlayout` | **First part.** Block and inline layout, floats and line breaking, for documents without a render tree |
| | `rendertree` | **First part.** Only the contract between the render stages; the box tree itself is not in it yet |
| | `stylecompose` | Planned |
| Stage 4: pixels | `paintcompose` | Planned. Painting a page into a display list is the step still missing between layout and `pixpaint` |
| Stage 5: interactive | `animtimeline` | **First part.** CSS animations and transitions, stepped by the time your program gives, without a render tree |
| | `pagerun`, `axtree` | Planned |
| Snapshots | `docshot` | **First part.** The snapshot format and its codec, in Rust; capturing a live document comes later |
| Language bindings | `margen-abi`, `margen-bindgen`, [`bindings/`](bindings/README.md) | **Not connected yet.** The C ABI runtime, the generator and the five language packages pass their tests against a test double, not against the engine crates. The Go, C# and Swift packages have not been built yet |
| Tests across crates | `engine-tests` | **Done.** Checks ten of the crates together in one program |

Every crate runs its engine code on one engine thread, owned by `margen-wtf` and started on first use, so crates share one program. How Stage 1 was reached is in [docs/plans/stage1-link.md](docs/plans/stage1-link.md) and in each crate's README.

**Before the split.** Until the crates became the source (2026-12-16), the whole engine also built as one CMake build, which passed the reference tests (last fully verified 2026-11-25, commit `a4f3408a`). Now that the crates own their files, that build is history; the reference results it produced (`tests/golden/`) remain the target the crates must match.

## Web APIs in any language

On top of the crates, Margen will expose the standard web APIs through a C ABI, so you can call them from Rust, Python, Go, C#, Swift, Node or anything else that can call C.

The API surface is generated from WebKit's own WebIDL files, the same files that define these APIs for JavaScript in Safari. So `getBoundingClientRect`, `classList.add` or `new MutationObserver(callback)` have the same meaning, arguments and behaviour; only the spelling follows each language's conventions.

```
WebIDL (webkit/Source/WebCore/**/*.idl)
   │  generator
   ▼
C ABI (stable, handle-based)  ──►  Rust · Python · Go · C# · Swift · Node · …
```

The API in a binding comes from the crates you link, so a program that links only the DOM crates gets only the DOM API.

| API | What it gives you | Priority | Comes from |
|---|---|---|---|
| CSSOM | Reading and changing styles and stylesheets | Essential | `domtree`, `cssstyle` |
| CSSOM View | Layout measurements, coordinates, scrolling | Essential | `boxlayout`, `pagerun` |
| HTML DOM | Input values, buttons, forms, element-specific behaviour | Essential | `markdom` |
| UI Events | Keyboard, mouse and focus events | Essential | `pagerun` |
| Pointer Events | Mouse, touch and pen input | Essential | `pagerun` |
| Selection API | Text selection and carets | Essential | `pagerun` |
| Accessibility | The accessibility tree, for a host's platform bridge (AT-SPI, UI Automation, NSAccessibility) | Essential | `axtree` |
| Mutation Observer | Detecting document changes | Recommended | `domtree` |
| Resize Observer | Detecting element size changes | Recommended | `pagerun` |
| Intersection Observer | Detecting element visibility | Recommended | `pagerun` |
| Web Animations | Controlling animations from code | Recommended | `animtimeline` |
| Drag and Drop | Dragging elements and data | Recommended | `pagerun` |
| Canvas | Drawing from code | Optional | planned, on `paintlist` / `pixpaint` |

The IDL for all of these except Canvas is still in the tree. Canvas was removed when the engine was stripped down to HTML and CSS (see [architecture](docs/ARCHITECTURE.md#where-the-code-comes-from)) and comes back later.

## The crates

Every crate compiles its own slice of WebKit's C++ (how this works: [architecture](docs/ARCHITECTURE.md)) and depends on lower crates through Cargo, never by copying their code. Each piece of C++ belongs to exactly one crate. Nothing does network or file I/O: when a crate needs bytes (a stylesheet, an image, a font) it asks your code through a small callback interface.

The crates are listed bottom to top, in the same order as the [layer table](docs/ARCHITECTURE.md#layers). Each crate uses only crates listed before it. The four planned crates are marked; the others exist.

### Base

| Crate | What it is | Use it on its own for |
|---|---|---|
| `margen-build` | The build helper every crate's `build.rs` uses to compile its C++. Build time only. | Nothing; it is build tooling |
| `margen-wtf` | WebKit's standard library (strings, containers, smart pointers, threads) plus per-thread state, timers, logging, text encoders and the run loop your program drives. Shared by every crate, the way Rust's `std` is. | Nothing; it is the shared base |
| `gfxtypes` | Geometry, colours, colour spaces, transforms, path segments | Colour parsing and conversion, transform maths |
| `webdata` | URLs, MIME types, origins, HTTP values, text decoding, the numbers and dates of form controls | Web-correct URL parsing and charset decoding |
| `webnames` | Tables of HTML, SVG and XML element and attribute names | Shared by the parsers and the DOM |

### Resources

| Crate | Takes | Gives |
|---|---|---|
| `resload` | Resource requests and your fetch callback | Requests, responses, HTTP cache rules, form encodings and a memory cache of loaded resources, images included |

### Graphics and text (no HTML needed)

| Crate | Takes | Gives |
|---|---|---|
| `margen-skia` | Nothing; build-time | The Skia graphics library, built once for the crates that draw or measure text |
| `paintlist` | Drawing calls (shapes, paths, text runs, images) | A recorded display list |
| `textshape` | Text and a font description | Matched fonts, shaped glyphs, measurements (HarfBuzz, fontconfig, on `margen-skia`) |
| `imgcodec` | PNG, JPEG, GIF, WebP, BMP or ICO bytes | Image info and decoded pixels |
| `pixpaint` | A display list | Pixels (Skia, CPU) |

### Document

| Crate | Takes | Gives |
|---|---|---|
| `htmlparse` | HTML text | HTML tokens (spec tokenizer) |
| `cssparse` | CSS text | A parsed stylesheet; serialization back to CSS |
| `domtree` | API calls | The DOM: nodes, attributes, selectors, mutation, serialization, CSSOM objects (its Rust API is a small test surface so far) |
| `markdom` | HTML or XML text | A `domtree` document, built exactly as a browser builds it |
| `svgdom` | SVG markup | SVG elements with parsed attributes |

### Style, layout and paint

| Crate | Takes | Gives |
|---|---|---|
| `cssstyle` | A document, stylesheets, viewport and media settings | The computed style of every element |
| `animtimeline` | Computed styles and a time | Animated values (optional) |
| `rendertree` | DOM and computed styles | The tree of boxes to lay out |
| `boxlayout` | A box tree and a viewport size | Positions and sizes: block, inline, flex, grid, tables, text lines |
| `stylecompose` (planned) | A document | Style and the box tree kept up to date together as the document changes |
| `paintcompose` (planned) | A laid-out document | A `paintlist` display list of the page |

### Optional extras

| Crate | Takes | Gives |
|---|---|---|
| `axtree` (planned) | A laid-out document | The accessibility tree, ready for a platform bridge (AT-SPI, UI Automation, NSAccessibility) |
| `docshot` | A laid-out document | A snapshot of DOM, boxes, styles and text as JSON or FlatBuffers. Today the snapshot format and codec exist in pure Rust; producing a snapshot from a live document comes with the crates above it |
| `margen-abi` | Nothing; it is a runtime | The C ABI conventions every generated binding shares: handles, strings, errors, callbacks, threads |
| `margen-bindgen` | WebIDL files | C headers, C++ glue and Rust wrappers for the web APIs. A tool you run; no crate links it |
| `pagerun` (planned) | A laid-out document, a viewport and your input events | A live page: events, focus, selection, editing, forms, scrolling, drag and drop, observers. No windows: it runs the same in a native window, embedded in another app, on a remote surface or headless |

These tables describe what each crate is for. Several existing crates do only the first part of it so far; the [Status](#status) table says which.

### Combining them

| Goal | Crates |
|---|---|
| Parse HTML into a DOM | `markdom` (pulls in `domtree`, `htmlparse`, `cssparse`) |
| Parse CSS | `cssparse` |
| Computed styles, no layout | `markdom` + `cssstyle` |
| Box geometry for your own renderer | + `rendertree`, `boxlayout`, `stylecompose` |
| HTML to PNG | + `paintcompose`, `pixpaint` |
| An interactive UI driven from your language | + `pagerun`, `axtree`, and the bindings |
| 2D drawing library | `paintlist` + `pixpaint` (+ `textshape`) |

`examples/` (planned) will show each of these.

## What is not included

- **No JavaScript engine.** Your program is the script; it uses the same APIs through the bindings.
- **No networking.** You supply bytes when a crate asks for them.
- **No windowing or platform code in the crates.** Your program (or a separate adapter) owns the window, event loop, clipboard and platform accessibility, and drives the crates. See [hosts](docs/ARCHITECTURE.md#hosts-windows-and-platforms-stay-outside).
- No video, audio, WebGL, WebRTC, service workers or storage APIs.

## Repository layout

| Path | What |
|---|---|
| [`crates/`](crates/) | The crates. Each C++ crate has `native/`, the C++ it owns; each file exists in one crate only, and is edited there. Nothing is regenerated |
| [`bindings/`](bindings/README.md) | The language packages over the C ABI (Python, Node, Go, C#, Swift), their templates, and the test double they are tested against |
| [`webkit/`](webkit/) | The WebKit code no crate has claimed yet; it shrinks as crates take their files. Tag `webkitgtk-2.54.3-pristine` is the untouched import |
| [`scripts/`](scripts/) | Build and check tooling: `margen-build` (remote builds), `margen-vendor` (syntax checks), `check-one-owner.py`, and the old CMake-build tools ([guide](scripts/README.md)) |
| [`tests/`](tests/) | Reference tests, golden lists, samples, fuzzing ([guide](tests/README.md)) |
| [`docs/`](docs/) | [Architecture](docs/ARCHITECTURE.md), [roadmap](docs/ROADMAP.md), plans and decisions; [index](docs/README.md) |

## Building

Each crate builds and tests on its own:

```bash
cargo test -p cssparse
```

You need Linux, clang 20 and a few system libraries. See [CONTRIBUTING.md](CONTRIBUTING.md) for setup, remote builds, and how to change engine code.

## Contributing

Margen is young and help is welcome: bug reports, questions, and changes large or small.

- [CONTRIBUTING.md](CONTRIBUTING.md): setup, building, testing, and how changes are reviewed.
- [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md): how we treat each other.
- [SUPPORT.md](SUPPORT.md): where to ask a question or report a bug.
- [SECURITY.md](SECURITY.md): how to report a vulnerability in private.

## License

LGPL-2.1-or-later for Margen's own code; WebKit-derived files keep their own licences. See [LICENSE.md](LICENSE.md), [NOTICE.md](NOTICE.md) and [docs/LICENSING.md](docs/LICENSING.md). WebKit is a trademark of Apple Inc.; Margen is not affiliated with or endorsed by Apple or the WebKit project.
