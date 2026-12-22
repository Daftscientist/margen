# Plan: `paintcompose`

> Written on 2026-12-16 from the state of the tree at that time; line numbers refer to that tree. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence. In particular: there is no `margen` facade, `hostbridge`, `pageview` or `margen-tools` crate (where this plan gives them files or work, that goes to the crate that uses it, and each crate defines its own small host interface); `platsupport` content goes into `margen-wtf`; and the branch `rust-workspace` is now `main`. Effort estimates are rough working hours.

## Status 2026-12-22 (package paintcompose): the crate exists, owns WebKit's painters and records a window or an element in the whole engine; the package's goal is not reached

The crate `crates/paintcompose` exists. It owns WebKit's painters: 101 files (86 translation units and 15 headers, about 22,000 lines), of which 99 moved with `git mv` from `webkit/Source/WebCore` to the same paths under `crates/paintcompose/native`, with their records, and two are the new recording entry. The decision is in [DECISIONS.md](../DECISIONS.md), "2026-12-22: paintcompose is a crate now"; it follows the one for `stylecompose` of the same day. Everything this plan says below about waiting for the lower crates is out of date in one respect: the crates are the source of truth and the engine job builds every crate's files with the rest of the engine, so the painters are compiled and tested from their crate today, and what is missing is the crate's own Cargo build.

**The package's goal is not reached.** The package asked for painting "on the real engine, through the Window design", with `boxpaint` retired. What exists runs in the whole-engine build only. Three parts are open, each outside what this package could change, and each needs a package of its own:

1. This crate's own build and Rust API. They need `rendertree`'s own build to compile the renderers (today it compiles the stage contract only) and the 44 headers below to have an owner.
2. `record` on the `margen` crate's `Window`, in Rust, C, C++, Python and Bun. It needs 1 and the window's `Layout` engine.
3. [`examples/html-to-png`](../../examples/html-to-png/README.md) painting through this crate, and `boxpaint` retired with its tests kept. It needs 1 and a render tree in the example.

