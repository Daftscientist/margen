<p align="center">
  <a href="https://github.com/Daftscientist/margen">
    <picture>
      <source media="(prefers-color-scheme: dark)" srcset="docs/assets/brand/logos/margen-lockup-dark.svg">
      <img alt="margen" src="docs/assets/brand/logos/margen-lockup-light.svg" width="460">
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
  <a href="https://daftscientist.github.io/margen/"><img alt="API documentation" src="https://img.shields.io/github/actions/workflow/status/Daftscientist/margen/docs.yml?branch=main&label=docs&logo=github&labelColor=181B17"></a>
  <a href="#status"><img alt="Status: early development" src="https://img.shields.io/badge/status-early_development-B6DE39?labelColor=181B17"></a>
  <a href="LICENSE.md"><img alt="Licence: per file, MIT OR Apache-2.0 for Margen's own code" src="https://img.shields.io/badge/license-per_file%3B_MIT_OR_Apache--2.0_for_our_own_code-536F0A?labelColor=181B17"></a>
  <a href="https://github.com/Daftscientist/margen/commits/main"><img alt="Last commit on main" src="https://img.shields.io/github/last-commit/Daftscientist/margen/main?labelColor=181B17"></a>
  <br>
  <img alt="Language: Rust" src="https://img.shields.io/badge/language-Rust-353C2D?logo=rust&labelColor=181B17">
  <a href="NOTICE.md"><img alt="Based on WebKitGTK 2.54.3" src="https://img.shields.io/badge/based_on-WebKitGTK_2.54.3-536F0A?labelColor=181B17"></a>
  <img alt="Platform: Linux" src="https://img.shields.io/badge/platform-Linux-353C2D?logo=linux&logoColor=white&labelColor=181B17">
  <img alt="Compiler: clang 20" src="https://img.shields.io/badge/clang-20-353C2D?logo=llvm&logoColor=white&labelColor=181B17">
  <br>
  <!-- readme-stats:begin -->
  <img alt="37 crates" src="https://img.shields.io/badge/crates-37-536F0A?labelColor=181B17">
  <img alt="830 test functions in the crates" src="https://img.shields.io/badge/tests-830-536F0A?labelColor=181B17">
  <img alt="1,123,682 lines of code in the crates" src="https://img.shields.io/badge/lines_of_code-1%2C123%2C682-536F0A?labelColor=181B17">
  <img alt="counted on 2026-12-22" src="https://img.shields.io/badge/counted-2026--12--22-353C2D?labelColor=181B17">
  <!-- readme-stats:end -->
  <br>
  <!-- wpt-badge:begin -->
  <a href="#web-platform-tests-results"><img alt="WPT conformance 91.0%: 17,567 of 19,302 enrolled tests pass" src="https://img.shields.io/badge/WPT%20conformance-91.0%25-536F0A?labelColor=181B17"></a>
  <a href="#web-platform-tests-results"><img alt="WPT coverage 18.0%: 7,398 of 41,030 applicable test files are enrolled" src="https://img.shields.io/badge/WPT%20coverage-18.0%25-536F0A?labelColor=181B17"></a>
  <!-- wpt-badge:end -->
</p>

<p align="center">
  <picture>
    <source media="(max-width: 520px) and (prefers-color-scheme: dark)" srcset="docs/assets/pipeline-narrow-dark.svg">
    <source media="(max-width: 520px)" srcset="docs/assets/pipeline-narrow-light.svg">
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/pipeline-dark.svg">
    <img alt="The Margen pipeline in four steps: document, style, layout and paint. Stop at any step for a DOM, computed styles, boxes and lines, or pixels" src="docs/assets/pipeline-light.svg" width="680">
  </picture>
</p>

