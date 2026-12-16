# Cut plan: fully separated components (dom, css, style, render, paint, page runtime)

> **Historical reference.** The original plan for splitting WebCore into layers. The `margen` facade, `pageview` and `hostbridge` it names were dropped, and `rust-workspace` is now `main`. Current design: [ARCHITECTURE.md](ARCHITECTURE.md); the split's records: [cut/README.md](cut/README.md).

Requirement (project owner, 2026-11-20): every stage is its own crate with its own native closure and nothing unneeded; style and render are fully separated and modular; sizes as small as possible. A Rust view over a shared 15 to 20 MB core is not acceptable.

Rule of direction (downward only): `support` (WTF, ICU glue) < `gfxtypes` (geometry, color, transforms) < `paintlist` (painting vocabulary) < `textshape`, `imgcodec` < `pixpaint` (Skia CPU raster; a leaf that only compose and the facade use) < `tokenizers` (css, html) < `cssmodel` (rules, selectors, values) < `resload` (cached resources, through runtime-supplied loading interfaces) < `dom` < `style` < `render` (render tree + layout) < {`stylecompose`, `paintcompose`} < {`axtree`, `docshot`} < `pagerun` (page runtime: Page, Frame, Chrome, loader, editing, events) < `margen` < `pageview`, with `hostbridge` a contract leaf. A component may use anything below it and nothing above it. Today almost every arrow also points upward; the work is to remove those arrows. Accessibility (`axtree`) and the page runtime are siblings (G7 lead decision L2, 2026-12-01): pagerun reaches accessibility only through `AXNotificationSink`, axtree reaches the runtime only through `AccessibilityRuntimeHost`, and the facade registers accessibility (`docs/cut/G7-design.md`).

