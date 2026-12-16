# Phase 2 architecture: independent native components, composed by Rust

> **Historical reference.** The first design for separate components. The `rust-workspace` branch is now `main`, and the `margen` facade, `hostbridge` and `pageview` crates it describes were dropped. Current design: [ARCHITECTURE.md](ARCHITECTURE.md).

Status: in progress on branch `rust-workspace`. Supersedes the first version of this document ("typed views over one engine"), which the project owner rejected: a crate that is only another entry point into the whole of WebCore is not independent.

## Principle

> Every crate should be independently useful, compile only the native functionality it actually requires, expose a meaningful typed interface, and never depend on a later pipeline stage. Margen composes those crates into a complete engine, but no individual crate should require Margen.

Three levels of independence, in increasing difficulty:

| Level | Meaning | Test |
|---|---|---|
| Callable | usable without running the whole pipeline | example that stops at the stage |
| Buildable | compiles and links only what it needs | `scripts/check-isolation.sh` (below) |
| Replaceable | another implementation can satisfy its input/output contract | contract tests run against both implementations |

No rewrite of WebCore in Rust is involved. The C++ implementations stay; they are **extracted** to the dependency closure each component really has, wrapped by Rust, and Rust composes them. The hard part is untangling dependencies between components, not translating algorithms.

## How a crate is built