<p align="center">
  <sub><a href="crates/htmlparse/README.md">htmlparse</a> · <a href="crates/markdom/README.md">markdom</a> · <a href="crates/domtree/README.md">domtree</a> · <a href="crates/svgdom/README.md">svgdom</a> · <a href="crates/cssparse/README.md">cssparse</a> · <a href="crates/cssstyle/README.md">cssstyle</a> · <a href="crates/animtimeline/README.md">animtimeline</a> · <a href="crates/stylecompose/README.md">stylecompose</a> · <a href="crates/rendertree/README.md">rendertree</a> · <a href="crates/boxlayout/README.md">boxlayout</a> · <a href="crates/boxpaint/README.md">boxpaint</a> · <a href="crates/paintlist/README.md">paintlist</a> · <a href="crates/pixpaint/README.md">pixpaint</a> · <a href="crates/docshot/README.md">docshot</a></sub>
</p>

> **Early development, not released.** 35 crates exist, 2 of them platform hosts. The DOM works on its own, the first parts of style, layout, animation and drawing work, and simple pages already go all the way from HTML to a PNG ([example](examples/html-to-png/README.md)). The web's own API (the DOM, the HTML elements and computed styles, through a `Window`) runs on the engine from Rust, C, C++, Python and Bun. Geometry and pictures from that `Window`, painting every kind of page and live interaction are still planned. Packages with the engine prebuilt for those five languages are written and rehearsed, but nothing is published yet ([installing](docs/INSTALL.md)). See [Status](#status).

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

**What runs today.** You create the one object a browser gives a page, a `Window`, with the HTML, the settings of a browser window and the engines you want; from then on it is the web's own API, generated from WebKit's WebIDL. This is the documentation example of the [`margen`](crates/margen/README.md) crate, which runs as one of its tests:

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

