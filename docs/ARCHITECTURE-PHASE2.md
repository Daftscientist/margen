# Phase 2 architecture: independent native components, composed by Rust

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

- A native crate **vendors** the exact upstream files it needs under `crates/<name>/native/`, at their upstream paths, unmodified, with a `MANIFEST.tsv` (upstream path and sha256 of every file) and `UPSTREAM.md`. `scripts/extract-native.py` derives the set from the compiler's own dependency scan with the engine's real flags; `scripts/vendor-crates.sh` re-derives all crates. A crate therefore builds without the `webkit/` tree, which is what makes `cargo add cssparse` possible.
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
| HTML tokenizer (`HTMLTokenizer`) | 0.64 MB | 2.1% | candidate `htmltok` |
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

## Crate map and status

| Crate | Owns | Native closure goal | Status |
|---|---|---|---|
| `margen-wtf` | WTF on the system allocator | libc, glib, ICU | **done**, builds isolated |
| `margen-build` | build-script helper | none | **done** |
| `cssparse` | CSS Syntax tokenizer (later: selector parsing, rule structure) | tokenizer + WTF | **tokenizer done**, isolation test passes |
| `htmltok` | HTML tokenizer | tokenizer + WTF + entity table | next |
| `imgcodec` | image decoding to pixels | decoders + WTF | next |
| `textshape` | fonts, metrics, shaping | font stack | next |
| `paintlist`, `pixpaint` | display list; Skia raster | recorder / Skia | after the leaf set |
| `domtree` | `Document`, nodes, attributes, mutation, identity | needs the cuts below | blocked on core cuts |
| `markdom` | HTML/XHTML/SVG parser populating a `domtree::Document` | tokenizer + tree builder + DOM | blocked on `domtree` |
| `cssmodel`, `cssstyle`, `rendertree`, `boxlayout` | stylesheet model, computed style, render objects, geometry | the core | blocked on core cuts |
| `docshot`, `axtree`, `pagerun`, `hostbridge`, `pageview` | snapshot export, accessibility, interaction runtime, host contract, window adapters | after the core | planned |
| `margen` | facade composing the above | | planned |

`domtree` owns `Document`, as proposed: documents are created and populated by parsers and builders, so the parser crate depends on the DOM crate and not the reverse. Alternative HTML parsers populate a `domtree::Document` through the same builder API.

Replaceability uses small neutral model crates only where it pays for itself: `cssmodel` (parsed stylesheet, rules, selectors, values) so an alternative CSS parser can produce input for the native style system, converted to the engine's native stylesheet object (or serialised CSS text) at the boundary; further models (`stylemodel`, `laymodel`, `paintmodel`) only if a second implementation is actually written. Native handles stay where converting would cost fidelity.

## Cutting the core

The core is cut by changing how components get their inputs (small interfaces the embedder provides), not by moving files. Order, each step verified with the closure tools before and after:

1. CSS value creation without the document (items 1 and 3 above): conversion data and calc evaluation take narrow interfaces; stylesheets and documents stop referencing each other through destructors and singletons.
2. `@import`/font/image requests go through a resource-provider interface (the `ResourceProvider` of Phase 1 is its seed); SVG-as-image becomes an explicit nested-document factory.
3. `Document` depends on a small frame-services interface instead of `LocalFrame` and `Page`.
4. Style evaluation stops reaching layout and page teardown.
5. After each cut: re-run `scripts/closure-ladder.sh`; a component graduates to its own crate when its closure is below an agreed bound and `check-isolation.sh` passes.

If a dependency proves integral to an algorithm, the component stays together in one native crate with the integral parts, and that is recorded here rather than papered over.

## Acceptance: isolation

`scripts/check-isolation.sh CRATE FORBIDDEN_REGEX DEPS...` copies the crate and its declared dependencies into a directory with **no `webkit/` tree and no engine build**, builds and tests it there in release mode, and inspects the linked test binary for forbidden engine symbols. Measured for `cssparse`: the test binary is 1.8 MB unstripped, contains 10 WebCore classes (all tokenizer related), 0 of the forbidden set (`Document`, `Render*`, `Style::`, `Node`, `Frame`, `Page`, `Settings`, Skia, `FontCascade`, JSC), and links dynamically only libstdc++, libgcc_s, libc and libm.

The same check will gate every crate: its Cargo dependencies, its native link closure (symbols) and its system libraries must all match its declared scope.

## Hosts and the native engine

The existing engine (`webkit/Source/Margen`, the Phase 1 library, viewer and tools) remains as the integrated baseline and as the oracle for parity tests (reftests, golden, features). Stage crates are checked against it: the same input through the crates and through the integrated engine must produce the same layout and pixels. `hostbridge` stays contract-only; OS implementations live in `pageview` and other adapters. `pixpaint` splits into `paintlist` (display list generation) and `pixpaint` (Skia raster), which also opens SVG and PDF output.

## Order of work

1. Done: tooling (closure, directory dependencies, extraction, isolation), `margen-wtf`, `cssparse` tokenizer.
2. Leaf crates: `htmlparse` tokenizer, selector parsing, `imgcodec`, `textshape`, `paintlist`/`pixpaint`, each with an isolation test.
3. Core cuts in the order above, with measured closures.
4. `domtree`, `markdom`, `cssstyle`, `rendertree`, `boxlayout`, `docshot`, `axtree`, then `pagerun`, `hostbridge`, `pageview`, the `margen` facade and the examples (`parse-dom`, `resolve-css`, `inspect-layout`, `render-png`, `interactive-view`).
5. Parity: the Phase 1 test suites run through the crate pipeline.