- A native crate **vendors** the exact upstream files it needs under `crates/<name>/native/`, at their upstream paths, copied from Margen's engine tree. Where the cut changed a file (or moved or added one) the copy is **not** pristine WebKit: `MODIFIED.tsv` lists each such file with its pristine counterpart and the commits that changed it, `UPSTREAM.md` summarizes them, and `MANIFEST.tsv` holds the upstream path and sha256 of every file. `scripts/extract-native.py` derives the set from the compiler's own dependency scan with the engine's real flags; `scripts/vendor-crates.sh` re-derives all crates. A crate therefore builds without the `webkit/` tree, which is what makes `cargo add cssparse` possible.
- Shared native support is its own crate. `margen-wtf` is WebKit's WTF built standalone on the system allocator (the two bmalloc entry points WTF names are a 10-line shim). Dependent crates read its headers through Cargo `links` metadata (`DEP_MARGEN_WTF_ROOT`).
- `margen-build` (build-script helper) supplies the compiler flags and include roots WebKit sources expect and regenerates the `<WebCore/X.h>` forwarding headers from each crate's `forwarding.tsv`.
- Each crate's C++ shim exposes a small C ABI that copies results into plain data. No WebKit-typed object crosses into Rust.
- Config headers are owned by the crate that needs them (`margen-wtf/native/config/cmakeconfig.h` is the engine's generated one with the system allocator selected).

## Measured dependency closures

`scripts/symbol-closure.py` builds the graph of every function and data section of the built engine (WebCore, WTF, PAL: 31.2 MB of object code) linked by relocations, and reports what `--gc-sections` would keep from given root symbols. `scripts/closure-ladder.sh` runs it for each candidate component (results in `build/closure/ladder.txt`). Measured on this tree:

| Component (root symbol) | Reachable code | Share of engine | Notes |
|---|---|---|---|
| WTF strings (`StringImpl::create`) | 0.95 MB | 3.0% | the support base |
| CSS tokenizer (`CSSTokenizer`) | 0.64 MB | 2.0% | **extracted: `cssparse`** |
| HTML tokenizer (`HTMLTokenizer`) | 0.64 MB | 2.1% | **extracted: `htmlparse`** |
| Image decoding (`ImageDecoder::create`) | 0.61 MB | 1.9% | candidate `imgcodec`; libpng, libjpeg, libwebp external |
| Text shaping (`FontCascade`, `FontCache`) | 1.39 MB | 4.4% | candidate `textshape`; HarfBuzz, FreeType, fontconfig, ICU external |
| CSS selector parsing (`CSSSelectorParser::parseSelectorList`) | 1.73 MB | 5.5% | candidate for `cssparse` |
| Paint (`GraphicsContextSkia`, display list recorder) | 1.92 MB | 6.1% | candidate `paintlist`/`pixpaint`; Skia itself is external and not counted |
| CSS value and stylesheet parsing (`CSSParser::parseValue`, `parseStyleSheet`) | 22.41 MB | 71.8% | **the coupled core** |
| HTML document parsing (`HTMLDocumentParser`), `Document`, style resolution, accessibility, event dispatch | 22.41 MB | 71.8% | same blob |

Result: the leaf components are cleanly separable today, each with a closure of 0.6 to 2 MB. Everything from CSS value parsing upward (DOM, style, render tree, layout, events, accessibility, SVG) is **one strongly connected component** of 22 directories and about 24 MB. A stage crate over that block is only as independent as the block. `docs/layers.txt` and `scripts/dir-deps.py` give the directory-level dependency structure and list every upward edge; the heaviest are CSS parser to CSS value creation (about 2,700 relocations), CSS to style builder (about 2,000), rendering to graphics (about 1,500; legitimate downward direction, the layer file ranks them wrongly and needs a fix), DOM to page/frame (about 600).

`symbol-closure.py --why TARGET ROOT...` prints the shortest chain that pulls a target in. The chains from value parsing show the seams to cut:

1. `CSSPropertyParser` to calc evaluation to `CSSToLengthConversionData::~CSSToLengthConversionData` to `Node::removedLastRef` to `Document`: parsing a length-bearing value reaches the DOM through a destructor.
2. `StyleSheetContents::parserAppendRule` to `StyleRuleImport::requestStyleSheet` to `CachedResourceLoader` to `CachedImage` to `SVGImage` to `Page` to `LocalFrame`: `@import` reaches the loader, and images reach whole nested pages (SVG as image).
3. `Document::~Document`/`removedLastRef` to `Style::Scope` to `ExtensionStyleSheets` to `StyleSheetContents::parseString`: documents own style scopes which own the parser.
4. `Style::AnchorPositionEvaluator` to `LocalFrameView` to `Page` to `BackForwardCache` to `RenderTreeBuilder` to `RenderBlockFlow`: style evaluation reaches layout and page teardown.

## Measured seams (what the C++ cuts amount to)

`scripts/seams.sh NAME ROOT_REGEX FORBIDDEN_REGEX` finds the interface a component needs: it repeatedly takes the shortest dependency path from the component's roots to something it must not contain, cuts the last edge, and lists the cuts, then reports the closure left with every seam cut and the foreign classes the cuts land on (`symbol-closure.py --seams`). Results on this tree:

| Component | Seams (cut edges) | Closure after cuts | Foreign classes reached (cut edges) |
|---|---|---|---|
| CSS stylesheet and value parsing (no document, loader, render) | 374 | 5.4 MB | `Style` value types 191 (these belong inside the component, not foreign), `Node` 26, `CachedImageClient` 22, `Document` 20, `CachedResourceClient` 16, `Page` 11, `FontCascade` 8, `RenderView` 8, about 15 more |
| DOM + HTML tree building (no style resolution, render tree, layout, page) | 1,865 | 14.9 MB | `Style` 300, `Page` 214, `ChromeClient` 183, `RenderObject` 152, `Element` 119, `LocalFrameView` 85, `FrameLoader` 59, `CachedResourceLoader` 53 |
| Style resolution (no layout, page, loader) | 1,710 | 16.6 MB | `Page` 230, `ChromeClient` 183, `Style` 175, `RenderObject` 165, `LocalFrameView` 89, `FrameLoader` 86 |
| Render tree + layout (no page, frame, loader, editing) | 972 | 20.5 MB | `Page` 377, `ChromeClient` 183, `Editor` 110, `FrameLoader` 59, `CachedResourceLoader` 58, `FrameSelection` 49, `EventHandler` 43 |

Reading:

1. CSS parsing is the first realistic big extraction: about 5 MB and roughly 100 real seams (loader handles inside image and font values, `Node`/`Document` reached from value conversion), the rest are value types it owns. Next crate after the leaf set: `cssparse` growing from tokenizer to selectors, values and stylesheets.
2. For DOM, style and layout, about 95% of the cut edges land on one small set of classes, the page runtime (`Page`, `ChromeClient`, `Chrome`, `FrameLoader`, `LocalFrame`/`LocalFrameView`, `Editor`, `FrameSelection`, `EventHandler`, `CachedResourceLoader`, `AXObjectCache`). Putting that behind one interface (the Embedder interface of the Phase 1 design, now an engineering need) is the single most valuable cut: it separates the engine core from the runtime and is what `pagerun`/`hostbridge` model.
3. After the page runtime is cut, DOM, style and render/layout are still one 15 to 20 MB mutually dependent block (`Style` 300 from DOM, `RenderObject` 152 from DOM and 165 from style). Gates G3 and G4 separate them completely: DOM holds no style or render types (opaque renderer and computed-style handles owned by the layers above), style takes renderer facts as inputs, and the style-plus-render-tree glue moves to a compose component above both. Each of these is a separate crate with its own native closure.

## Crate map and status

| Crate | Owns | Native closure goal | Status |
|---|---|---|---|
| `margen-wtf` | WTF on the system allocator | libc, glib, ICU | **done**, builds isolated |
| `margen-build` | build-script helper | none | **done** |
| `webnames` | `QualifiedName`, its cache and generated HTML/SVG name tables | WTF; below tokenizers and cssmodel | G2 P6 decouples; G2 R relocates (O3, 2026-12-01) |
| `cssparse` | CSS tokenizer, stylesheet, rule, selector and value parsing, serialization | the css model (425 TUs) + names + WTF | **done (G2 Z)**: parse and serialize API, isolation test passes (6.6 MB test binary, 0 forbidden symbols) |
| `htmlparse` | HTML tokenizer (tree builder joins when `domtree` exists) | tokenizer + entity table + WTF | **tokenizer done**, isolation test passes (1.9 MB test binary, 19 WebCore classes) |
| `imgcodec` | image decoding to pixels | decoders + WTF | next |
| `textshape` | fonts, metrics, shaping | font stack | next |
| `paintlist`, `pixpaint` | display list; Skia raster | recorder / Skia | after the leaf set |
| `resload` | CachedResource family and resource slots | cssmodel + webdata; runtime loading through a driver interface | gated within G2 (O2); zero-strict, 0 seams after G2 L (50 at the start; closure 2.69 MB) |
| `domtree` | `Document`, nodes, attributes, mutation, identity | needs the cuts below | **created (G3 Z2)**: 522 units vendored, all compile (release and debug profile); the isolation link (203 undefined symbols) needs the resload, gfxtypes and textshape crates and the page-runtime `Settings` data split (`docs/cut/G3-design.md` "Z2: results") |
| `markdom` | HTML/XHTML/SVG parser populating a `domtree::Document` | tokenizer + tree builder + DOM | **created (G3 Z2)**: 15 units, compile; link blocked with `domtree` and two `Document` members (Z36, due 2026-12-17) |
| `svgdom` | SVG element classes, attribute parsing and reflection, length resolution (decision O2, at most 3 MB) | domtree + SVG | **created (G3 Z2)**: 128 units, compile; closure 0 seams 2.74 MB; link blocked with `domtree` |
| `cssmodel`, `cssstyle`, `rendertree`, `boxlayout` | stylesheet model, computed style, render objects, geometry | the core | blocked on core cuts |
| `docshot`, `axtree`, `pagerun`, `hostbridge`, `pageview` | snapshot export, accessibility, interaction runtime, host contract, window adapters | after the core | planned |
| `margen` | facade composing the above | | planned |

`domtree` owns `Document`, as proposed: documents are created and populated by parsers and builders, so the parser crate depends on the DOM crate and not the reverse. Alternative HTML parsers populate a `domtree::Document` through the same builder API.

G2 grows native selector, value and stylesheet parsing inside `cssparse`; `cssmodel` stays the neutral Rust interchange model (lead decision O6, 2026-12-01). `webnames` is shared by CSS selectors and HTML parsing and has no DOM dependency (O3).

Replaceability uses small neutral model crates only where it pays for itself: `cssmodel` (parsed stylesheet, rules, selectors, values) so an alternative CSS parser can produce input for the native style system, converted to the engine's native stylesheet object (or serialised CSS text) at the boundary; further models (`stylemodel`, `laymodel`, `paintmodel`) only if a second implementation is actually written. Native handles stay where converting would cost fidelity.

## Cutting the core

The core is cut by changing how components get their inputs (small interfaces the embedder provides), not by moving files. Order, each step verified with the closure tools before and after:

1. CSS value creation without the document (items 1 and 3 above): conversion data and calc evaluation take narrow interfaces; stylesheets and documents stop referencing each other through destructors and singletons.
2. `@import`/font/image requests go through a resource-provider interface (the `ResourceProvider` of Phase 1 is its seed); SVG-as-image becomes an explicit nested-document factory.
3. `Document` depends on a small frame-services interface instead of `LocalFrame` and `Page`.
4. Style evaluation stops reaching layout and page teardown.
5. After each cut: re-run `scripts/closure-ladder.sh`; a component graduates to its own crate when its closure is below an agreed bound and `check-isolation.sh` passes.

No coupling is accepted as integral. Where a dependency looks inseparable from an algorithm, the algorithm's inputs, ownership or data layout are redesigned until the component stands alone (project rule, 2026-11-25): the plan is implemented in full.

## Acceptance: isolation

`scripts/check-isolation.sh CRATE FORBIDDEN_REGEX DEPS...` copies the crate and its declared dependencies into a directory with **no `webkit/` tree and no engine build**, builds and tests it there in release mode, and inspects the linked test binary for forbidden engine symbols. Measured for `cssparse`: the test binary is 1.8 MB unstripped, contains 10 WebCore classes (all tokenizer related), 0 of the forbidden set (`Document`, `Render*`, `Style::`, `Node`, `Frame`, `Page`, `Settings`, Skia, `FontCascade`, JSC), and links dynamically only libstdc++, libgcc_s, libc and libm.

The same check will gate every crate: its Cargo dependencies, its native link closure (symbols) and its system libraries must all match its declared scope.

## Hosts and the native engine

The existing engine (`webkit/Source/Margen`, the Phase 1 library, viewer and tools) remains as the integrated baseline and as the oracle for parity tests (reftests, golden, features). Stage crates are checked against it: the same input through the crates and through the integrated engine must produce the same layout and pixels. `hostbridge` stays contract-only; OS implementations live in `pageview` and other adapters. `pixpaint` splits into `paintlist` (display list generation) and `pixpaint` (Skia raster), which also opens SVG and PDF output.

## Order of work

1. Done: tooling (closure, directory dependencies, seams, extraction, isolation), `margen-wtf`, `cssparse` tokenizer, `htmlparse` tokenizer.
2. Leaf crates: `imgcodec`, `textshape`, `paintlist`/`pixpaint`; `cssparse` growing to selectors, values and stylesheets (5 MB, about 100 real seams); each with an isolation test.
3. Page runtime behind one interface (the dominant cut for DOM, style and layout).
4. Remaining core cuts in the order above, with measured closures.
5. `domtree`, `markdom, `cssstyle`, `rendertree`, `boxlayout`, `docshot`, `axtree`, then `pagerun`, `hostbridge`, `pageview`, the `margen` facade and the examples (`parse-dom`, `resolve-css`, `inspect-layout`, `render-png`, `interactive-view`).
6. Parity: the Phase 1 test suites run through the crate pipeline.