The same calls work from C, C++, Python and Bun through `libmargen`, the shared library the `margen` crate builds; all five run one conformance suite against it. Python and Bun have only the part of the API that suite uses so far, and the `Layout` engine (`getBoundingClientRect()`, the box tree, pictures) is not on the `Window` yet. See [Web APIs in any language](#web-apis-in-any-language).

Each crate also has a small Rust API of its own, which its tests use and which will change:

```bash
cargo test -p margen       # the Window, its exports and the conformance suite in Rust
cargo test -p cssstyle     # computed styles, style sheets, media queries
cargo test -p boxlayout    # layout: box positions, sizes and text lines
cargo test -p pixpaint     # display lists drawn into pixels
cargo run -p html-to-png -- page.html page.png    # all of them in a row: a page to a picture
```

## What you can build with it

- **Native app UI in HTML and CSS, with your own language.** Something like Electron, but with no Chromium and no JavaScript: your app logic is in Rust, C++, Python or JavaScript on Bun, and drives the page through `document.querySelector(...)`, `element.addEventListener(...)`, `element.style.setProperty(...)`.
- **Server-side rendering.** HTML and CSS in; PNG, layout data or (later) PDF out. Rendering that matches a browser, without running a headless browser.
- **A layout engine for your own renderer.** Use just the parsing, style and layout crates and read back box positions and sizes; draw them yourself (games, terminals, GPU UIs).
- **Parsers and tooling.** Spec-correct HTML and CSS parsers, computed styles for linters and scrapers, an accessibility tree for audits.

Each of these uses only the crates it needs. They are what Margen is being built for; the [Status](#status) table says how far each part is.

## Status

35 crates exist today: 14 you use (13 steps of the pipeline, and `margen`), `stylecompose`, which owns its code but has no API until it builds on its own, and 20 more that are support crates, internal plumbing and tools, and the 2 platform hosts in [`crates/hosts/`](crates/hosts/README.md). 3 more crates are planned. Most planned crates have a written plan in [`docs/plans/`](docs/plans/) and a "prep" change that cut their dependencies in the old code. The [roadmap](docs/ROADMAP.md) has the detail.

| Crates | State |
|---|---|
| **1. Document**<br>`htmlparse`, `markdom`, `domtree`, `svgdom` | **Done** (2026-12-17). Parse, query, change and serialize HTML with no style or layout code linked. SVG elements and their attributes, no SVG drawing yet |
| **2. Style**<br>`cssparse` | **Done.** Style sheets, rules, selectors and values |
| `cssstyle` | **First part.** Selector matching, the cascade and computed style, measured against the screen you give (viewport, zoom, pixel ratio, dark or print) and kept up to date with CSSOM edits |
| `animtimeline` | **First part.** CSS animations and transitions, and animations your program makes (`animate()`), stepped by the time your program gives |
| `stylecompose` | **In the whole engine** (2026-12-22). WebKit's own restyling: after a change to the document or a style sheet, only what changed is restyled and its boxes rebuilt, so the next read of geometry is up to date. The crate owns this code and tests its boundary; the code is built and tested with the whole engine by the engine job. It cannot be built on its own until `rendertree` builds the box tree on its own, so a program made from the crates stays correct after a change but redoes the work |
| **3. Layout**<br>`boxlayout` | **Part 1 done, part 2 partly done.** On its own, without a render tree: block and inline layout, floats, line breaking, absolute and fixed positioning, tables, canvases, iframes and sized images, and the numbers behind `getBoundingClientRect`, `offset*`, `client*` and `scroll*` (the `Window` does not ask the crate for them yet). In the whole engine, WebKit lays out flex, grid, tables, columns, positioned and replaced elements, and the engine job measures those WPT areas. Flex, grid and columns on their own are not built yet |
| `rendertree` | **In the whole engine** (2026-12-22). The tree of boxes built from the DOM and computed style, with WebKit's own renderers, tree builder and render tree dump: on 93 LayoutTests pages the tree equals the one WebKitGTK builds, and editing the page rebuilds it without running layout. The crate owns this code and tests its boundary; the engine job builds and tests the tree. Its own build compiles the contract between the render stages only, so it has no API for the tree yet |
| **4. Paint**<br>`boxpaint` | **First part** (2026-12-21). New code in safe Rust: the boxes `boxlayout` lays out become drawing commands in CSS painting order (backgrounds, borders, text, floats, `z-index`, clipping). With it, simple pages render from an HTML string to a PNG: the [html-to-png example](examples/html-to-png/README.md) |
| `paintlist` | **First part.** Display lists are recorded, dumped and replayed |
| `pixpaint` | **First part.** Display lists are drawn into pixels by Skia on the CPU |
| `paintcompose` | Planned. WebKit's own painters, for all that `boxpaint` does not paint yet (images, gradients, rounded corners, shadows, transforms, form controls, scrollbars) |
| **Extras**<br>`docshot` | **First part.** The snapshot format and its codec; capturing a live document comes later |
| `pagerun`, `axtree` | Planned |
| **Language bindings**<br>[`margen`](crates/margen/README.md), [`bindings/`](bindings/README.md) | **First part** (2026-12-22). The web API (the DOM, the HTML elements and the CSS object model) runs on the engine: Rust, C, C++ (header-only, over C), Python and Bun run one 34-case conformance suite against `libmargen`, the library the `margen` crate builds; a few cases cannot exist in some languages, and each skip says why. Rust, C and C++ have the whole generated API (some 1,800 functions); Python and Bun the part the suite uses. Nothing is fetched and no script runs. Not yet: the `Layout` engine and the output functions, bundled fonts, calls from other threads, Windows and macOS ([what is left](docs/STUBS.md#bindings-on-the-real-engine-2026-12-22)). Node, Go, C# and Swift are tested against a stand-in library only |
| **Distribution**<br>[`docs/DISTRIBUTION.md`](docs/DISTRIBUTION.md), [`docs/INSTALL.md`](docs/INSTALL.md), [`distribution/`](distribution/) | **Written and rehearsed; nothing published yet** (2026-12-22). One prebuilt `libmargen` is packed for each supported language: the C and C++ SDK archive (headers, CMake and pkg-config), a Python wheel (`pip install margen-engine`), npm packages for Bun, and Rust crates with no C++ that download the library, check its SHA-256 and build the engine from source when there is none for the machine. A release workflow builds it all on Depot, installs each package in a clean image and runs the conformance suite through it. Not yet: a published release (the registry accounts do not exist), a Python and Bun fix to a dictionary layout that the rehearsal found ([what is left](docs/STUBS.md#distribution-2026-12-22)), and any platform but Linux on x86-64. Node, Go, C# and Swift have no packages |
| **API documentation**<br>[`docs/reference/`](docs/reference/README.md), [`docs/site/`](docs/site/README.md), [`margen-docgen`](crates/internal/margen-docgen/README.md) | **First part.** A reference page for each of the 194 interfaces in Rust, C, C++, Python and Bun: signatures generated from the WebIDL, whether each member works (1,420 of 2,030 members are in the C ABI, and the others say why not) and a link to the specification. 25 interfaces, among them `Window`, `Document`, `Element` and `Event`, are described in full in our own words, and a coverage page counts how many members are described (389 of 1,450); the others have signatures only. Guides for each language and a C memory guide. Every example is compiled (C, C++) or parsed (Rust, Python, Bun) in CI, but not run yet. The site has search, light and dark themes and `llms.txt` copies for agents; the [docs workflow](.github/workflows/docs.yml) publishes it to GitHub Pages from `main` |
| **Security checks**<br>[`fuzz/`](fuzz/README.md), [`SECURITY.md`](SECURITY.md) | **Working.** Seven fuzz targets (HTML and XML parsing, CSS parsing, selector matching, style computation) and sanitizer runs of the crates' tests run on Depot; they found two memory-safety bugs in the crates' glue code, both fixed ([what they found](docs/FUZZING.md)). Layout, painting, images, fonts and the bindings are not fuzzed yet. A tool maps WebKit's security fixes to the crates' files |
| **Platforms**<br>[`margen-platform`](crates/internal/margen-platform/README.md), [`crates/hosts/`](crates/hosts/README.md) | **Parts 1 and 2 done.** What the engine takes from the operating system (clocks, random bytes, memory pages, stack bounds, and optionally threads, locks and fonts) comes through one `no_std` interface that a host implements: `margen-host-std` for Linux, macOS and Windows, `margen-host-test` with no operating system. Every crate's own Rust is `no_std`, and turning off default features builds the whole chain without the default host. Files, time zones, ICU, memory queries, logging and font discovery still use the operating system, listed per file, and a check fails on any new use ([how](docs/ARCHITECTURE.md#the-platform-what-the-engine-takes-from-outside)). The C++ is built and tested on Linux only |
| **Licensing**<br>[`LICENSE.md`](LICENSE.md), [`docs/LICENSING.md`](docs/LICENSING.md) | **In review** (2026-12-22): awaiting the owner's legal review. Every file has a recorded licence (the REUSE standard, checked on every push): `MIT OR Apache-2.0` for what Margen's contributors wrote, WebKit's and third parties' files keep theirs, and each crate's `license` is the exact expression of its files. [`docs/licences.tsv`](docs/licences.tsv) says which WebKit files are BSD and which are LGPL, and the guide says what the LGPL asks of a program that uses the crates. Not yet reviewed by a lawyer; the modification notices in changed LGPL files are not written yet |
| **Support and internal**<br>[`support/`](crates/support/README.md), [`internal/`](crates/internal/README.md) | **Done.** Fonts and text, image decoding, resource loading, WebKit's base library, Skia and the build and binding tools build and pass their tests; `engine-tests` checks twelve crates together. `webleaf`, Rust libraries measured against WebKit's, is not used by the engine yet |
| **Release size**<br>[Measurements and budgets](docs/SIZE.md) | The Size workflow measures library archives and the stripped HTML-to-PNG and integrated engine programs on Depot. The engine uses system ICU |

**Checks that run on Depot.** The engine job, the bindings' run on the engine, the fuzzers and sanitizers, and the size report build C++ on [Depot](https://depot.dev). Their GitHub workflows need the repository's `DEPOT_TOKEN` secret (the `DEPOT_PROJECT` and `DEPOT_ORG` variables are set), which is not set yet: the engine and size workflows and the bindings workflow's engine job fail for lack of it, and the fuzz and sanitizer jobs skip themselves. Until then these checks run by hand with the scripts in [`scripts/`](scripts/README.md) (`margen-build`, `margen-bindings`, `margen-engine`, `margen-fuzz`, `margen-sanitize`).

Every crate runs its engine code on one engine thread, started on first use, so crates share one program. How Stage 1 was reached is in [docs/plans/stage1-link.md](docs/plans/stage1-link.md) and in each crate's README.

**The whole engine, tested.** The crates' code, put back together as one CMake build of the whole engine, is built, linked and tested by the [engine workflow](.github/workflows/engine.yml): the plumbing programs that check how the crates' parts are wired, the feature tests, the web-platform-tests subset below and 1,385 of WebKit's own reference tests, of which 1,158 pass ([docs/TESTING.md](docs/TESTING.md)). A test that passed and stops passing fails the run. The workflow is set up to run on every pull request; see the note on Depot above, since no run has finished on GitHub yet, and the figures here are from a measurement on 2026-12-22. Before the crates became the source (2026-12-16) the same build passed the reference tests in `tests/golden/` (last fully verified 2026-11-25, commit `a4f3408a`); those results remain the target the crates must match.

### Web-platform-tests results

A curated subset of [web-platform-tests](https://web-platform-tests.org/), run against the whole engine. Margen has no JavaScript engine, so the script-based tests are read without running them and checked through the engine's own DOM and CSSOM; how, and what each area contains, is in [tests/wpt/README.md](tests/wpt/README.md).

<!-- wpt-results:begin -->
**Conformance** is the share of the enrolled tests that pass. **Coverage** is the share of the applicable test files that are enrolled: the applicable files are those of web-platform-tests in the directories Margen implements or will implement ([tests/wpt/scope.tsv](tests/wpt/scope.tsv)), and a file is enrolled when any of its tests is in the subset. Both are defined in [docs/TESTING.md](docs/TESTING.md#web-platform-tests-conformance-and-coverage).

| Area | Tests passing | Tests enrolled | Conformance | Files enrolled | Files applicable | Coverage |
|---|---:|---:|---:|---:|---:|---:|
| HTML parsing and serialization | 1,926 | 1,941 | 99.2% | 1 | 554 | 0.2% |
| DOM | 963 | 963 | 100.0% | 1 | 1,257 | 0.1% |
| HTML elements and rendering | 0 | 0 | n/a | 0 | 2,666 | 0.0% |
| CSS selectors | 448 | 491 | 91.2% | 247 | 1,127 | 21.9% |
| CSS cascade, values and syntax | 401 | 417 | 96.2% | 409 | 1,860 | 22.0% |
| CSS block and inline layout | 5,104 | 5,526 | 92.4% | 3,242 | 11,569 | 28.0% |
| CSS flexbox, grid, tables and columns | 3,471 | 4,297 | 80.8% | 3,128 | 7,149 | 43.8% |
| CSS text and fonts | 1,313 | 1,586 | 82.8% | 178 | 4,525 | 3.9% |
| CSS painting and effects | 1,323 | 1,371 | 96.5% | 96 | 5,818 | 1.7% |
| Animations and transitions | 2,618 | 2,710 | 96.6% | 96 | 1,751 | 5.5% |
| CSSOM and CSSOM View | 0 | 0 | n/a | 0 | 968 | 0.0% |
| SVG | 0 | 0 | n/a | 0 | 883 | 0.0% |
| Events, selection and observers | 0 | 0 | n/a | 0 | 835 | 0.0% |
| Images | 0 | 0 | n/a | 0 | 68 | 0.0% |
| **All** | **17,567** | **19,302** | **91.0%** | **7,398** | **41,030** | **18.0%** |

Measured on 2026-12-22 at commit [`ca509a15`](https://github.com/Daftscientist/margen/commit/ca509a152231f9663ec2f8eebdc9cc0f65c6c3fe), against web-platform-tests `4f52a077`, by the [engine workflow](.github/workflows/engine.yml), which updates this table on every merge to `main`. What each area contains and how the tests run without a JavaScript engine: [docs/TESTING.md](docs/TESTING.md).
<!-- wpt-results:end -->

## Web APIs in any language

On top of the crates, Margen exposes the standard web APIs through a C ABI, so you can call them from Rust, C, C++, Python and JavaScript on Bun (the supported languages), or from anything else that can call C. The DOM, the HTML elements and the CSS object model run on the engine today, through the [`margen`](crates/margen/README.md) crate's `Window` and its shared library, `libmargen`; the other groups below wait for the crates that own their code.

The API surface is generated from WebKit's own WebIDL files, the same files that define these APIs for JavaScript in Safari. So `getBoundingClientRect`, `classList.add` or `new MutationObserver(callback)` have the same meaning, arguments and behaviour; only the spelling follows each language's conventions.

```
WebIDL (webkit/Source/WebCore/**/*.idl)
   │  generator
   ▼
C ABI (stable, handle-based)  ──►  Rust · C++ · Python · Bun · …
```

**Documentation.** The [API documentation](https://daftscientist.github.io/margen/) has a page for every interface in each supported language, with that language's signatures, and says on every member whether it works today. The `Window` and its `Style` engine work; the `Layout` engine and the output functions are designed and documented but not implemented yet, and their pages say so. Its sources are [`docs/reference/`](docs/reference/README.md) (descriptions, written once), [`docs/site/`](docs/site/README.md) (guides and theme) and the WebIDL, turned into pages by [`margen-docgen`](crates/internal/margen-docgen/README.md), which also writes the comments editors show (rustdoc, Python docstrings, TypeScript JSDoc, Doxygen) for the bindings to use.

The API in a binding comes from the crates you link, so a program that links only the DOM crates gets only the DOM API. The table is in order of priority: the first seven are essential, the next five recommended, and Canvas optional.

| API | What it gives you | Comes from |
|---|---|---|
| CSSOM | Reading and changing styles and stylesheets | `domtree`, `cssstyle` |
| CSSOM View | Layout sizes, positions and scrolling | `boxlayout`, `pagerun` |
| HTML DOM | Input values, buttons, forms and element behaviour | `markdom` |
| UI Events | Keyboard, mouse and focus events | `pagerun` |
| Pointer Events | Mouse, touch and pen input | `pagerun` |
| Selection API | Text selection and carets | `pagerun` |
| Accessibility | The tree that screen readers and other assistive tools read, for a host to pass on to its platform | `axtree` |
| Mutation Observer | Detecting document changes | `domtree` |
| Resize Observer | Detecting element size changes | `pagerun` |
| Intersection Observer | Detecting element visibility | `pagerun` |
| Web Animations | Controlling animations from code | `animtimeline` |
| Drag and Drop | Dragging elements and data | `pagerun` |
| Canvas | Drawing from code | planned, on `paintlist` / `pixpaint` |

The IDL for all of these except Canvas is still in the tree. Canvas was removed when the engine was stripped down to HTML and CSS (see [architecture](docs/ARCHITECTURE.md#where-the-code-comes-from)) and comes back later.

## The crates

Margen is a pipeline. Pick the step you want to stop at; the crates before it come in through Cargo. Each crate compiles its own slice of WebKit's C++ ([how](docs/ARCHITECTURE.md)), and nothing does network or file I/O: when a crate needs bytes (a stylesheet, an image, a font) it asks your code.

### 1. HTML into a document

| Crate | Takes | Gives |
|---|---|---|
| [`htmlparse`](crates/htmlparse/README.md) | HTML text | HTML tokens (the spec tokenizer) |
| [`markdom`](crates/markdom/README.md) | HTML or XML text | A document, built exactly as a browser builds it |
| [`domtree`](crates/domtree/README.md) | API calls | The DOM: nodes, attributes, selectors, mutation, serialization, CSSOM objects |
| [`svgdom`](crates/svgdom/README.md) | SVG markup | SVG elements with parsed attributes |

### 2. CSS into computed styles

| Crate | Takes | Gives |
|---|---|---|
| [`cssparse`](crates/cssparse/README.md) | CSS text | A parsed stylesheet; serialization back to CSS |
| [`cssstyle`](crates/cssstyle/README.md) | A document, its CSS, and the screen: viewport, zoom, pixel ratio, colour scheme, media type | The computed style of every element |
| [`animtimeline`](crates/animtimeline/README.md) | Computed styles and a time | Animated values |
| [`stylecompose`](crates/stylecompose/README.md) | A document in which something changed | Style and the box tree brought up to date together, for what changed only. Runs in the whole engine today; on its own once `rendertree` builds the box tree on its own |

### 3. Styles into boxes

| Crate | Takes | Gives |
|---|---|---|
| [`rendertree`](crates/rendertree/README.md) | DOM and computed styles | The tree of boxes to lay out. Runs in the whole engine today; on its own, so far only the contract between the render stages |
| [`boxlayout`](crates/boxlayout/README.md) | A document with computed styles and a viewport size | Positions and sizes of boxes and text lines, and the geometry elements report to script: block and inline layout, floats, positioning, tables and sized replaced elements today; flex, grid and columns are planned |

### 4. Boxes into pixels

| Crate | Takes | Gives |
|---|---|---|
| [`boxpaint`](crates/boxpaint/README.md) | Laid-out boxes with the style that painting reads | Drawing commands in CSS painting order, as plain data |
| `paintcompose` (planned) | A laid-out document | A display list of the page, with everything a browser paints |
| [`paintlist`](crates/paintlist/README.md) | Drawing calls (shapes, paths, text runs, images) | A recorded display list, for your own renderer or `pixpaint` |
| [`pixpaint`](crates/pixpaint/README.md) | A display list | Pixels (Skia, on the CPU) |

### Extras

| Crate | Takes | Gives |
|---|---|---|
| [`docshot`](crates/docshot/README.md) | A laid-out document | A snapshot of DOM, boxes, styles and text as JSON or FlatBuffers. Today the format and codec exist; capturing a live document comes later |
| `pagerun` (planned) | A laid-out document and your input events | A live page: events, focus, selection, editing, forms, scrolling, observers. No windows of its own |
| `axtree` (planned) | A laid-out document | The accessibility tree, for a platform bridge in your program |

### The web API

| Crate | Takes | Gives |
|---|---|---|
| [`margen`](crates/margen/README.md) | HTML, a base URL, the settings of a browser window and the engines you list | A `Window` with the web's own API (the DOM, the HTML elements, computed styles) in Rust, and `libmargen`, the one C library that C, C++, Python and Bun load. Only the `Style` engine so far; `Layout` and the output functions are planned |

Several of these do only the first part of their job so far; the [Status](#status) table says which.

The crates the steps share live in [`crates/support/`](crates/support/README.md) (fonts and text, image decoding, resource loading) and the plumbing in [`crates/internal/`](crates/internal/README.md) (WebKit's base library, shared tables, Skia, build and binding tools). You never need to name them: they come in with the crates above.

### Combining them

| Goal | Crates |
|---|---|
| Parse HTML into a DOM | `markdom` (pulls in `domtree`, `htmlparse`, `cssparse`) |
| Parse CSS | `cssparse` |
| Computed styles, no layout | `markdom` + `cssstyle` |
| Box geometry for your own renderer | Block, inline and table layout and positioning today: `markdom` + `cssstyle` + `boxlayout`. Flex, grid and columns: + `rendertree` and `stylecompose` |
| HTML to PNG | Simple pages today: `markdom` + `cssstyle` + `boxlayout` + `boxpaint` + `paintlist` + `pixpaint`, joined in [`examples/html-to-png`](examples/html-to-png/README.md). Every page: + `paintcompose` |
| The web API from your language | `margen`: the `Window`, the DOM, the HTML elements and computed styles, in Rust or through `libmargen` from C, C++, Python and Bun |
| An interactive UI driven from your language | + `pagerun`, `axtree`, and the bindings |
| 2D drawing library | `paintlist` + `pixpaint` (+ `textshape`) |

[`examples/html-to-png`](examples/html-to-png/README.md) is the HTML to PNG row as a program you can run; examples for the other rows are planned.

## What is not included

- **No JavaScript engine.** Your program is the script; it uses the same APIs through the bindings.
- **No networking.** You supply bytes when a crate asks for them.
- **No windowing or platform code in the crates.** Your program (or a separate adapter) owns the window, event loop, clipboard and platform accessibility, and drives the crates. See [hosts](docs/ARCHITECTURE.md#hosts-windows-and-platforms-stay-outside).
- No video, audio, WebGL, WebRTC, service workers or storage APIs.

## Repository layout

| Path | What |
|---|---|
| [`crates/`](crates/) | The crates you use. [`crates/support/`](crates/support/README.md) holds the shared helpers, [`crates/internal/`](crates/internal/README.md) the plumbing and [`crates/hosts/`](crates/hosts/README.md) the platform hosts. Each C++ crate has `native/`, the C++ it owns; each file exists in one crate only, and is edited there |
| [`examples/`](examples/) | Programs that join the crates. [`html-to-png`](examples/html-to-png/README.md) takes a page through every step to a picture |
| [`bindings/`](bindings/README.md) | The language packages over the C ABI (JavaScript on Bun and Node, Python, Go, C#, Swift; Bun and Python are the supported ones, with C and C++ through the headers), the shared conformance suite and its runners, their templates, and the test double the unsupported ones are tested against. Rust is the [`margen`](crates/margen/README.md) crate |
| [`fuzz/`](fuzz/README.md) | The fuzz targets for the parsers and the style engine, their seed inputs and the inputs of past bugs ([docs/FUZZING.md](docs/FUZZING.md)) |
| [`webkit/`](webkit/) | The WebKit code no crate has claimed yet; it shrinks as crates take their files. Tag `webkitgtk-2.54.3-pristine` is the untouched import |
| [`scripts/`](scripts/) | Build and check tooling: `margen-build` (remote builds), `margen-vendor` (syntax checks), `check-one-owner.py`, and the old CMake-build tools ([guide](scripts/README.md)) |
| [`tests/`](tests/) | Reference tests, golden lists, samples, fuzzing ([guide](tests/README.md)) |
| [`docs/`](docs/) | [Architecture](docs/ARCHITECTURE.md), [roadmap](docs/ROADMAP.md), plans and decisions; [index](docs/README.md). [`docs/reference/`](docs/reference/README.md) and [`docs/site/`](docs/site/README.md) are the sources of the [API documentation](https://daftscientist.github.io/margen/) |

## Building

To use Margen from Rust, C, C++, Python or Bun without compiling it, see [docs/INSTALL.md](docs/INSTALL.md) (the packages are not published yet). To work on it, each crate builds and tests on its own:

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

Licensed file by file. What Margen's contributors wrote is `MIT OR Apache-2.0` ([LICENSE-MIT](LICENSE-MIT), [LICENSE-APACHE](LICENSE-APACHE)); the files taken from WebKit keep their licences (mostly BSD and the LGPL), and so do the third-party libraries. A crate with no LGPL file asks only for the notice; [docs/LICENSING.md](docs/LICENSING.md) says which crates those are, and what the LGPL asks of a program that uses the others, in particular a closed-source one. Every file's licence is listed in [docs/licences.tsv](docs/licences.tsv). See also [LICENSE.md](LICENSE.md) and [NOTICE.md](NOTICE.md). Not legal advice. WebKit is a trademark of Apple Inc.; Margen is not affiliated with or endorsed by Apple or the WebKit project.
