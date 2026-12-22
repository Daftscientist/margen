# Roadmap

Where Margen is, what is being worked on, and what comes next. Updated as work lands. For how the pieces fit together, see [ARCHITECTURE.md](ARCHITECTURE.md).

*Last updated: 2026-12-22.*

## Where we are

The stripped engine (HTML and CSS only) is finished and is split into crates, bottom-up. The crates put back together as one CMake build are checked by the engine job on Depot ([TESTING.md](TESTING.md)): the plumbing programs, the feature tests, a web-platform-tests subset (89.3% of 19,302 passing, now with the flexbox, grid, tables, multi-column and positioning tests) and WebKit reference tests (1,159 of 1,385), measured on 2026-12-22. The older reference tests of the end of Phase 1 (2026-11-25, commit a4f3408a) are still the target the crates must match.

| Crate | State |
|---|---|
| `margen-build`, `margen-wtf`, `webnames`, `webdata`, `gfxtypes`, `resload`, `margen-skia`, `fontvalues` (the font values), `fontcore` (the fonts, with no font backend), `textshape` (the font backend on Skia), `imgcodec`, `cssparse`, `htmlparse` | Build and pass their tests on their own. Parsing, the DOM, style and layout reach no paint crate, Skia, font backend or fontconfig (nor does the font backend: its fonts are the bundled set), which `scripts/check-deps.py` checks ([ARCHITECTURE.md](ARCHITECTURE.md#crate-dependencies)) |
| `margen-platform`, `margen-host-std`, `margen-host-test` | Parts 1 and 2 of the platforms work (2026-12-21 and 2026-12-22): everything the engine takes from the operating system comes through one `no_std` interface a host implements; WTF's threads, locks, clocks, pages, stack bounds and random bytes use it, every crate's own Rust is `no_std`, and the whole chain builds without the default host. What is left, per file, is in [STUBS.md](STUBS.md) ("platforms" and "platforms, part 2") |
| `webleaf`, `leaf-compare` | Rust libraries for text encodings, Unicode algorithms, font reading and URLs behind one cargo feature each, measured against what WebKit uses (2026-12-21). The engine does not use them yet |
| `rendertree` | v1 (2026-12-22): the crate owns the render tree's tree half, the renderer classes, the tree builder, the renderer factory and the dump, with the stage contract. The engine job builds the tree with the whole engine and tests it: the renderer trees of 93 LayoutTests pages equal WebKitGTK's expected dumps, and a DOM edit rebuilds the tree with no layout run. The crate's own build compiles the stage contract only, until the 69 headers it still names from `webkit/` and the crates above are resolved; so it has no Rust API for the tree yet ([STUBS.md](STUBS.md), "rendertree v1") |

| `margen-fonts`, `textshape` | The Rust crates shape, measure and draw text from [bundled fonts](FONTS.md) by default. Rust and C callers can supply ordered font sources, including installed fonts by request. Window bindings, web font fetching and moving the whole-engine reference runner to this list remain open |
| `loader`, `load-files` | The load hook (2026-12-22): how a page asks its host for the bytes of a style sheet, font or image. The host hook, controls (private addresses, limits), record and replay, and a files adapter (`load-files`) work and are tested in Rust, C and C++. Not yet: a `Window`'s Load engine (`window.loaded()`, `ready_state`, the `load` event), the Python and Bun bindings, `fetch` web-platform tests, and SVG documents by URL (`CachedSVGDocument.cpp` is unclaimed) |
| `rendertree` | v0: the contract between the render stages, with tests. The renderer classes are not in it yet |
| `docshot` | The snapshot format and codec, in pure Rust, with tests |
| `margen-abi`, `margen-bindgen` | The C ABI runtime and the WebIDL-to-C/C++/Rust generator, with tests. Connected to the engine (2026-12-22): the generated web API is compiled into the crates that own its C++ (`domtree` the DOM and events, `markdom` the HTML elements, `cssstyle` the CSS object model), with a header-only C++20 layer over the C functions. The groups whose crates are not built yet (CSSOM View, UI and pointer events, selection, the observers of geometry, drag and drop, Web Animations) are generated but not compiled |
| `margen` | The `Window` and `libmargen` (2026-12-22): a window made from HTML, a base URL and the settings of a browser window, with the `Style` engine for `getComputedStyle()`; the web API of the crates below in Rust; and `libmargen.so`, the one C library that C, C++, Python and Bun load. Rust, C, C++, Python and Bun run the 34-case conformance suite against it on Depot (`scripts/margen-bindings`), and in CI once the repository has its Depot credentials. Python and Bun have only the part of the API the suite uses so far; `Layout`, the output functions and bundled fonts come later ([STUBS.md](STUBS.md), "Bindings on the real engine"). Packages are made and rehearsed but not published (below, "Distribution") |
| `margen-docgen` | The API documentation tool (2026-12-22): reference pages for every interface in Rust, C, C++, Python and Bun with each language's signatures from the WebIDL and availability from the generator, guides, a C memory guide, the static site with `llms.txt`, and editor comments for the bindings. 25 interfaces are described in full, the rest have signatures and links only ([coverage](https://daftscientist.github.io/margen/rust/reference/coverage.html)). The examples compile or parse in CI; they do not run yet, though the bindings now run on the engine (running them is the docs tool's next step). The bindings do not use the editor comments yet |
| `domtree`, `markdom`, `svgdom` | Build and pass their tests on their own (Stage 1, done 2026-12-17): the DOM runs on one engine thread, the crates register the DOM layers they own, and the SVG filter effects are built by the render layer ([plans/stage1-link.md](plans/stage1-link.md)) |
| `cssstyle` | First part (Stage 2, with its second part done 2026-12-21): builds and passes its tests on its own. Computed values by property name for parsed documents with style sheets, a given screen (viewport, zoom, pixel ratio, colour scheme, print) and live CSSOM edits. The CSS object model on the engine (2026-12-22): `getComputedStyle()`, `document.styleSheets`, constructed and adopted sheets, rules of every kind, `matchMedia()` with change events, `@media`, `@supports`, `@layer`, `@property` and `@container` style queries. Not yet: used values, container size queries, `@import` and `<link>` sheets ([plans/cssstyle.md](plans/cssstyle.md)). The `Window` that offers `getComputedStyle()` is in the `margen` crate |
| `boxlayout` | Part 1 done, part 2 partly done (Stage 3): builds and passes its tests on its own. Box geometry, text fragments, line boxes and the geometry elements report to script, for parsed documents with style sheets and a given viewport, laid out without a render tree: block and inline layout, floats, positioning, tables, canvases, iframes and sized images. In the whole engine, flex, grid, tables, columns, positioned and replaced layout run through the renderers, and the engine job runs the WPT tests of those areas ([plans/boxlayout.md](plans/boxlayout.md)) |
| `animtimeline` | First part (Stage 5, ahead of the other Stage 5 crates because `stylecompose` follows it): builds and passes its tests on its own. CSS animations, CSS transitions and the Web Animations API (animations the host makes with `animate()`, their timing and keyframes, `advance(ms)`) on parsed documents, stepped by the host's time, without a render tree ([plans/animtimeline.md](plans/animtimeline.md)) |
| `paintlist` | First part (Stage 4): builds and passes its tests on its own. The drawing vocabulary (`GraphicsContext`, paths, gradients, images as handles) and the display list, recorded, dumped and replayed with no rasteriser; text shaped by `textshape` and images decoded by `imgcodec` record into it ([plans/paintlist.md](plans/paintlist.md)) |
| `pixpaint` | First part (Stage 4): builds and passes its tests on its own. The Skia paint backend: display lists replayed into a raster surface and drawing straight into it, checked pixel by pixel (rectangles, paths, gradients, transforms, clips, decoded images, Ahem text); text runs are painted by `textshape`, which now holds the text drawing code ([plans/pixpaint.md](plans/pixpaint.md)) |
| `boxpaint` | First part (Stage 4, 2026-12-21): builds and passes its tests on its own. A new box painter in safe Rust (`core` and `alloc`, no dependencies): boxes with their geometry and painting style in, drawing commands in CSS painting order out. [`examples/html-to-png`](../examples/html-to-png/README.md) joins it to `boxlayout`, `paintlist` and `pixpaint`: the first path from an HTML string to a PNG, tested against reference pictures |
| `stylecompose` | The crate exists (2026-12-22) and owns the style composer: WebKit's tree resolver, render tree updater and the document's update driver. It tests its boundary on its own; the code is built with the whole engine, where the engine job tests it: a change made through the web's API restyles and rebuilds only what it touches, and the next `getBoundingClientRect()` reflects it; the reference tests of generated content, pseudo-elements, list markers and `display` are in its suites. Its own build and Rust API wait for `rendertree`'s own build of the renderers: rendertree v1 moved them into that crate but builds them only with the whole engine, and 13 headers the composer includes still have no crate (part 2 was attempted on 2026-12-22 and is blocked on both; [STUBS.md](STUBS.md), "stylecompose part 2", and [plans/stylecompose.md](plans/stylecompose.md)). The render tree's renderers have been split into tree, layout and paint parts, family by family, as the preparation for `rendertree` v1: blocks, layers, grid, text and inline, controls, flex, tables, the SVG shapes and containers (both engines), SVG resources, SVG text and line layout are done, which is all 23 families (2026-12-18 to 2026-12-22; [STUBS.md](STUBS.md), "G5" sections) |
| `paintcompose` | The crate exists (2026-12-22) and owns WebKit's painters: layer painting, the paint halves of every renderer family, the background, border, outline and text painters, and the entry that records a window or one element into a display list (`paintlist`'s `record(window_or_element)`). It tests its boundary on its own; the code is built with the whole engine, where the engine job tests it: the recorded list is the engine's own picture pixel for pixel, every painting family paints what its CSS says, the six of `boxpaint`'s eight reference pages that are set in Ahem pass, and the painting reference tests of web-platform-tests and of WebKit are in its suites. Its own build waits for `rendertree` with renderers, `record` on the `Window` for the window's `Layout` engine, and `boxpaint` stays until then ([plans/paintcompose.md](plans/paintcompose.md)) |
| Everything else | Planned (`axtree`, `pagerun`); each has a plan in [`plans/`](plans/) |