**What works** (the brief: WebKit's own paint code recording into `paintlist`, `pixpaint` rasterises; `paintlist.record(window_or_element)` uses it):

- **Recording, on the whole engine.** `paint/compose/PageRecorder` paints a window or one element into any graphics context. `paintlist` declares the interface (`PagePainter.h`: `installPagePainter`, `recordPage`), this crate implements and installs it (`installPageRecorder()`, called from `Margen::composeEngine()`), and `margen_paintlist_record()` is the C function over it. A window gives the part of the document it shows, at its scroll position, without the window's own scrollbars. An element gives WebKit's element image: its box and what its descendants draw, nothing of the page behind it, in the rectangle of its box joined with its positioned descendants; a shadow, an outline or other ink outside that rectangle is cut off. Both are painted the way WebKit paints a snapshot of a page (`PaintBehavior::FlattenCompositingLayers` and `Snapshotting`), in document coordinates, after style and layout are brought up to date.
- **The crate's engine test**, `native/Source/Margen/paintcompose_plumbing.cpp` (program `margen_paintcompose_plumbing`). Every page in it is painted twice, by the engine into its own bitmap and through a recorded list drawn into a bitmap, and the two are equal pixel for pixel. Pixels that follow from the CSS by arithmetic are checked for backgrounds, borders and radius, box and text shadows, gradients, images, transforms, clipping, opacity and blending, masks, filters and text decoration. The items of the list are checked for painting order. Single elements, elements that cannot be painted, a changed document and a scrolled window are recorded.
- **The reference pages of `boxpaint`.** The six pages of `examples/html-to-png/tests/pages` that are set in Ahem (text, boxes, floats, stacking, inline, overflow) pass the checks of `examples/html-to-png/tests/pages.rs` on the real engine, at scale 1 and at scale 2. Two checks follow WebKit where it paints differently from `boxpaint`: the shades of `groove`, `ridge`, `inset` and `outset` borders (WebKit adds and subtracts a third of full brightness; `boxpaint` paints the colour and two thirds of it), and underlines and overlines, which WebKit stops one line thickness short of letters they would cross (`text-decoration-skip-ink: auto`). `tests/boundary.rs` keeps the pages in the engine test equal to the files of the example. The two other pages (`article`, `fonts`) use the Poppins font, which the engine job does not load; they are not ported.
- **The painting reference tests.** The web-platform-tests area "Painting and effects" (`css/css-backgrounds/`, `css/css-borders/`, `css/css-color/`, `css/css-images/`, `css/css-transforms/`, `css/compositing/`, `css/css-masking/`): 2,454 reference tests, 2,046 passing. WebKit's own LayoutTests of painting (18 directories under `fast/` and `css3/`): 297 tests, 239 passing; 218 more are recorded as excluded (213 use scripts).
- **In the crate alone, its boundary** ([tests/boundary.rs](../../crates/paintcompose/tests/boundary.rs), 7 tests): every file recorded once; no other crate includes a painter header; the painters include only their own headers, headers of the crates below them, and the headers listed in [unclaimed-headers.tsv](../../crates/paintcompose/unclaimed-headers.tsv); no painter includes a header of Skia or Cairo.

**What does not work yet**, with the reason ([STUBS.md](../STUBS.md), "paintcompose (2026-12-22)"):

- `cargo build -p paintcompose` compiles none of the C++, and the crate has no Rust API. The painters are the paint half of the renderer classes. `rendertree` owns those classes since the same day (rendertree version 1), but its own build compiles only the stage contract, so there is nothing for the painters to link against outside the whole engine. The painters also include 44 headers that no crate owns (29 of them are on the render tree's own list of unclaimed headers: `PaintInfo.h`, `RenderTheme.h`, `RenderLayerBacking.h`, the scrolling and editing classes; the rest are layout helpers such as `AutoTableLayout.h` and `LayoutScope.h`).
- Six painter files are not in the crate: `rendering/TextBoxPainter`, `StyledMarkedText`, `GlyphDisplayListCache`, `RenderLayerFilters`, `CSSFilterRenderer` and `rendering/svg/SVGTextBoxPainter` (a `.cpp` and a header each, about 4,200 lines). Seven files of `rendertree` include their headers, so taking them would make the render tree depend on the crate above it. They stay in `webkit/`, where the engine job builds them as before, until those includes are cut.
- `record` is not on the `margen` crate's `Window`. The `Window` runs the `Style` engine only; `Layout`, `boxes`, `record` and `rasterize` come with the package that joins `boxlayout` to the window ([STUBS.md](../STUBS.md), "Bindings on the real engine"). The C function it will call is ready and takes the web API's handles as they are.
- `boxpaint` is not retired. `examples/html-to-png` lays out with `boxlayout` and no render tree, so only `boxpaint` can paint its boxes, and a program built from the crates cannot link the painters yet.
- 16 files still in `webkit/` that are not painters include a painter header of this crate: 12 layout files under `layout/algorithms/g5/` (for example `t/RenderTableLayout.cpp` includes `BackgroundPainter.h` and `BorderPainter.h`), `page/MemoryRelease.cpp`, `page/TextIndicatorCreation.cpp`, `rendering/RenderLayerBacking.cpp` and `rendering/RenderViewTransitionCapture.cpp`. In the whole engine that is harmless; each must go before a crate below the painters can take the file.

**Files left where they are, and why:**

- The six painter files above: render tree files include their headers.
- `paint/g5/*/*StageRegistration.cpp` and `paint/g5/p0/`: they install layout, paint and style together, so they belong to the composition root. `paint/g5/*/*Style.cpp`: style adapters (`stylecompose`'s). `paint/g5/b2/RenderBoxModelPlumbing.cpp`: a test.
- `rendering/RenderLayerBacking.*`, `RenderLayerCompositor.*`, `LayerAncestorClippingStack.*`, `RenderViewTransitionCapture.*`: the compositor, for the `compositing` feature of this plan. They include the page.
- `rendering/RenderTheme*` and `rendering/adwaita/`: form control drawing is still one file with the theme's metrics, which layout reads; it must be split first.
- `rendering/RenderScrollbarTheme.*`, `rendering/ContentfulPaintChecker.*`, `rendering/GlyphDisplayListCacheRemoval.cpp`, `rendering/PaintInfo.h`, `PaintPhase.h`, `RegionContext.*`: named by renderer headers or by `stylecompose`'s list of unclaimed headers; whether they sit below the painters is `rendertree`'s decision.

**Order from here:**

1. `rendertree` cuts the includes of the six painter headers from its seven files (`LegacyInlineTextBox.cpp`, `RenderLayer.cpp`, `RenderLayerSVGAdditions.cpp`, `InlineIteratorSVGTextBox.cpp`, `RenderSVGInlineText.cpp`, `RenderSVGText.cpp`, `SVGTextQuery.cpp`). `RenderLayer` holds its filters as a `RenderLayerFilters` and asks `CSSFilterRenderer` whether a filter is the identity, so those two need a decision first: they move below the painters, or the layer reaches them through the stage contract. Then the six files move here.
2. `rendertree`'s own build compiles the renderers ([plans/rendertree.md](rendertree.md); [STUBS.md](../STUBS.md), "rendertree v1"). The 44 unclaimed headers get an owner on the way; the boundary test prints the rows of `unclaimed-headers.tsv` that can go.
3. The 16 inbound includes above are cut in the files that have them.
4. This crate's build: a `build.rs` over `native/sources.txt`; dependencies `rendertree`, `boxlayout`, `cssstyle`, `paintlist` and the crates below; `installPageRecorder()` called when the crate is set up; then the tests of "Tests to add" that need a linked crate (display-list dumps, PNG parity with `pixpaint` as a dev-dependency).
5. `margen::Window` gets `record` with its `Layout` engine, in the five languages.
6. `examples/html-to-png` paints through this crate, and `boxpaint` is retired with its tests kept.

**Landed with this package, in files it does not own** (prepared and measured on the branch, applied at the merge; the branch must not merge without them):

- `webkit/Source/WebCore/Sources.txt`, `Headers.cmake`: the two new translation units (`paint/compose/PageRecorder.cpp`, `platform/graphics/PagePainter.cpp`) and their headers.
- `webkit/Source/Margen/CMakeLists.txt`: the target `margen_paintcompose_plumbing`, so the engine job builds and runs the crate's engine test (17 of 17 plumbing programs). `webkit/Source/Margen/MargenComposition.cpp`: one line, `installPageRecorder()`.
- `Cargo.toml`, `Cargo.lock`: the workspace member.
- `crates/rendertree/tests/boundary.rs`: `paintcompose` named as a crate above the render tree, next to `stylecompose` and `boxlayout`. Without it the render tree's boundary test fails on the painters' includes of renderer headers.
- `scripts/verify/wpt.py`, `tests/wpt/baseline.tsv`, the README's table: the area "Painting and effects"; with it the subset has 21,756 tests, of which 19,697 pass, in the branch's run and in the baseline. `scripts/verify/fetch-suites.sh` checks out `css/css-borders` and `css/compositing` as well. The baseline and the README's table are files of this package, but they can only be true together with `wpt.py`, so they travel with it. One change in `wpt.py` is not enrolment: it writes its list of reference tests again when a script that chooses the checked-out directories (`fetch-wpt.sh`, `fetch-suites.sh`) is newer than the list, because a list written before the new directories were checked out would leave their tests out.
- `scripts/verify/layouttests.py`, `scripts/verify/fetch-suites.sh`, `tests/layouttests/`: the 18 painting directories; the suite is at 1,425 of 1,682.
- `docs/licences.tsv`, `docs/LICENSING.md`: the moved files' rows and the crate's row, as `scripts/crate-licence.py --write` gives them. `scripts/size-budget.tsv`, `docs/SIZE.md`: the crate's row. `docs/ARCHITECTURE.md`, `docs/TESTING.md`, `crates/pixpaint/README.md`: the layer table, the figures and the mention of this crate.
- `docs/STATUS.md`, `docs/CRATES.md`: since #183 the status of every crate and the crate tables are on these two pages and no longer in the README. The status page gets the count of crates (38), the rows of `paintlist` and of this crate, and the LayoutTests figures; the crate page gets this crate's row and the crates an HTML to PNG program for every page will need. The README, which is this package's file, has the short version in its "Paint" row.

**Also done, in the example.** The second part of `boxlayout` merged while this package was in review and lays out tables, so the two tests of `examples/html-to-png` that used a table as the page that cannot be laid out failed on `main`. They use a flex container now, the example notes what an image, a canvas or a frame shows as not painted, and its README says what it does with tables ([STUBS.md](../STUBS.md), "paintcompose (2026-12-22)").

**Done in this package**: the move and the records; the recording entry and `paintlist`'s page painter interface, C function and Rust wrapper; the crate with its boundary test and the list of unclaimed headers; the engine test; branches of ports Margen does not build removed from five painter files (the Mac check of the active page for a submit button's text colour, the Cocoa file upload icon, two Cocoa includes, the port switch of the focus ring), and the SVG clipper's shared empty path built without `std::call_once`, so the crate adds nothing to the core-portability ratchet (`scripts/check-core-portable.py`); the documents. Checks, on the branch rebased onto `main` after #187, with the files above applied: `margen-build rendertree paintcompose paintlist pixpaint stylecompose boxlayout boxpaint html-to-png` green (23, 7, 27, 21, 5, 68, 52 and 30 tests); the engine job green with no regression against the baselines (17 plumbing programs, 29 feature tests, 19,697 of 21,756 web-platform-tests, 1,425 of 1,682 LayoutTests). Without those files the branch builds what `main` builds, and three things are red on it until they are applied: `rendertree`'s boundary test (`no_crate_below_reaches_the_render_tree`, which does not know `paintcompose` as a crate above the render tree), this crate's own tests (Cargo cannot run them until the workspace lists the crate) and `crate-licence` (the licence records). `check-one-owner`, `check-ffi`, `check-doc-links`, `check-deps` and `check-core-portable` pass on the branch alone, and so do the tests of `paintlist`, `pixpaint`, `stylecompose`, `boxlayout`, `boxpaint` and `html-to-png`.

**One thing found in the engine, not in this crate.** `Page::paint` leaves one pixel in the top left corner of a window whose content scrolls, 15% darker than the page, drawn after the contents by the step that paints the window's scrollbars (it is there with overlay scrollbars hidden and with `scrollbar-width: none`). The recorded list does not have it, and the engine test leaves that pixel out of its comparison. Its owner is the view's painting (`pagerun`).

## Purpose

The paint stage that sits above render (G7 decision L1/D4). It holds the document paint entry (`paintDocument(RenderView&, GraphicsContext&, dirty, behaviour)` on top of LocalFrameViewBase::paintContents and the FrameViewPaintClient family), G5's renderer paint bodies under paint/g5/**, and the render-typed painters plus PaintInfo, which G6 owns as files but cannot put in its paintlist leaf. Under a `compositing` feature it also holds RenderLayerBacking, RenderLayerCompositor, page-overlay layers and the accelerated-animation factory. It paints into paintlist's abstract GraphicsContext and never reaches Skia or pixpaint.

## Depends on

- margen-wtf
- cssparse
- domtree
- rendertree (G5 N1, crate does not exist yet)
- boxlayout (G5 N2, crate does not exist yet)
- cssstyle (G4, does not exist yet)
- resload (G2, does not exist yet; MemoryCache paint timestamp, CachedImage)
- paintlist (G6, does not exist yet)
- textshape (G6, does not exist yet)
- imgcodec (G6, does not exist yet)
- svgdom (SVG text/resource painting reads SVG elements)
- dev-dependency only: pixpaint (G6) for PNG replay tests, markdom for building test documents
- optional (feature compositing): pixpaint GPU module / GraphicsLayer implementation

## Where its code comes from

- webkit/Source/WebCore/paint/compose/** (new: DocumentPainter.{h,cpp}, PageOverlayCompositing.{h,cpp} [compositing], AcceleratedAnimationFactory impl [compositing])
- webkit/Source/WebCore/paint/g5/*/*Paint.cpp: today a1/RenderObjectPaint.cpp, a2/RenderElementPaint.cpp, b1/RenderBoxPaint.cpp, b2/RenderBoxModelPaint.cpp, b2/BorderShapePaint.cpp, v/FrameViewPaint.cpp; later the paint/g5/<pkg>/ bodies from the 22 G5 packages still open (h: RenderLayer::paint*, i1, i2, t, g, f, m, c1, c2, e, s1a/b/c, s2a/b, l3, d, q, ...)
- NOT paint/g5/*/*Style.cpp (a2/RenderElementStyle.cpp, v/FrameViewStyle.cpp: compose-stage style adapters that belong to stylecompose)
- NOT paint/g5/*/*StageRegistration.cpp or paint/g5/p0/G5IntegratedStageRegistration.cpp (composition root: margen)
- NOT paint/g5/b2/RenderBoxModelPlumbing.cpp (a margen_g5_plumbing test TU that includes margen/margen.h, LocalFrame.h and Page.h)
- webkit/Source/WebCore/rendering/{Background,Border,EllipsisBox,InlineBox,NinePieceImage,Outline,TextBox,TextDecoration,Text}Painter.{h,cpp}, rendering/TextPaintStyle.{h,cpp}, rendering/PaintInfo.h, rendering/PaintInfoInlines.h
- webkit/Source/WebCore/rendering/svg/SVGTextBoxPainter.{h,cpp}, layout/integration/inline/LayoutIntegrationInlineContentPainter.{h,cpp}
- G6-reserved render-typed paint files that are in NO manifest today (G5-ownership.tsv owner G6; G6-paint-sources.txt has no rendering/ rows): rendering/GlyphDisplayListCache*.{h,cpp}, ImageQualityController.*, RenderLayerFilters.*, CSSFilterRenderer.*, ContentfulPaintChecker.*, StyledMarkedText.*, MarkedText.* (check whether rendertree needs it), LayerAncestorClippingStack.*, RenderScrollbarTheme.*, TransformPaintScope.h, AccessibilityRegionContext.*, RegionContext.* / DebugOverlayRegions.h / PaintPhase.h (these last are probably lower enums for rendertree, so classify each)
- the paint half of rendering/RenderTheme.cpp (RenderTheme::paint*, :869-1828) and rendering/adwaita/RenderThemeAdwaita paint bodies, after G4 P7 / G6 split them
- [compositing] rendering/RenderLayerBacking.{h,cpp}, RenderLayerBackingSVGAdditions.cpp, RenderLayerCompositor.{h,cpp}, RenderViewTransitionCapture.*

## Status before this plan

G7 owns the crate. G7 P0 has merged: the stub crate is crates/paintcompose (doc comment only, no deps, no native/), with the draft manifest docs/cut/G7-paintcompose-sources.txt and gate tooling in scripts/g7-{closure,includes,partition}.py and g7-gate.sh. P0 baselines from docs/cut/G7-design.md: paint driver own 10 seams, transitive 217 (full) / 210 (core); includes 15 TUs with 564 violations (pagerun 532, axtree 14, GPU 12, pixpaint 3), down to 239 after G1 Z-D. None of the paintcompose G7 packages has merged: SK (shim/C ABI, `now`), LFV (driver split, `now`), OVL (after G6 P0), AN (after G3/G5 hand-off), X-PC (after G5 N1/N2 and G6 Z). Evidence: paint/compose/ does not exist, page/PageOverlayLayers.h does not exist, PageOverlayController.h:42 still derives GraphicsLayerClient, KeyframeEffect.cpp:55/1850 still builds GraphicsLayerAnimation, and scripts/native/ has no paintcompose.*. G5 has merged P0, A1, A2, B1, B2 and V (the last is d03ba494 / PR #65; docs/cut/g5/{a1,a2,b1,b2,v,p0}-results.md). That leaves 22 of 28 source packages plus R, N1, N2 and Z open, so the rendertree and boxlayout crates do not exist. About 140 Render*::paint* definitions in 48 mixed files (RenderLayer.cpp:3224-4433, RenderBlock, RenderInline, the table, SVG and control files) have not yet moved to paint/g5. G5 V already did most of S11: LocalFrameViewBase::paintContents (rendering/LocalFrameViewBase.cpp:1029) dispatches through FrameViewPaintClient to paint/g5/v/FrameViewPaint.cpp:292. G6 says "No package has started" as a whole (G6-design.md:3), but some of its bridges landed through G3 Z2 (a09a7f4a filter appliers through the paint backend, 8fc7d73d Path backend, platform/graphics/PaintBackend.h, skia/SkiaPaintBackend.h installSkiaPaintBackend). The paintlist, textshape and imgcodec crates do not exist.

## Status 2026-12-16: cuts made before the crate exists

The `paintcompose` crate is not created yet: of the crates it needs, only rendertree exists, and only as its v0 stage contract (boxlayout, cssstyle, resload, paintlist, textshape and imgcodec do not exist). This step made the cuts that do not wait for them.

### Done

- **Core paint no longer calls the compositor or a layer backing** (first cut above; first task steps 1 and 2). The paint bodies in paint/g5/{a1,a2,b1,b2,v} ask `PaintCompositingClient` (webkit/Source/WebCore/paint/compose/PaintCompositingClient.h) for every compositor, backing and tiled-backing operation, and for the per-view compositor. The one implementation, paint/compose/IntegratedCompositing.{h,cpp}, holds the original bodies unchanged and is the start of the `compositing` feature. Each operation states what it answers when no client is installed (what RenderLayerCompositor answers with accelerated compositing off). The integrated engine registers the client in `Margen::composeEngine()` (webkit/Source/Margen/MargenComposition.cpp), so its behaviour should not change. Two changes from the steps as written, recorded in [DECISIONS.md](../DECISIONS.md) (2026-12-16, "paint reaches compositing through its own interface"):
  - the operations are a typed family of the tree's RenderStageServices in paintcompose's own header, not new pure virtuals on rendertree's `RenderCompositingClient`. The rendertree crate vendors that header and implements it in its tests, and the Margen tool `margen_g5_plumbing` checks that integrated trees have no `RenderCompositingClient`; both stay as they are.
  - one `IntegratedCompositing.cpp` instead of one `*Compositing.cpp` per family: the bodies share the per-view compositor.
- **GraphicsLayer in a paint body:** `GraphicsLayer::ShouldClipToLayer` became `CompositingRepaintClip`, `setBackingNeedsRepaintInRect` and the primary layer identifier go through the client, and `printGraphicsLayerTreeForLiveDocuments` moved into IntegratedCompositing.cpp (still under `ENABLE(TREE_DEBUGGING)`).
- **Stray GPU include:** rendering/InlineBoxPainter.cpp no longer includes GraphicsLayer.h.
- **Debug overlay include in RenderLayerBacking.cpp:** already compiled only under `ENABLE(INTERACTION_REGIONS_IN_EVENT_REGION)`, which Margen does not enable; nothing to change for the core build.

Evidence, from the remote syntax checker and the configured tree on Depot (`scripts/margen-vendor`): the five paint/g5 `*Paint.cpp` files, IntegratedCompositing.cpp, InlineBoxPainter.cpp and MargenComposition.cpp all compile. Compiled to objects, the five paint TUs reference 0 `RenderLayerBacking::` or `RenderLayerCompositor::` symbols (20 at main f77843f0: a1 2, a2 6, b1 2, v 10); all 19 distinct ones are now in IntegratedCompositing.o. Their includes of GraphicsLayer.h, GraphicsLayerClient.h, TiledBacking.h, RenderLayerBacking.h and RenderLayerCompositor.h went from 24 to 0. `scripts/g7-includes.py` and `g7-partition.py` cannot run any more: they need the G7 manifests of pagerun, axtree and the other dropped components, which were removed.

### Remaining, and why

- **Accessibility dump in a paint body.** paint/g5/a1/RenderObjectPaint.cpp still includes AXUtilities.h for `printAccessibilityTreeForLiveDocuments` (and `...AfterDelay`), both under `ENABLE(TREE_DEBUGGING)`. Moving them means adding them to accessibility/AXUtilities.cpp next to `dumpAccessibilityTreeToStderr`, which is axtree's file and outside this step's files. The change: move the two definitions there unchanged (they keep their declarations in RenderObject.h), then delete them and the AXUtilities.h include from RenderObjectPaint.cpp.
- **Explicit manifest (first task step 4).** docs/cut/G7-paintcompose-sources.txt still uses `paint/g5/*` and `paint/compose/*` untagged. With the crates now the source of truth it becomes the file list of crates/paintcompose when the crate is created. That list must name paint/g5/*/*Paint.cpp and b2/BorderShapePaint.cpp; leave out *Style.cpp (stylecompose), *StageRegistration.cpp and p0/ (the composition root) and b2/RenderBoxModelPlumbing.cpp (a test); include paint/compose/PaintCompositingClient.h in the core and tag paint/compose/IntegratedCompositing.* `compositing`.
- **Crate scaffold (first task step 5), `installPaintcomposeFamilies` and the C ABI.** Not started: the brief for this step is to create the crate only when its lower crates exist. Without them it would be an empty crate.
- **CompositingHost (debug overlay, scrolling coordinator, main-frame facts).** For the `compositing` feature only. The page reaches left in RenderLayerCompositor.cpp and RenderLayerBacking.cpp are all inside platform conditions (`PLATFORM(IOS_FAMILY)`, `ENABLE(INTERACTION_REGIONS_IN_EVENT_REGION)`, and the media layer rehosting under `ENABLE(VIDEO)` with `ENABLE(GPU_PROCESS)`). The interface needs an implementation in pagerun's files, so it goes with the `compositing` feature work (OVL, AN).
- **Settings, accelerated animations and page overlays, the remaining paint bodies:** unchanged, as the sections above say.
- **Checks that need the whole engine build**, which this step was not allowed to run: the six integrated Margen targets, scripts/check-quick.sh and the full reftest tier (this touches painting). One behaviour to watch: `RenderView::compositor()` now stops with a capability assertion in a tree that has no compositing client. Every tool that builds pages calls `composeEngine()` first through `Margen::Engine`, so none should reach it.
- **Review:** paint/g5/{a1,a2,b1,b2,v} belong to merged G5 packages, so G5 should review those edits.

## Dependencies to cut

### The core paint families call the concrete compositor and backing directly, so without the `compositing` feature the GPU set (GraphicsLayer.h is pixpaint-gpu in G6-paint-sources.txt:190) gets linked in

**Evidence.** paint/g5/a2/RenderElementPaint.cpp:475-516 (compositor().supportsFixedRootBackgroundCompositing, layer()->backing()->startAnimation/animationPaused/animationFinished/suspendAnimations, compositor().hasAcceleratedCompositing); paint/g5/b1/RenderBoxPaint.cpp:734,739 (compositor().rootLayerConfigurationChanged/rootOrBodyStyleChanged); paint/g5/b2/RenderBoxModelPaint.cpp:158 (rootLayer->backing()->backgroundLayerPaintsFixedRootBackground); paint/g5/v/FrameViewPaint.cpp:50-51,58,89-99,178,203,402 (RenderLayerBacking.h, RenderLayerCompositor.h, TiledBacking.h, compositor() delegations, backing()->paintsIntoWindow, host().tiledBacking())

**Cut.** Split each family into a core paint client and a compositing client. The core bodies go through rendering/stage/RenderCompositingClient (P0b: add supportsFixedRootBackgroundCompositing, hasAcceleratedCompositing, backgroundLayerPaintsFixedRootBackground, rootLayerConfigurationChanged, rootOrBodyStyleChanged, rootBackgroundColorOrTransparencyChanged, the animation start/pause/finish/suspend hooks, and the repaint-tracking calls). The current calls into RenderLayerCompositor/RenderLayerBacking move to paint/g5/<pkg>/*Compositing.cpp, tagged `compositing`. When no compositing client is installed, the answers are those of RenderLayerCompositor with acceleratedCompositing off; Engine.cpp:153 sets setAcceleratedCompositingEnabled(false), so Margen output does not change. Confirm with the full reftest tier.

### Debug-only dumps of the accessibility tree and graphics-layer tree inside a paint body

**Evidence.** paint/g5/a1/RenderObjectPaint.cpp:33 #include "AXUtilities.h" (accessibility/), :458 dumpAccessibilityTreeToStderr, :470 showGraphicsLayerTreeForCompositor, all under ENABLE(TREE_DEBUGGING); :42 GraphicsLayer.h, :251 GraphicsLayer::ShouldClipToLayer in repaint

**Cut.** Move printAccessibilityTreeForLiveDocuments to axtree, or have it registered through AccessibilityLayer. Move printGraphicsLayerTreeForLiveDocuments to the compositing module. Replace the GraphicsLayer::ShouldClipToLayer argument with a rendering-level enum and call setBackingNeedsRepaintInRect through RenderCompositingClient.

### Stray GPU include in a pure painter

**Evidence.** rendering/InlineBoxPainter.cpp:33 #include "GraphicsLayer.h" (no GraphicsLayer symbol is used in the file)

**Cut.** Delete the include. If something it pulled in transitively is needed, include that header directly.

### A stage registrar puts layout, paint and style installers in one TU, which ties paintcompose to boxlayout and stylecompose

**Evidence.** paint/g5/v/FrameViewStageRegistration.cpp (installFrameViewLayoutFamily + installFrameViewPaintFamily + installFrameViewStyleFamily); paint/g5/b1/RenderBoxStageRegistration.cpp (layout + paint); same for a1/a2/b2; paint/g5/p0/G5IntegratedStageRegistration.cpp

**Cut.** Leave the *StageRegistration.cpp TUs and G5IntegratedStageRegistration out of the paintcompose manifest; they belong to margen's composition root (Source/Margen/MargenComposition.cpp, slot 'G5 stage attach'). paintcompose exports one `installPaintcomposeFamilies(RenderStageServices&)` that installs only the *PaintFamily installers, plus a C ABI `paintcompose_attach(document)` for independent users.

### The draft manifest pattern `paint/g5/*` takes in TUs that are not paint

**Evidence.** paint/g5/a2/RenderElementStyle.cpp and paint/g5/v/FrameViewStyle.cpp are compose-stage style adapters (their header says the compose stage is G4). paint/g5/b2/RenderBoxModelPlumbing.cpp includes margen/margen.h, LocalFrame.h and Page.h, and docs/cut/g5/b2-wiring.txt:14 builds it into margen_g5_plumbing

**Cut.** Replace the pattern with an explicit `paint/g5/*/*Paint.cpp` plus named files. Assign *Style.cpp to stylecompose, *StageRegistration.cpp and p0/ to the crate that installs the stages (the G7 design gave them to the dropped `margen` facade; with no facade, the top crate that composes the layers, today `pagerun`), and *Plumbing.cpp to the integration tests. g7-partition.py must then report 0 multiply owned TUs.

### The InteractionRegion debug overlay in backing paint reaches the page runtime

**Evidence.** rendering/RenderLayerBacking.cpp:44 #include "DebugPageOverlays.h" (page/), :4359 DebugPageOverlays::shouldPaintOverlayIntoLayerForRegionType(renderer().page(), ...); RenderLayerCompositor.cpp:551 page().chrome().client(), :864 frameView().frame(), :4538 page().localMainFrame()

**Cut.** Under `compositing`: route these through a CompositingHost interface (dom/ or rendering/stage level) that pagerun implements: a debug-overlay query, a scrolling-coordinator client and the main-frame facts. The compositing module then includes no page/ header.

### Painters read the generated WebCore::Settings, whose creation is pinned to Page

**Evidence.** rendering/BackgroundPainter.cpp:258,555-557,664; TextPaintStyle.cpp:101,127; TextBoxPainter.cpp:55,702; FrameViewPaint.cpp:56. These read document().settings(), the same symbol family as the domtree link failure WebCore::Settings::create(Page*)

**Cut.** No paintcompose-local change. Use the domtree team's fix (settings values held at document level without Page). paintcompose tests must link with no Settings::create(Page*) in the closure.

### Accelerated-animation construction and page-overlay layers are still in G3/pagerun files (S12, S7)

**Evidence.** animation/KeyframeEffect.cpp:55,1850 GraphicsLayerAnimation; page/PageOverlayController.h:42 `: public GraphicsLayerClient`; page/PageOverlayLayers.h does not exist

**Cut.** As in the design, packages AN (AcceleratedAnimationFactory registered by the composition root, implemented in paint/compose under `compositing`) and OVL (PageOverlayLayers factory, PageOverlayCompositing.cpp). Both are feature-gated, so the default crate does not wait for them; only `--features compositing` isolation does.

### Most renderer paint bodies are still in mixed rendertree/boxlayout files

**Evidence.** ~140 `Render*::paint*` definitions in 48 files under rendering/ and rendering/svg (for example RenderLayer.cpp:3224-4433 paint/paintLayer*/paintList/paint*ForFragments, RenderLayerSVGAdditions.cpp:83-707, RenderBlock.cpp:1079, RenderTheme.cpp:869-2439)

**Cut.** No new cut: each open G5 source package (H, I1, I2, T, G, F, M, C1, C2, E, S1A/B/C, S2A/B, L3, D, Q, U, B3, B4) moves its paint bodies to paint/g5/<pkg>/ behind RenderPaintClient. This is the main blocker of X-PC.

## Ready to start

No.

### Waits for

- G5 N1 (rendertree crate) and N2 (boxlayout crate), which themselves wait for 22 open G5 source packages plus R
- G5 H, Q, V follow-up: RenderLayer::m_backing / RenderView::m_compositor become opaque attachments (G5 D3), needed for the compositing split
- G6 paintlist, textshape and imgcodec crates (G6 Z); pixpaint only as a test dev-dependency
- G4 cssstyle crate and G2 resload crate (MemoryCache::currentPaintTimeStamp, CachedImage drawing)
- the domtree link fix for WebCore::Settings::create(Page*) and the other upper symbols (the other team)
- G7 SK (shim/C ABI) and LFV (paint/compose driver entry); OVL and AN only for the `compositing` feature
- a configured whole-engine CMake build dir (old build container) for extract-native.py vendoring

## First task

Goal: make paintcompose's source set separable today, before its lower crates exist. Do three things: (1) split the core paint families from the compositor and backing; (2) remove the accessibility and GPU includes from paint bodies; (3) correct the manifest so the eventual extraction (X-PC) vendors only paint code. Also give the crate a real Rust/C ABI scaffold that builds and tests on its own.

Context: read CLAUDE.md, docs/cut/WORKFLOW.md, docs/cut/G7-design.md (D4, S7, S11, S12, L1, 5.3), docs/cut/G5-design.md D2/D3 and the B2 notes (lines 216-228), and docs/cut/g5/{a1,a2,b1,b2,v}-results.md. Paths are relative to webkit/Source/WebCore.

Steps:
1. P0b commit on rendering/stage/RenderCompositingClient.h. Add pure-virtual operations for every compositor or backing call currently made from paint bodies: supportsFixedRootBackgroundCompositing, hasAcceleratedCompositing, backgroundLayerPaintsFixedRootBackground(const RenderLayer&), rootLayerConfigurationChanged, rootOrBodyStyleChanged(RenderElement&, const RenderStyle*), rootBackgroundColorOrTransparencyChanged, startAnimation, animationPaused, animationFinished, transformRelatedPropertyDidChange, suspendAnimations, setBackingNeedsRepaintInRect, and the repaint-tracking set used by FrameViewPaint.cpp:89-99. Use forward-declared types only (G1 D11).
2. Move the concrete calls in paint/g5/a2/RenderElementPaint.cpp:475-516, b1/RenderBoxPaint.cpp:734-739, b2/RenderBoxModelPaint.cpp:158 and v/FrameViewPaint.cpp:50-51,58,89-99,178,203,402 into new paint/g5/<pkg>/<Family>Compositing.cpp files that implement RenderCompositingClient. The core bodies call the client when it is installed. When it is not, they return exactly what RenderLayerCompositor returns with acceleratedCompositing disabled (Engine.cpp:153), and you must write that rule down per operation. Install the compositing client from the integrated registrars so the integrated engine keeps today's behaviour.
3. In paint/g5/a1/RenderObjectPaint.cpp, remove #include "AXUtilities.h". Move printAccessibilityTreeForLiveDocuments into accessibility/ (axtree) and printGraphicsLayerTreeForLiveDocuments into the compositing file, both still under ENABLE(TREE_DEBUGGING). Replace GraphicsLayer::ShouldClipToLayer at :251 with a rendering-level enum passed through the client. Delete the unused GraphicsLayer.h include in rendering/InlineBoxPainter.cpp:33.
4. Rewrite docs/cut/G7-paintcompose-sources.txt as explicit entries: the paint/g5/*/*Paint.cpp bodies and BorderShapePaint.cpp; the existing painters; the G6-reserved render-typed paint files from docs/cut/G5-ownership.tsv owner G6 (GlyphDisplayListCache*, ImageQualityController*, RenderLayerFilters*, CSSFilterRenderer*, ContentfulPaintChecker*, StyledMarkedText*, LayerAncestorClippingStack*, RenderScrollbarTheme*, TransformPaintScope.h; RenderLayerBackingSVGAdditions.cpp and RenderViewTransitionCapture* tagged compositing). Flag MarkedText, PaintPhase.h, RegionContext and AccessibilityRegionContext as decisions for the lead. Move *Style.cpp to the stylecompose manifest and *StageRegistration.cpp plus p0/ to the margen manifest. Exclude b2/RenderBoxModelPlumbing.cpp (test TU).
5. crates/paintcompose: add Cargo features `compositing` (off by default), plus shim/paintcompose.h and src/lib.rs. They declare the C ABI from G7 SK: paintcompose_paint_document(render_view*, ctx*, x, y, w, h, flags) -> status, paintcompose_attach(document*), and drop functions, with opaque handles and no WebKit type in Rust. Also a safe Rust wrapper: PaintFlags bitflags mapped 1:1 to PaintBehavior, a Status enum and handle types implementing Drop. Leave native vendoring as TODO(X-PC) because the rendertree, boxlayout and paintlist crates do not exist. Unit tests cover the flag mapping, the status conversions and the ABI header compiling with the engine flags (scripts/syntax-check.sh, run in the build container).

Done criteria:
- `margen-build paintcompose` passes, with the new Rust tests included.
- `margen-build cssparse htmlparse margen-wtf` is unchanged.
- The six integrated Margen targets build, and scripts/check-quick.sh is GREEN. The full tier runs because this touches painting, and the golden lists do not change.
- `scripts/g7-includes.py --report-only` shows paintcompose GPU and axtree violations from these TUs at 0, and the total paintcompose count goes down, never up. g7-partition.py shows 0 multiply owned TUs.
- `nm` of the objects built from the core paint/g5 TUs shows no RenderLayerBacking:: or RenderLayerCompositor:: references.
- No test, golden list, tolerance or check script is weakened.
- Because paint/g5/{a1,a2,b1,b2,v} files belong to merged G5 packages, the PR names G5 as reviewer of those edits.

## Tests to add

- crates/paintcompose/tests/attach.rs: a markdom document is laid out through rendertree and boxlayout with no paint family installed, and paintcompose_paint_document returns a capability error; LocalFrameViewBase.cpp:1036 RELEASE_ASSERTs instead, and the C ABI must turn that into an error. After paintcompose_attach the same call succeeds. Detach then drop frees everything (leak-check with an ASan job if one is available).
- crates/paintcompose/tests/display_list.rs: for each tests/samples/*.html (hello, forms, ...), paint into paintlist's DisplayList::RecorderImpl and compare the display-list text dump with a golden dump produced once from the integrated engine (tests/golden/paintcompose/*.txt). No pixpaint is linked.
- crates/paintcompose/tests/png_parity.rs (dev-dependency pixpaint): replay the recorded list into pixpaint's raster ImageBuffer and compare the PNG byte for byte with the integrated margen_render output for the same viewport and dpr.
- Per-family paint tests (background or border-radius, outline, text decoration, inline box, ellipsis, nine-piece image, SVG text) built from tiny HTML fragments. Each asserts the expected item kinds and order in the display list (fill rect, then clip, then draw glyphs), so the paint-phase order is checked.
- tests/no_compositing.rs: in a build without `compositing`, `nm` on the test binary finds no GraphicsLayer, RenderLayerBacking or RenderLayerCompositor symbol (pattern from scripts/check-isolation.sh). A position:fixed root background and a will-change:transform element paint the same as the integrated engine with acceleratedCompositing off.
- Feature test `--features compositing`: a document with a transform animation creates a backing through the installed factory, and isolation allows GPU symbols only in this build.
- Isolation: scripts/check-isolation.sh paintcompose with the G7-design 5.3 regex (pagerun set | AX set | GraphicsContextSkia|ImageBufferSkia|PathSkia|Sk[A-Z]) and deps rendertree boxlayout paintlist textshape imgcodec, with and without compositing; g7-partition.py shows 0 duplicate TUs against rendertree/boxlayout/stylecompose.

## Files outside the crate that change

- webkit/Source/WebCore/paint/g5/a1/RenderObjectPaint.cpp (remove the AXUtilities.h/GraphicsLayer.h dependencies and move the TREE_DEBUGGING dumps)
- webkit/Source/WebCore/paint/g5/a2/RenderElementPaint.cpp (move the compositor/backing calls to the compositing client)
- webkit/Source/WebCore/paint/g5/b1/RenderBoxPaint.cpp (compositor().rootLayerConfigurationChanged/rootOrBodyStyleChanged)
- webkit/Source/WebCore/paint/g5/b2/RenderBoxModelPaint.cpp (backing()->backgroundLayerPaintsFixedRootBackground)
- webkit/Source/WebCore/paint/g5/v/FrameViewPaint.cpp (RenderLayerBacking.h/RenderLayerCompositor.h/TiledBacking.h)
- new webkit/Source/WebCore/paint/g5/{a2,b1,b2,v}/*Compositing.cpp (compositing-tagged halves)
- webkit/Source/WebCore/rendering/stage/RenderCompositingClient.h (P0b: the extra operations listed in the first coupling)
- webkit/Source/WebCore/rendering/InlineBoxPainter.cpp (drop the GraphicsLayer.h include)
- webkit/Source/WebCore/rendering/RenderLayerBacking.cpp, rendering/RenderLayerCompositor.cpp (CompositingHost instead of page()/DebugPageOverlays, compositing feature only)
- new webkit/Source/WebCore/paint/compose/DocumentPainter.{h,cpp} (thin entry over LocalFrameViewBase::paintContents)
- webkit/Source/WebCore/page/LocalFrameView.cpp (LFV: call DocumentPainter, keep scrollbars, overlays and paint timing)
- webkit/Source/Margen/MargenComposition.cpp (installer slot for the paint families and the compositing factories)
- webkit/Source/Margen/CMakeLists.txt and WebCore Sources.txt/Headers.cmake (additions only, in a P0b wiring commit)
- docs/cut/G7-paintcompose-sources.txt (explicit list instead of `paint/g5/*`; add the G6-reserved render-typed paint files)
- docs/cut/G7-stylecompose-sources.txt and docs/cut/G7-margen-sources.txt (claim paint/g5/*/*Style.cpp and *StageRegistration.cpp, p0/)
- new scripts/native/paintcompose.{flags,sources}
- scripts/vendor-crates.sh (add paintcompose, lead-owned)
- tests/golden/paintcompose/*.txt (new display-list goldens)

## Risks

- Overlap with stylecompose: paint/g5 also holds compose-stage style adapters (a2/RenderElementStyle.cpp, v/FrameViewStyle.cpp), and the draft pattern `paint/g5/*` would claim them for paintcompose.
- Overlap with margen: the *StageRegistration.cpp TUs install layout, paint and style together. They belong to the composition root; if they stay in paintcompose, the crate links boxlayout and stylecompose installers.
- Overlap with G6 (pixpaint, paintlist): G6 owns the painter files and 62 render-typed paint files (G5-ownership.tsv) but lists none of them under rendering/ in G6-paint-sources.txt. Without one manifest owner they either stay in nobody's crate or get vendored twice.
- Overlap with pagerun and docshot: LocalFrameView::paint (scrollbars, overlays, paint timing) stays in pagerun, and docshot snapshots paint too. Both must call paintcompose's entry rather than vendor FrameViewPaint.
- Overlap with rendertree: PaintInfo, PaintPhase, RegionContext and MarkedText are named by rendertree's forwarding members. rendertree may only forward-declare them; if it needs PaintPhase enums by value, those headers have to sit lower, and paintcompose cannot own them.
- Making the compositor optional can change output: RenderLayerCompositor still runs logic with acceleratedCompositing off (fixed-root-background, repaint tracking, rootBackgroundColorOrTransparencyChanged). Every 'absent client' answer needs full-tier reftest evidence.
- Ownership friction: the files to edit (paint/g5/{a1,a2,b1,b2,v}) belong to G5 packages that have merged; under G5 rules only R may touch them after merge, and only to rename. Edits need a G5 follow-up owner or a lead decision.
- Schedule: X-PC is about the last crate that can become real. It needs rendertree, boxlayout, cssstyle, resload, paintlist, textshape and imgcodec, none of which exist. About 140 paint definitions in 48 mixed render files still have to move through 22 open G5 packages.
- The Settings::create(Page*) link failure in domtree affects every painter that reads document().settings(). paintcompose test binaries will fail to link the same way until it is fixed.
- Vendoring with extract-native.py needs the configured whole-engine build dir, which exists only on the old build container. Without it no native/ can be generated.

## Size

About 30 hours; about 90 C++ files.