The lead explicitly confirmed the direction `cssmodel < resload < dom` on 2026-12-01 (PR #11 review decision 5).

## Method (the M7 method, aimed at edges instead of directories)

1. `scripts/seams.sh` lists, for a component, every call edge that leaves it in the wrong direction (symbol to foreign symbol). `scripts/dir-deps.py` with `docs/layers.txt` lists upward directory edges.
2. Each upward edge is removed by one of: (a) an abstract interface in the lower layer that the upper layer implements (dependency inversion); (b) moving a function or data member to the layer that owns it; (c) replacing an inlined ref-count release or type with an out-of-line handle.
3. Edits are made per directory by agents with a written brief, built with census builds, checked by the quick reftest tier (golden must not lose a test), and re-measured with the closure tools. A gate passes when the closure number drops below its bound and `scripts/check-isolation.sh` passes for the crate.
4. The integrated engine (`webkit/Source/Margen`, the viewer, all Phase 1 tests) stays green throughout: it is the parity oracle.

## Measured starting point

| Component | Reachable code now | Foreign classes reached (cut edges) |
|---|---|---|
| css parsing (stylesheet + values) | 22.4 MB (5.4 MB after about 100 real cuts) | Node, Document, CachedResource*, Page, FontCascade, RenderView |
| dom + html parser | 22.4 MB (14.9 MB after the page runtime is cut) | Page 214, ChromeClient 183, Style 300, RenderObject 152, Element 119, LocalFrameView 85, FrameLoader 59 |
| style resolution | 22.4 MB (16.6 MB) | Page 230, ChromeClient 183, RenderObject 165, LocalFrameView 89, FrameLoader 86 |
| render tree + layout | 22.4 MB (20.5 MB) | Page 377, ChromeClient 183, Editor 110, FrameLoader 59, CachedResourceLoader 58, FrameSelection 49 |

The page-runtime header includes (Page, LocalFrame, LocalFrameView, Chrome, ChromeClient, FrameLoader, Editor, EventHandler, FrameSelection, CachedResourceLoader, AXObjectCache) occur in .cpp files of: dom 36 of 172, html 41 of 169, css 9 of 365, style 14 of 335, rendering 56 of 252, layout 1 of 86, svg 11 of 140, animation 4 of 32. That is about 170 files for the page-runtime cut. The single largest edge group, `Page::~Page` (117 to 201 edges per stage), comes from inlined `Ref<Page>`/`RefPtr<Page>` release, not from behaviour.

## Gates

**G1 Page runtime inverted.** Define small interfaces in the lower layers (frame/page services: settings, scheduling a rendering update, session, appearance, main-frame access, scrolling coordinator hook, wheel-event test hooks, accessibility cache lookup, resource-loader lookup, editor/selection queries, event-capture hooks) implemented by `Page`/`LocalFrame`/`LocalFrameView`. `Document`, render objects and style hold the interface, not the page types; `Page` release no longer inlines `~Page` into callers. Bound: dom, style and render closures contain none of `Page`, `Chrome*`, `FrameLoader`, `Editor`, `EventHandler`, `FrameSelection`, `CachedResourceLoader`, `AXObjectCache` (zero cut edges to that set).

**G2 css model as its own crate.** Stylesheet, rule, selector and value parsing without DOM (`dom`, `html`, `svg`, `xml`, editing, accessibility, history), loader (including `loader/cache`), page runtime, rendering/layout, animation or style resolution/building. `Style::` value and calc types remain inside the model. The exact G2-F set and ten parser/serializer roots are in `docs/cut/G2-design.md` section 0 and `scripts/g2-gate.sh` (lead decision O1, 2026-12-01). Starting measurement at `f65b19c8`: **162 seams, 22.51 MB plain closure, 4.43 MB after cuts**, including the three serializer roots (the seven-root design measurement was 160 seams / 4.32 MB after cuts). Bound: **zero G2-F seams and plain closure at most 6 MB**; native stylesheet parsing grows inside `cssparse`, while `cssmodel` remains the neutral Rust model (O6).

**G2 closing step Z (2026-12-08):** the css model passes its gate: **0 seams, 4.19 MB plain closure, model include scan 17,995 pairs (206 files) to 0, `check-isolation.sh cssparse` OK** (`crates/cssparse` now parses and serializes stylesheets, values, declarations and selector lists on its own; `scripts/g2-gate.sh` runs in `check-quick.sh`). The resload component was handed off at 33 seams / 2.71 MB after cuts (rows 1, 7 and 8 of the inventory solved in Z: 43 to 33).

**G2 L (2026-12-09) closes decision O2: resload is at zero.** `scripts/g2-gate.sh` is zero-strict for resload as for the css model: **0 resload seams, plain closure 22.62 MB to 2.69 MB** (the loading runtime left the closure), css still 0 seams / 4.19 MB, model include scan 0, `check-isolation.sh cssparse` OK. The CachedResource family reaches the loading runtime only through `ResourceLoadDriver` (frame, back/forward-cache and security-state checks, cache policy, extra request fields, loader strategy, image-load decision, scope token, settings; implemented by `CachedResourceLoader`), `ResourceLoadHandle` (the loader that serves a resource; implemented by `SubresourceLoader`), `RequestOrigin` (implemented by `SecurityOrigin`) and `SVGImageCacheHandle` (implemented by `SVGImageCache`, factory registered by the page runtime). Rows 2 to 6 are recorded in `docs/cut/G2-resload-handoff.md`; numbers in `docs/cut/G2-design.md` section "L results". G2 is closed once the lead merges G2 Z (#55) and this package.

Resource handles stay unchanged inside opaque `CSSResourceSlot` implementations; stylesheet imports and length/calc resolution use model-owned interfaces. **The CachedResource family (`resload`) is also gated within G2 (O2)**: its 50 starting seams / 2.72 MB after cuts (G2 design section 1.3) must be solved before G2 closes, with no DOM, page/loading runtime, render, animation or style-resolution symbols in its closure. Runtime loading moves behind a load-driver interface; SVG image construction uses G1 Z6's factory. Relocation alone does not satisfy this bound.

**G3 dom without style, render, svg, animation, accessibility.** Inversions: `Node` holds an opaque renderer handle (a small base class that `RenderObject` derives from) instead of `RenderObject`; element factories ask a renderer-factory interface for renderers; computed style storage is an opaque handle owned by the style layer; SVG, animation and accessibility hang off the document through registered extension interfaces. Bound: dom closure at most 6 MB; crates `domtree` and `markdom`. **Intermediate measurement (G3 Z part 1, PR #56, 2026-12-08, `docs/cut/G3-design.md` "Z: results")**: domtree 17 -> 0 seams and markdom 21 -> 0 seams (above the boundary 11.76 -> 4.26 MB and 12.10 -> 5.03 MB; plain closures 15.17 -> 8.14 MB and 15.43 -> 8.68 MB), svgdom 42 -> 18 seams (all owned by G2 Z and G6 P3/P9); the per-TU include gate 3330 -> 0 violations (domtree) and 190 -> 0 (markdom) with no allowlist. **G3 is not closed.** `scripts/g3-gate.sh` is RED only through svgdom and is not wired into `check-quick.sh`; the crates `domtree`, `markdom` and `svgdom`, their isolation checks, svgdom at 0 seams and at most 3 MB, the strict gate in `check-quick.sh` and the Z36 declaration split are the open closing requirements of the package **G3 Z2** (`docs/cut/G3-packages.md`), owned by G3; the implementation parts that belong to G2 (length conversion), G6 P3 (`Path`/Skia) and G6 P9 (filter appliers) may come from those packages, or G3 Z2 does them.

**G3 Z2 (2026-12-10, branch `g3-z2`):** `scripts/g3-gate.sh` (strict) passes and runs in `check-quick.sh`: **domtree 0 seams 3.91 MB, markdom 0 seams 4.50 MB, svgdom 0 seams 2.74 MB (bound 3.0)**, includes 0 / 0 (520 and 15 files), measured above a lower-crate boundary that the gate now decides by the translation unit that defines each symbol (a member defined above dom is a seam whatever its class is; svgdom's 123 vendored upper headers have owners). The nine members of dom classes that the engine defined above dom, the `LinkLoader` call of `HTMLLinkElement` (now a dom interface) and a svg-to-rendering shape-path call are fixed (PR #61); Z36 is reopened for markdom's two `Document` members and the 208-member inventory (G3, due 2026-12-17). The crates `domtree`, `markdom`, `svgdom` exist (vendored, every unit compiles in the release and debug profile); their isolation link is blocked by 203 / 205 / 203 undefined symbols (resload 82, graphics, text and platform leaves 116, page-runtime `Settings` 5, markdom's two `Document` members). **G3 is not closed.** `check-quick.sh` GREEN (golden 480, current 484, lost 0), `check-full.sh` GREEN (golden 14876, current 14982, lost 0, newly passing 106).

**G4 style separated from render.** `Style::Resolver`/`Adjuster` take renderer facts as plain inputs; the glue that runs style and builds renderers (`TreeResolver`, `RenderTreeUpdater`) moves to a separate compose component above both. Bound: style closure contains no `Render*` and no `Layout::`; crate `cssstyle`.

**G5 render/layout separated from the page runtime and from paint backends.** Render objects use only dom, style and paint interfaces. Bound: render closure contains no page-runtime class; crates `rendertree` and `boxlayout`.

**G6 paint split.** Backend-neutral painting vocabulary and display lists (`paintlist`) sit below the css model, sharing graphics values (`gfxtypes`) with cssparse. Skia CPU raster (`pixpaint`) depends on paintlist and textshape; GPU is a registered optional module. G6 also extracts `textshape`, `imgcodec` and CPU-default `margen-skia` (optional `gpu` feature). The paint driver above render is compose code in G7. Bound: paintlist and gfxtypes reach no Skia, GPU, font/image implementation or upper layer; pixpaint reaches no GPU or upper layer. See `docs/cut/G6-design.md`; P0 records the baseline before later packages remove the couplings.

**G7 compose and parity.** `pagerun` (page runtime on top), `docshot`, `axtree`, `hostbridge`, `pageview`, `margen` facade; the Phase 1 suites pass through the crate pipeline with the same pass lists.

Each gate ends with: closure numbers before and after in this file, `check-isolation.sh` output for the new crates, quick reftest tier green, golden unchanged or grown, feature tests F01 to F28 green.

## G1 status (2026-12-02)

**G1 is complete except the 19 recorded `page/` allow entries owned by G2 Z (Z-D, last G1 package, branch g1-zd), pending the lead's merge and the build/cut record run.** `scripts/g1-gate.sh` without `--report-only` exits 0. Link gate: 0 PAGE cuts in each of dom, style, render and css. The 9 `AccessibilityRegionContext` edges fall under the explicit exception (decision row in `docs/cut/G1-data-headers.md`). STOP cuts are listed for G2: 343 / 340 / 340 / 0. Include gate: 209 lower-layer objects, 0 violations. A separate "G2 boundary" section lists 10 pairs into 7 resource-loader headers (resload, G2 decision O2), and they are not counted. `scripts/check-quick.sh` runs the include gate as a required step.

| | PAGE cuts (dom / style / render / css) | Include violations |
|---|---|---|
| P0 baseline | 850 / 826 / 828 / 826 | 9,154 |
| Z plan time | 289 each | 8,368 |
| Z brief time (639abaa7) | 141 each | 2,220 |
| End of G1 (Z-D) | **0 / 0 / 0 / 0** | **0** (+10 G2 boundary) |

Per-package deltas: `docs/cut/G1-design.md`, "Z results". Left for G2: the G2-boundary headers, the STOP cuts and the allowlisted resload, ResourceLoaderOptions and fetch-option headers that G2 R relocates. Left for G2 Z (lead decision 2026-12-02): the 19 P0 `page/` value entries of the allowlist, each with a decision row (target layer, owner) in `docs/cut/G1-data-headers.md`, "Remaining allowlist entries".

## Where the work happens

Branch `rust-workspace`, worktree `../webcore-htmlcss-cut` (build tree `build/cut` there), so Phase 1 on `main` and its long sanitizer and fuzz runs are not disturbed. `main` is merged into the branch regularly.

## Scope rule (2026-11-25)

Every gate is completed in full. No coupling is written off as integral and no component is merged back with another to avoid a cut: when a dependency resists, the code is restructured (interfaces, moved responsibilities, changed ownership of data) until the closure measurements show the component standing alone.