So 36 crates exist, 2 of them platform hosts. Preparation ("prep") work, which cuts the wrong-direction dependencies out of the old code before a crate takes it over, has merged for `pixpaint`, `stylecompose`, `paintcompose`, `cssstyle`, `imgcodec`, `webdata`, `textshape`, `resload`, `paintlist`, `animtimeline`, `pagerun`, `boxlayout`, `gfxtypes` and `axtree`.

## Stages

Each stage is something a person can use. (They are numbered Stage 1 to 5 so they are not confused with the milestones M1 to M9 of Phase 1, which older documents and the test history refer to.)

| Stage | Name | What it means | Needs |
|---|---|---|---|
| Stage 1 | **DOM on its own** | Parse HTML into a DOM, query and change it, serialize it back, with no style or layout code linked | Done (2026-12-17). `gfxtypes`, `webdata`, `webnames`, `resload`, `imgcodec` and `textshape`; the `domtree`, `markdom` and `svgdom` test programs link and pass ([plans/stage1-link.md](plans/stage1-link.md)) |
| Stage 2 | **Computed styles** | Get the computed style of every element for given stylesheets and screen | First part done (2026-12-17, extended 2026-12-21): `cssstyle` builds and its tests pass (display, colours, font sizes and families, relative and viewport units, inheritance, the cascade, pseudo-classes, media queries, custom properties, and a screen the host sets: viewport, page zoom, pixel ratio, colour scheme, print; CSSOM edits are seen by the next read). The CSS object model followed (2026-12-22): `getComputedStyle()`, style sheets and constructed sheets, `matchMedia()` and the conditional and cascade at-rules. The rest is in [plans/cssstyle.md](plans/cssstyle.md) |
| Stage 3 | **Layout** | Get the position and size of every box and text line | First part done (2026-12-18): `boxlayout` builds and its tests pass, laying out documents without a render tree (block layout with margin collapsing, padding, borders and widths; inline layout with line breaking, measured with the Ahem font; floats and clearance). Second part partly done (2026-12-22): absolute and fixed positioning, tables, canvases, iframes and sized images without a render tree, and the geometry elements report to script, computed in the crate (the `Window` does not ask the crate for it yet); in the whole engine the engine job also runs the WPT flexbox, grid, tables, multi-column and positioning tests with a baseline. The rest (flex, grid and columns on their own, the renderers' layout in the crate, the `Window` asking the crate) needs `rendertree` and `stylecompose` built on their own, and is in [plans/boxlayout.md](plans/boxlayout.md). `rendertree` holds the renderers (2026-12-22) and comes first; what its own build still needs is in [STUBS.md](STUBS.md), "rendertree v1" |
| Stage 4 | **Pixels** | Render HTML and CSS to an image from crates alone, matching the reference build | First path done (2026-12-21): simple pages (blocks, text, floats, borders, positioned boxes) render from HTML to PNG through `boxlayout`, `boxpaint`, `paintlist` and `pixpaint` ([`examples/html-to-png`](../examples/html-to-png/README.md)); what it cannot do yet is in [STUBS.md](STUBS.md), "First pixels". WebKit's own painters followed (2026-12-22): `paintcompose` records any page of the whole engine as a display list, which `pixpaint` draws. Matching the reference build on every page from crates alone needs `paintcompose` to build on its own (after `rendertree` builds the renderers on its own), and layout for flex, grid, columns and images of any size |
| Stage 5 | **Interactive** | Events, focus, selection, editing, scrolling, observers, accessibility | `pagerun`, `axtree`, `animtimeline` |

Bindings run alongside, starting once Stage 1 lands:

| # | Bindings step |
|---|---|
| B1 | Design of the IDL-to-C generator (handles, lifetime, callbacks, errors) |
| B2 | DOM and Mutation Observer API from `domtree` / `markdom`, with Rust wrappers |
| B3 | CSSOM and CSSOM View |
| B4 | Events, Pointer Events, Selection, Resize and Intersection Observer, Drag and Drop |
| B5 | Accessibility, Web Animations; first non-Rust language |

Since 2026-12-22 the groups of B2 and B3 whose crates are built (the DOM, the HTML elements, the CSS object model) run on the engine in all five supported languages, through the `margen` crate's `Window`. CSSOM View and the groups of B4 and B5 are generated and wait for the crates that own their C++ (`boxlayout`, `pagerun`, `animtimeline`).

When Stage 4 passes the reference tests, the single CMake build is retired.

## Current work

Work is done in small work items, each on its own branch with an independent review before it merges into `main`. (Older documents call a work item a "package"; it has nothing to do with a Cargo package.) The full list with acceptance criteria is in the [wave 1 work list](plans/wave1-packages.md).

| Work item | What | State |
|---|---|---|
| workspace-plumbing | Cargo workspace takes every crate in `crates/`; include paths pass through dependency chains; the one-owner check | Merged (#66) |
| rendertree-v0 | First `rendertree` crate: the box-tree contracts, with tests | Merged (#68) |
| docshot, margen-abi, margen-bindgen, language bindings | Snapshot format and codec; the C ABI runtime; the generator; packages for five languages | Merged (#69, #70, #72, #84) |
| source flip | The crates become the source of truth: each file lives once, in its owning crate | Merged (#71) |
| base-support, run loop | Per-thread state, timers, logging and text codecs move into `margen-wtf`; a run loop the host drives, with observers | Merged (#76, #77, #87) |
| vendor stage | `scripts/margen-vendor` becomes a syntax checker on Depot; regeneration is retired | Merged (#85) |
| Prep work | Cut the wrong-direction dependencies for `pixpaint`, `stylecompose`, `paintcompose`, `cssstyle`, `imgcodec`, `webdata`, `textshape`, `resload`, `paintlist`, `animtimeline`, `pagerun`, `boxlayout`, `gfxtypes`, `axtree`; the page `Settings` object is split | Merged (#73 to #96) |
| webnames, webdata, gfxtypes | The name tables, web value types and graphics value types crates | Merged (#86, #94, #95) |
| Strings and locales | User-visible strings, numbers, dates and locales through host providers, with built-in defaults | Merged (#99) |
| resload | Resource cache and fetch callback crate | Merged (#98) |
| textshape, imgcodec, margen-skia | Font values, then the font backend; image decoding; Skia built once for the crates | Merged (#100, #104; #101; #102) |
| Stage 1 | The DOM crates' last undefined symbols resolved; `CachedImage` moves into `resload`; the DOM test programs link and pass | Merged (#103, #105, #106) |
| Render tree split | The renderers split into tree, layout and paint parts: blocks, layers, grid, text and inline, controls, flex, tables, the tree builder and hit testing, replaced content, columns and scrollable areas, SVG resources and text, line layout | Merged (#118 to #130, #143, #145, #149, #156 and #159, the last of the 23 families) |
| rendertree v1 | The render tree's tree half moves into `rendertree`: 437 files, with their records and a boundary test; the engine test compares the renderer trees of 93 LayoutTests pages with WebKitGTK's dumps and edits a tree with no layout | In review (`agent/rendertree-v1`) |
| Bindings in CI | Every language package built and run against one conformance suite; Bun through `bun:ffi` | Merged (#129) |
| First pixels | `boxpaint`, a box painter in safe Rust, and `examples/html-to-png`: HTML to PNG through every pipeline crate | Merged (#132) |
| Engine job | The whole engine built, linked and tested on Depot: plumbing programs, feature tests, a web-platform-tests subset, LayoutTests reftests | Merged (#131); the workflow waits for the repository's Depot credentials |
| cssstyle part 2 | A screen the host sets (zoom, pixel ratio, colour scheme, print) and CSSOM edits that recompute style | Merged (#133) |
| FFI safety | One C header per crate as the definition of its interface; generated Rust declarations; typed handles and frees | Merged (#134) |
| Tidy | Outdated docs, the old generator and old logos removed; `boxpaint` without recursion | Merged (#135) |
| Leaf libraries | `webleaf` and `leaf-compare`: Rust libraries measured against WebKit's | Merged (#136) |
| Platforms, part 1 | `margen-platform`, the std and test hosts, WTF on the platform interface, the ratchet that stops new operating-system use in the core | Merged (#137) |
| Platforms, part 2 | The crates' Rust on `core` and `alloc`, the default host passed on by every crate, WebKit's code reduced to the one configuration it is built in, `WTF::callOnce` in place of `std::call_once`; the ratchet falls from 2910 to 1175 | Merged (#153) |
| Security | Fuzz targets, sanitizer runs, the tool that maps WebKit's security fixes to the crates' files; then the two bugs the fuzzers found, fixed | Merged (#138, #139) |
| Size budget | Per-crate and engine size report, budgets and a check | Merged (#140) |
| API documentation | `margen-docgen`, `docs/reference`, the guides and the site, published to GitHub Pages from `main` by the docs workflow | Merged (#150) |
| Bindings on the engine | The generated web API compiled into `domtree`, `markdom` and `cssstyle`; the `margen` crate with the `Window` and `libmargen`; the C++ layer; the conformance suite in Rust, C, C++, Python and Bun against the engine | Merged (#163) |
| Distribution | Prebuilt `libmargen` for the five supported languages, so nobody compiles WebKit: the C and C++ SDK archive, a Python wheel, npm packages for Bun, and Rust crates that download the library, check its SHA-256 and fall back to building from source. A release workflow, and a rehearsal (`distribution/dry-run`) that installs each package in a clean image and runs the conformance suite through it ([DISTRIBUTION.md](DISTRIBUTION.md), [INSTALL.md](INSTALL.md)) | Written and rehearsed on Linux x86-64; **not published**: needs the registry accounts, and a fix to the Python and Bun dictionary layout ([STUBS.md](STUBS.md#distribution-2026-12-22)) |
| paintcompose | The painters' crate: 99 files move out of `webkit/`; `record(window_or_element)` in `paintlist`, through a page painter the painters install; the engine test `margen_paintcompose_plumbing`; the painting areas of web-platform-tests and of WebKit's LayoutTests in the engine job. Not reached: the crate's own build, `record` on the `Window`, and `boxpaint` retired ([plans/paintcompose.md](plans/paintcompose.md)) | In review |
| Licensing | Licences per file in the REUSE standard (`REUSE.toml`, `LICENSES/`, `reuse lint` in the Checks workflow), `MIT OR Apache-2.0` for the project's own code, every crate's exact `license`, `docs/licences.tsv` (which WebKit files are BSD and portable, which are LGPL), and the LGPL guidance for people who use the crates ([LICENSING.md](LICENSING.md)) | In review. Legal review, modification notices and the relinking question are open ([STUBS.md](STUBS.md), "licensing") |

| Conformance gaps, CSS part A | Groups 1, 5 and 9 of the [conformance gap list](plans/conformance-gaps.md): seven CSS feature flags on, `flow-start` and `flow-end`, `safe normal` and `unsafe normal`; 313 more tests pass. Group 7 (text-autospace) is left with its brief | In review |

| Dependency diet | `htmlparse` on `margen-wtf` and `webnames` only; the font values in `fontvalues`, the fonts behind a font backend interface in `fontcore`, with `textshape` the Skia backend; the drawing values in `gfxtypes`; the DOM's images, drag images and SVG filter effects as handles the paint layer fills; each crate's allowed dependencies checked by `scripts/check-deps.py` | In review |
| Conformance gaps, selectors | Groups 31, 37, 45 and 61 of the [conformance gap list](plans/conformance-gaps.md) and one of group 88: `.foo-*`, `:has-slotted()`, five parser rules, `:nth-last-child(of S)` on the root, `:not()` around `:host`; 56 more WPT tests pass. Left with their causes: `:visited` inside `:is()` (needs `cssstyle`), the style invalidation of `.foo-*` and `:has-slotted()`, and 20 of group 20's serialization cases | In review |
| Conformance gaps, CSS part B | Groups 4, 10, 12, 14 and 15 of the [conformance gap list](plans/conformance-gaps.md): intrinsic sizes in `repeat(auto-fill)` for grid lanes, `display` with `list-item` and an outside or inside keyword, `display: run-in` (laid out as block), `font-language-override`, `min-size` and `max-size`; 277 more WPT tests pass. Left with their causes in groups 94 and 95: repetitions counted from the items in a grid lanes container, and `size`, whose name is the `@page` descriptor | In review |

| Conformance gaps, selectors | Groups 31, 37, 45 and 61 of the [conformance gap list](plans/conformance-gaps.md) and one of group 88: `.foo-*`, `:has-slotted()`, five parser rules, `:nth-last-child(of S)` on the root, `:not()` around `:host`; 56 more WPT tests pass. Left with their causes: `:visited` inside `:is()` (needs `domtree` and `cssstyle`) and the style invalidation of `:has-slotted()`; the invalidation of `.foo-*` is done (2026-12-22), and 20 of group 20's serialization cases | In review |

| Licensing | Licences per file in the REUSE standard (`REUSE.toml`, `LICENSES/`, `reuse lint` in the Checks workflow), `MIT OR Apache-2.0` for the project's own code, every crate's exact `license`, `docs/licences.tsv` (which WebKit files are BSD and portable, which are LGPL), and the LGPL guidance for people who use the crates ([LICENSING.md](LICENSING.md)) | Merged (#162). The owner's legal review, the modification notices and the relinking question are open ([STUBS.md](STUBS.md), "licensing") |
| Dependency diet | `htmlparse` on `margen-wtf` and `webnames` only; the font values in `fontvalues`, the fonts behind a font backend interface in `fontcore`, with `textshape` the Skia backend; the drawing values in `gfxtypes`; the DOM's images, drag images and SVG filter effects as handles the paint layer fills; each crate's allowed dependencies checked by `scripts/check-deps.py` | Merged (#151) |
| WPT metrics | Conformance and coverage of the web-platform-tests subset in the README, the scope of every WPT directory, checked in CI | Merged (#147) |
| Style composer crate | `stylecompose` owns the style composer's code, with its boundary tests and a reftest area | Merged (#155) |
| Style composer, part 2 | The crate's own build, its registration as the document update driver and its Rust API through the `Window`, with the update behaviour tested in Rust | Blocked: needs `rendertree`'s own build of the renderers and `Layout` on the `Window` ([STUBS.md](STUBS.md), "stylecompose part 2") |
| Conformance gaps | Every failing WPT test and LayoutTest grouped by cause, with a brief for each group ([plans/conformance-gaps.md](plans/conformance-gaps.md)); then the groups, in order of tests fixed per day of work. Done: processing instructions in the HTML parser (+88 tests, #158), the two reftest harness gaps (cyclic references, script-only pages, #161), commented-out calls no longer counted by the test reader (#160), the animation API refusing invalid timing values and bad arguments to `Element.animate()` and `updateTiming()` (+40 tests, #165), and CSS part A, groups 1, 5 and 9: seven CSS feature flags on, `flow-start` and `flow-end`, `safe normal` and `unsafe normal` (+313 tests, #164). Group 7 (`text-autospace`) is left with its brief | Merged (#154, #158, #160, #161, #164, #165); the rest is open |

The owner's first goal (2026-12-21, [DECISIONS.md](DECISIONS.md)) is everything up to and including layout (`htmlparse`, `markdom`, `domtree`, `svgdom`, `cssparse`, `cssstyle`, `animtimeline`, `stylecompose`, `rendertree`, `boxlayout`) working on the real engine, and the five supported languages (Rust, C, C++, Python and Bun) built against it, with every documented example tested and full API documentation. It also includes the other agreed work: the engine tests on every pull request, a fully operating-system and architecture independent core (the rest of the platforms work), FFI and thread safety in the bindings, licensing by origin, security checks, prebuilt packages per crate and language, deterministic fonts, the size budget, a smaller dependency set and the API documentation site. Rendering (`paintcompose`, SVG painting), then `axtree`, `pagerun` and live capture in `docshot` come next.

Stage 1 is done. The next crates follow the stages below: `cssstyle` (Stage 2), `boxlayout` and `stylecompose` (Stage 3), `paintlist`, `pixpaint` and `paintcompose` (Stage 4), `pagerun`, `axtree` and `animtimeline` (Stage 5). The order inside a stage is decided as the previous crates land. `animtimeline` came early (2026-12-18), because the style composer calls into it and so follows it. `stylecompose` became a crate on 2026-12-22 as the owner of the composer's code, built and tested with the whole engine; it builds on its own after `rendertree` builds the renderers on its own. `rendertree` took the renderers' tree half on 2026-12-22, after their split into tree, layout and paint parts ([DECISIONS.md](DECISIONS.md), 2026-12-18 and 2026-12-22). `paintcompose` became a crate the same day in the same way, as the owner of the painters ([DECISIONS.md](DECISIONS.md), "paintcompose is a crate now").

## Decisions

Recorded in full in [DECISIONS.md](DECISIONS.md). The ones that shape the plan:

- **The crates are the API.** No facade crate and no engine-wide host interface; each crate defines its own small callback interface. (2026-12-16)
- **`margen` is the package of the public API, not a facade.** It holds the `Window` and builds `libmargen`; the crates stay usable on their own. (2026-12-22)
- **Web APIs are generated from WebIDL into a C ABI**, with the same names and behaviour as in JavaScript, per crate. (2026-11-19, restated 2026-12-16)
- **Animation** is its own optional crate, `animtimeline`, between style and rendering. (2026-12-16)
- **Scrolling** is split: state in `rendertree`, scrollbar drawing in `paintcompose`, input handling in `pagerun`. (2026-12-16)
- **Shared base.** Per-thread state, timers and text encoders join `margen-wtf` rather than a separate crate. (2026-12-16)
- **The crates are the source of truth.** Each file lives once, in its owning crate; `webkit/` shrinks. (2026-12-16)
- **Windows and platforms stay outside the crates.** `pagerun` and `axtree` know nothing about windows, event loops or the operating system; host adapters (native window, embedded, remote, headless) supply input, time and platform services. (2026-12-16)
- **Builds run on Depot**; the old dedicated build machine is no longer used. (2026-12-16)
- **The vendor stage is a syntax checker**, not a regenerator. (2026-12-17)
- **Each crate's C header is the one definition of its interface**; the Rust declarations are generated from it. (2026-12-21)
- **The core is independent of operating system and architecture.** What it needs from outside comes through `margen-platform`; hosts implement it. (2026-12-21)
- **New code is safe Rust and may be `MIT OR Apache-2.0`**; `boxpaint` is the first such crate. (2026-12-21)
- **Licences are per file.** What the project writes itself is `MIT OR Apache-2.0`; WebKit's and third parties' files keep theirs, recorded for every file; each crate's `license` is the expression of its files. (2026-12-22)
- **Five supported languages:** Rust, C, C++, Python and Bun. (2026-12-21)
- **The loader asks the host for bytes.** Nothing is fetched unless the host answers a `load` hook; browsing (navigation, windows, history, cookies) is a set of optional hooks; script is an interface, not an engine; there is no `Browser` object. Only the loader is in the first goal. (2026-12-21)
- **Leaf components come from the best available libraries** where they measured at least as good as WebKit's, behind features. (2026-12-21)

## Open questions

| Question | State |
|---|---|
| The list of hooks a host can answer (navigation, windows, forms, history, cookies and storage) and the interface a script host sees | Not designed. Held for the owner; nothing past the loader is built until then ([DECISIONS.md](DECISIONS.md), "no browser layer") |
| Legal review of the licensing model: the relinking duty for crates that Cargo links statically, the relicensing of the project's own code, and files under `LGPL-2.0-only` next to `LGPL-2.1-or-later` ones | Held for the owner ([LICENSING.md](LICENSING.md#open-questions-for-the-legal-review)); not legal advice until then |
| Where `docshot` captures from a live document | Capture comes with `pagerun`; the format and codec are done and need no FlatBuffers library ([DECISIONS.md](DECISIONS.md), 2026-12-16) |

Settled since the last update: which PNG encoder writes test images (2026-12-21, [DECISIONS.md](DECISIONS.md) "First pixels": a small writer in the example, with no dependency; tests compare decoded pixels, not file bytes), how a host drives the run loop (#76, #87: the host calls "run pending work"; see [ARCHITECTURE.md](ARCHITECTURE.md#hosts-windows-and-platforms-stay-outside)), how the DOM reads page settings (#79: a page-less settings value the DOM declares and `pagerun` fills in) and the FlatBuffers headers for `docshot` (not needed).

## Unfinished earlier work

Three pieces of work from before the crate plans never merged. They are kept as git tags. `wip/g4-r` will be picked up by the crate it belongs to; the other two were done again from a newer `main` and merged, so their tags are only a record:

| Tag | What it was | State |
|---|---|---|
| `wip/g4-r` | Moving style code into its final place and removing temporary bridges | To be picked up by `cssstyle` |
| `wip/g5-b3` | Separating render-tree code from layout and paint code | Redone and merged as #118 |
| `wip/g5-b4` | Wiring for the next render-tree step | Redone and merged as #119 |

## Housekeeping

- Move the Phase 1 and strip-era documents into `docs/history/`. (The vendored files that linked to them are gone since the source flip, so nothing blocks this any more.)
- Reorganize `scripts/` into folders; the retired tools are already removed. See the candidates list in [scripts/README.md](../scripts/README.md#candidates-to-retire).
- Retire the old dedicated build container.
- Move the planner output for dropped crates (`docs/plans/data/{hostbridge,margen,margen-tools,pageview}.json`) next to their plans in `docs/plans/superseded/`.
- Decide whether `scripts/render-transcript.sh` (a tool for session logs, not for the engine) stays in the repository.
