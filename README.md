# Margen

**HTML and CSS as a native software primitive. Any language. Any renderer. No browser required.**

- **Native primitive.** Parsing, the DOM, style, layout and painting are libraries you link, not a browser you embed. Take only the pieces you need.
- **Any language.** The standard web APIs, with the same names and behaviour as in JavaScript, through a C ABI that any language can call.
- **Any renderer.** Margen produces layout geometry and a backend-neutral display list. Draw them with the included Skia rasterizer, or with your own GPU, terminal or game renderer.
- **No browser required.** No JavaScript engine, no networking, no windows of its own. Your program owns those.

Margen is WebKit's WebCore with everything that isn't HTML and CSS taken out (no JavaScript engine, no networking, no media), then split into small crates you can use on their own or combine. You get exactly how a browser parses, styles, lays out and paints a page, without shipping a browser.

On top of the crates, Margen will expose the **standard web APIs** (DOM, CSSOM, events, selection, observers and so on) with the same names and behaviour they have in JavaScript, generated as a C ABI, so you can call them from Rust, Python, Go, C#, Swift, Node or anything else that can call C.

> **Status: early, not released.** The engine is being split into the crates below, from the bottom up. 24 crates exist and pass their tests, the DOM crates included (Stage 1: parse, query, change and serialize HTML with no style or layout code), with the first parts of style (Stage 2: computed styles), layout (Stage 3: box positions and sizes, for documents without a render tree), animation (CSS animations and transitions, stepped by the time the program gives), the drawing vocabulary (display lists recorded, dumped and replayed) and its Skia rasteriser (display lists drawn into pixels on the CPU); painting pages into display lists and everything above it is still planned. The binding generator and the language packages in [`bindings/`](bindings/README.md) exist, but they have only run against a test double, not against the engine crates. See [Status](#status).

---

## What you can build with it

- **Native app UI in HTML and CSS, with your own language.** Something like Electron, but with no Chromium and no JavaScript: your app logic is in Rust, Go, Python or whatever you like, and drives the page through `document.querySelector(...)`, `element.addEventListener(...)`, `element.style.setProperty(...)`.
- **Server-side rendering.** HTML and CSS in; PNG, layout data or (later) PDF out. Rendering that matches a browser, without running a headless browser.
- **A layout engine for your own renderer.** Use just the parsing, style and layout crates and read back box positions and sizes; draw them yourself (games, terminals, GPU UIs).
- **Parsers and tooling.** Spec-correct HTML and CSS parsers, computed styles for linters and scrapers, an accessibility tree for audits.

Each of these uses only the crates it needs.

---

## Web APIs in any language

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

The IDL for all of these except Canvas is still in the tree. Canvas was removed in the strip (see [architecture](docs/ARCHITECTURE.md#where-the-code-comes-from)) and comes back later.

---

## The crates

Crates in these tables that are not in the [Status](#status) list of existing crates are planned. Every crate compiles its own slice of WebKit's C++ (how this works: [architecture](docs/ARCHITECTURE.md)) and depends on lower crates through Cargo, never by copying their code. Each piece of C++ belongs to exactly one crate. Nothing does network or file I/O: when a crate needs bytes (a stylesheet, an image, a font) it asks your code through a small callback interface.

Listed bottom to top, in the same order as the [layer table](docs/ARCHITECTURE.md#layers). Each crate uses only crates listed before it.

### Base

| Crate | What it is | Use it on its own for |
|---|---|---|
| `margen-build` | The build helper every crate's `build.rs` uses to compile its C++. Build time only. | Nothing; it is build tooling |
| `margen-wtf` | WebKit's standard library (strings, containers, smart pointers, threads) plus per-thread state, timers, text encoders and the run loop your program drives. Shared by every crate, the way Rust's `std` is. | Nothing; it is the shared base |
| `gfxtypes` | Geometry, colours, colour spaces, transforms | Colour parsing and conversion, transform maths |
| `webdata` | URLs, MIME types, origins, text decoding | Web-correct URL parsing and charset decoding |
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
| `stylecompose` | A document | Style and the box tree kept up to date together as the document changes |
| `paintcompose` | A laid-out document | A `paintlist` display list of the page |

### Optional extras

| Crate | Takes | Gives |
|---|---|---|
| `axtree` | A laid-out document | The accessibility tree, ready for a platform bridge (AT-SPI, UI Automation, NSAccessibility) |
| `docshot` | A laid-out document | A snapshot of DOM, boxes, styles and text as JSON or FlatBuffers. Today the snapshot format and codec exist in pure Rust; producing a snapshot from a live document comes with the crates above it |
| `margen-abi` | Nothing; it is a runtime | The C ABI conventions every generated binding shares: handles, strings, errors, callbacks, threads |
| `margen-bindgen` | WebIDL files | C headers, C++ glue and Rust wrappers for the web APIs. A tool you run; no crate links it |
| `pagerun` | A laid-out document, a viewport and your input events | A live page: events, focus, selection, editing, forms, scrolling, drag and drop, observers. No windows: it runs the same in a native window, embedded in another app, on a remote surface or headless |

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

---

## What is not included

- **No JavaScript engine.** Your program is the script; it uses the same APIs through the bindings.
- **No networking.** You supply bytes when a crate asks for them.
- **No windowing or platform code in the crates.** Your program (or a separate adapter) owns the window, event loop, clipboard and platform accessibility, and drives the crates. See [hosts](docs/ARCHITECTURE.md#hosts-windows-and-platforms-stay-outside).
- No video, audio, WebGL, WebRTC, service workers or storage APIs.

---

## Status

24 crates exist today. The rest of the list above is planned; most planned crates have a written plan in [`docs/plans/`](docs/plans/) and a "prep" change that cut their dependencies in the old code.

| State | Crates |
|---|---|
| Build and pass their tests on their own | `margen-wtf`, `webnames`, `webdata`, `gfxtypes`, `resload`, `textshape`, `imgcodec`, `margen-skia`, `cssparse`, `htmlparse`, `domtree`, `markdom`, `svgdom`, `cssstyle` (first part), `rendertree` (the render-stage contract only: v0), `boxlayout` (first part: layout without a render tree), `animtimeline` (first part: animations and transitions on host time, without a render tree), `paintlist` (first part: display lists recorded and replayed, with no rasteriser), `pixpaint` (first part: display lists drawn into pixels with Skia), `docshot`, `margen-abi`, `margen-bindgen`, `margen-build`, `engine-tests` |
| Planned | `stylecompose`, `paintcompose`, `axtree`, `pagerun` |

What the crates are, in the order of the tables above:

- **Base and values:** `margen-build` (build helper), `margen-wtf` (WTF, PAL, per-thread state, timers, logging, text codecs, SHA-2, and the run loop the host drives), `webnames` (name tables), `webdata` (URLs, origins, MIME types, HTTP values, text decoding, form-control numbers and dates), `gfxtypes` (geometry, colour, transforms, path segments).
- **Resources:** `resload` (requests, responses, HTTP cache rules, form data, the memory cache; images are cached here, drawn above).
- **Graphics and text:** `margen-skia` (Skia, built once), `textshape` (fonts, matching, shaping), `imgcodec` (image decoding), `paintlist` (the drawing calls and the display list that records and replays them), `pixpaint` (the Skia rasteriser that draws them into pixels).
- **Parsing and document:** `cssparse` (it uses `resload` and `textshape`), `htmlparse`, `domtree`, `markdom`, `svgdom`.
- **Style:** `cssstyle` (selector matching, the cascade and computed style, measured against a viewport you give).
- **Render:** `rendertree` so far has only the contract between the render stages; `boxlayout` (block and inline layout, floats and line breaking) so far lays out documents that have no render tree, from the DOM and computed style.
- **Extras and tooling:** `docshot` (snapshot format and codec in Rust), `margen-abi` (the C ABI runtime that generated bindings share), `margen-bindgen` (generates C headers, C++ glue and Rust wrappers from WebIDL).

### Stage 1: the DOM on its own

Done on 2026-12-17: `domtree`, `markdom` and `svgdom` link and pass their tests, with no style, layout or painting code linked. Every crate runs its native calls on one engine thread, owned by `margen-wtf` and started on first use, so crates share one program (`engine-tests` checks ten of them together). Details are in [docs/plans/stage1-link.md](docs/plans/stage1-link.md), each crate's README and the [roadmap](docs/ROADMAP.md).

### Before the split

Until the source flip (2026-12-16) the whole engine also built as one CMake build, which passed the reference tests (last fully verified 2026-11-25, commit `a4f3408a`). Now that the crates own their files, that build is history; the reference results it produced (`tests/golden/`) remain the target the crates must match.

---

## Repository layout

| Path | What |
|---|---|
| `crates/` | The crates. Each C++ crate has `native/`, the C++ it owns; each file exists in one crate only, and is edited there. Nothing is regenerated |
| `webkit/` | The WebKit code no crate has claimed yet; it shrinks as crates take their files. Tag `webkitgtk-2.54.3-pristine` is the untouched import |
| `scripts/` | Build and check tooling: `margen-build` (remote builds), `margen-vendor` (syntax checks), `check-one-owner.py`, and the old CMake-build tools ([guide](scripts/README.md)) |
| `tests/` | Reference tests, golden images, samples, fuzzing |
| `docs/` | [Architecture](docs/ARCHITECTURE.md), [roadmap](docs/ROADMAP.md), plans and decisions; [index](docs/README.md) |

## Building

Each crate builds and tests on its own:

```bash
cargo test -p cssparse
```

You need clang 20 and a few system libraries. See [CONTRIBUTING.md](CONTRIBUTING.md) for setup, remote builds, and how to change engine code.

## License

LGPL-2.1-or-later for Margen's own code; WebKit-derived files keep their own licences. See [LICENSE.md](LICENSE.md), [NOTICE.md](NOTICE.md) and [docs/LICENSING.md](docs/LICENSING.md). WebKit is a trademark of Apple Inc.; Margen is not affiliated with or endorsed by Apple or the WebKit project.
