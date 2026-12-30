# Plan: `stylecompose`

> Written on 2026-12-16 from the state of the tree at that time; line numbers refer to that tree. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence. In particular: there is no `margen` facade, `hostbridge`, `pageview` or `margen-tools` crate (where this plan gives them files or work, that goes to the crate that uses it, and each crate defines its own small host interface); `platsupport` content goes into `margen-wtf`; and the branch `rust-workspace` is now `main`. Effort estimates are rough working hours.

## Status 2026-12-22 (package stylecompose-2, second attempt): the crate builds and runs on its own

Steps 2 and 3 of "Order from here" in the next section are done. `cargo build -p stylecompose` compiles every file in `native/sources.txt`, [unclaimed-headers.tsv](../../crates/stylecompose/unclaimed-headers.tsv) is empty, and `stylecompose::Composer` runs the composer on one document from Rust. The crate's tests count what an update does and compare the updated tree with a new document's. The decisions are in [DECISIONS.md](../DECISIONS.md), "stylecompose builds on its own", and the limits in [STUBS.md](../STUBS.md), "stylecompose part 2".

**Next:**

1. `Layout` on the `Window` is there (2026-12-22). Next, the `margen` crate attaches a composer to the document of a window that runs it.
2. The view half of `DocumentUpdateDriver.cpp` moves to `pagerun` (step 2 of the older order below).
3. The first-letter, marker, counter, white space, float and anonymous table cases in STUBS.md: done on 2026-12-29 (package rendertree-complete), in `rendertree`'s tree builder.

## Status 2026-12-22 (package stylecompose-2, first attempt): part 2 waits for `rendertree`'s own build

Part 2 was to be steps 3 and 4 of "Order from here" below: the crate's build script and dependencies, its registration as the document update driver, and a Rust API reached through the `Window`, with the update behaviour tested in Rust. It assumed that rendertree version 1 would build the renderers on its own. It does not: rendertree v1 moved the renderer classes into `crates/rendertree`, but that crate's own build compiles only the stage contract, because the renderer files still include 46 headers that no crate owns and 23 headers of `boxlayout` and `paintlist` ([STUBS.md](../STUBS.md), "rendertree v1"). The composer cannot link without the renderers' code, so part 2 is blocked, and none of it was built in a partial or placeholder form ([STUBS.md](../STUBS.md), "stylecompose part 2").

**Done:** the 25 rows of [unclaimed-headers.tsv](../../crates/stylecompose/unclaimed-headers.tsv) whose headers `rendertree` took are deleted (38 headers became 13); the crate's documents say what the build waits for now.

**Decided, for when it can be built:** the composer is not an engine of its own in a window's `engines` list. A window that runs `Layout` needs a render tree kept in step with its document, so the `margen` crate (above every layer) depends on `stylecompose` and registers the composer as that document's update driver; a window with `Style` only keeps `cssstyle`'s renderer-free driver. The crate's own Rust API is that registration and what tests need to count the work of an update; programs reach the composer through the `Window` and the web's API only.

**Not done, deliberately:** a build script that compiles a few composer files without linking them. It would test nothing the boundary test does not already check, and it would add the build time of `domtree`, `cssstyle` and `rendertree` to every build of this crate for no use.

**Order from here** (replaces steps 1 to 4 below):

1. **Done (rendertree v2, 2026-12-22):** `rendertree` builds its renderers on its own; its two header lists are empty, and 8 of the 13 headers below have an owner with it. 5 are left: `AppHighlightStorage.h`, `ContentfulPaintChecker.h`, `RenderLayerCompositor.h`, `TextIterator.h` and `StyleQueryFactsAdapter.h`.
2. Owners for the 13 headers this crate still waits for, or the includes cut. The render tree's own adapters (`StyleableRenderAdapter.h`, `G4AnchorGeometry.h`, `StyleQueryFactsAdapter.h`, `StyleRenderValueOverloads.h`) and the view-transition renderers belong below the composer. The update driver's view half (`ScrollAnimator.h`, `AppHighlightStorage.h`, `TextIterator.h`, `ContentfulPaintChecker.h`, `RenderLayerCompositor.h`) leaves the composer with the cut "DocumentUpdateDriver is a fat interface" (step 2 of the older order below). `PositionedLayoutConstraints.h` and `RenderLayoutState.h` are layout's: if they go to `boxlayout`, the composer's includes of them must be cut, because the composer does not depend on the layout engine.
3. This crate's build, dependencies and registration, as step 3 below.
4. `Layout` on the `Window` (`boxlayout` part 2, [plans/boxlayout.md](boxlayout.md)), then the `margen` crate registers the composer for windows that run it, and this crate's tests check through the `Window` in Rust what `margen_stylecompose_plumbing` checks on the whole engine.

## Status 2026-12-22 (package stylecompose): the crate exists and owns the composer; it links on its own after rendertree version 1

The crate `crates/stylecompose` exists. It owns the composer's 31 files (15 translation units, about 9,100 lines), moved with `git mv` from `webkit/Source/WebCore/stylecompose` to the same paths under `crates/stylecompose/native`, with their records. The decision is in [DECISIONS.md](../DECISIONS.md), "2026-12-22: stylecompose is a crate now"; it replaces the first point of the decision of 2026-12-18 below (no crate before the renderers) and keeps the rest.

What changed since 2026-12-18 is how the code is built and tested. The crates are the source of truth, `webkit/` holds only code no crate has claimed, and the engine job, which every change must keep green, builds every crate's files with the rest of the engine and tests the result. So the composer is compiled and tested from its crate today, and what waits for the renderers is only the crate's own Cargo build.

**What works** (the brief: WebKit's own `Style::TreeResolver`, `RenderTreeUpdater` and invalidation, no Stylo; a change restyles only what changed and updates the render tree):

- On the whole engine, all of it. The crate's engine test, `native/Source/Margen/stylecompose_plumbing.cpp`, changes a page through the web's own calls (`classList`, `setAttribute`, `textContent`, `appendChild`, `remove`, `insertRule`, `deleteRule`, `<style>` text) and reads `getBoundingClientRect()` after each: the next read has the new geometry. On a list of 200 elements it counts the work: a one-element change gives a style update of one element with all renderers kept; a class no rule reads starts no style pass; `display: none` removes one renderer; a class read by a descendant selector restyles its three matches and not the 197 other children; an inherited property restyles all of them in place. The parts are checked one by one by the existing programs `margen_g4_p3_plumbing` (invalidation), `margen_g4_p5_plumbing` (used values), `margen_g4_p9_plumbing` (transitions and animations started by a style change) and `margen_g4_p11_plumbing` (the pipeline, generated content, interleaved layout).
- In the crate alone, its boundary ([tests/boundary.rs](../../crates/stylecompose/tests/boundary.rs), 5 tests): every file recorded once; no other crate includes a composer header or names `StyleCompose::` in code; the composer includes only its own headers, headers of the crates below it (not `boxlayout`), and the headers listed in [unclaimed-headers.tsv](../../crates/stylecompose/unclaimed-headers.tsv).

**What does not work yet**, with the reason ([STUBS.md](../STUBS.md), "stylecompose (2026-12-22)"):

- `cargo build -p stylecompose` compiles none of the C++, and the crate has no Rust API. The composer's includes reach 38 headers that no crate owns: 36 are renderer and render tree builder headers under `rendering/`, one is `platform/ScrollAnimator.h`, one `Modules/highlight/AppHighlightStorage.h`. Linking needs the renderer classes themselves (289 `.cpp` under `rendering/`, of which the G5 packages are splitting the layout and paint halves off).
- A program built from the crates is therefore live in the correct but not the incremental way: `cssstyle`'s renderer-free driver resolves style when it is read and drops what it cached when the document changes, and `boxlayout` lays the document out anew on each call. WebKit's invalidation cannot be used without a render tree: `Node::invalidateStyle` returns at once unless the document has a living render tree.

**Order from here**:

1. `rendertree` version 1 ([plans/rendertree.md](rendertree.md)): the renderer classes after the G5 family splits, the render tree builder, the element renderer factory, `RenderTreeTeardown`. Each header it takes leaves `unclaimed-headers.tsv`; the boundary test prints the rows that can go.
2. The three boundary cuts under "Remaining" in the status of 2026-12-18, which are still open and are in `webkit/` files: `RenderDocumentExtension` owning the composer's driver and pending update; the update driver's view half (hit testing, caret from a point, event regions, scroll animations, page boxes), which goes to `pagerun`; `rendering/editing/EditingStyle.cpp` using the used-value extractor.
3. This crate's build: a `build.rs` like `animtimeline`'s over `native/sources.txt`; dependencies `rendertree`, `animtimeline`, `cssstyle`; registration as the document update driver in place of `cssstyle`'s renderer-free one; then the Rust API and the tests of "Tests to add" (render tree shape, incremental updates counted through the API, parity with the renderer-free driver).
4. The `Window`'s liveness goes through this crate from then on: a change is recorded, and `get_bounding_client_rect` updates style, render tree and layout for what changed.

**Landed with this package, in files it does not own** (prepared and measured on the branch, applied at the merge):

- `webkit/Source/Margen/CMakeLists.txt`: the target `margen_stylecompose_plumbing`, so the engine job builds and runs the crate's engine test (16 of 16 plumbing programs).
- `scripts/verify/wpt.py`, `tests/wpt/`: the reftest area "Generated content and the box tree" (`css/css-content/`, `css/css-pseudo/`, `css/css-lists/`, `css/css-display/`, `css/CSS2/generated-content/`, `css/CSS2/lists/`): 598 tests, 394 passing when it was enrolled; the subset is at 14,345 of 16,146.
- `scripts/verify/layouttests.py`, `scripts/verify/fetch-suites.sh`, `tests/layouttests/`: `fast/css-generated-content`, `fast/lists` and `fast/dynamic`: 34 comparisons, 23 passing (all 18 reftests of `fast/dynamic` use scripts and are recorded as excluded); the suite is at 926 of 1,108.
- `scripts/size-budget.tsv`, `docs/SIZE.md`: the crate's row (5,550 bytes measured, limit 21,934).
- `docs/ARCHITECTURE.md`: the layer table's row for `stylecompose` and the crate count.

**Done in this package**: the move and the records; the crate with its boundary test and the list of unclaimed headers; the engine test; four branches of ports Margen does not build removed from the composer (iOS device motion includes, the Mac accessibility call after render tree creation, the Cocoa include and the iOS Mail tree depth), so the crate starts at zero in the core-portability ratchet (`scripts/check-core-portable.py`); the documents. Checks, on the branch rebased onto `main` after #152: `margen-build stylecompose` green (5 tests); the engine job green with no regression against the baselines (16 plumbing programs, 29 feature tests, 14,345 of 16,146 web-platform-tests, 926 of 1,108 LayoutTests); `check-one-owner` (2,133 translation units in 19 crates), `check-ffi`, `check-doc-links` and `check-core-portable` pass. The last one reports nothing for `stylecompose`: the crate adds no row to the ratchet's baseline.

## Status 2026-12-18 (package stylecompose-crate): the crate waits for renderers; second cut set

The crate is still not created, and creating it is not the next step: first the render tree must have its renderers (rendertree version 1). The decision and its reasons are in [DECISIONS.md](../DECISIONS.md), "The style composer becomes a crate after the render tree has renderers". In short:

- **Every part of the composer works on renderers.** Of its 17 source files, only `G4StyleServices.cpp`, `StylePipelineUpdate.cpp` and `StyleComputedStyleServices.cpp` name no renderer, and the last one calls the used-value extractor, which reads renderers (32 references). The tree resolver reads each element's previous style from its renderer (`renderOrDisplayContentsStyle`), so without renderers every pass would see every element as new, and it places anchor-positioned boxes through `RenderBox` geometry (`StyleableRenderAdapter`, `G4AnchorGeometry`, `PositionedLayoutConstraints`). The style service adapters (`StyleResolverInputsAdapter`, `StyleScopeInvalidationAdapter`, `StyleAnchorSessionAdapter`, `StyleResolutionSessionAssembly`) are the render tree's implementations of `cssstyle`'s interfaces, whose renderer-free defaults `cssstyle` already uses. The render tree updater constructs renderers. A composer without renderers would be a second renderer-free style driver next to `cssstyle`'s, with nowhere to keep the styles it resolves.
- **The renderers cannot be linked yet.** `rendertree` holds only the stage contract (v0). The renderer classes are whole files in `webkit/Source/WebCore/rendering` (284 `.cpp`), with their layout and painting in the same classes: `RenderBox::layout()` is defined in `rendering/RenderBox.cpp`, `RenderBlockFlow.cpp` drives inline layout through `LayoutIntegration::LineLayout` (37 references; `layout/integration`, which runs `boxlayout`'s formatting contexts), 43 `rendering/*.cpp` draw with `GraphicsContext`, and `RenderLayer` reaches compositing (`GraphicsLayer`, `RenderLayerBacking`, `RenderLayerCompositor`). Every renderer's virtual function table names those functions, so linking one renderer links layout, painting, the graphics context and its Skia backend (`webkit/Source/WebCore/platform/graphics`, no crate yet), compositing and the scroll classes (`ScrollableArea`, `ScrollView`, `Scrollbar`, `ScrollbarTheme`, `ScrollAnimator`, in `webkit/Source/WebCore/platform`, no crate yet). The element renderer factory creates every renderer kind, so the updater needs all of them.

**The order**, recorded so that the next packages follow it:

1. The rest of the composer's boundary (below, "Remaining"), so that the render tree holds nothing of the composer.
2. A lead decision on how renderer classes reach layout and painting: either the renderer families are split first (the G5 family packages: layout halves to `boxlayout` and paint halves to `paintcompose`, called through `RenderLayoutClient` and `RenderPaintClient`, so that `rendertree` links on its own), or `rendertree` version 1 takes the renderer files whole and depends on `boxlayout`'s layout core and on `paintlist`, and the halves move up later. The second changes the layer table (`boxlayout`'s core would sit below `rendertree`).
3. `paintlist` (the graphics context, images, image buffers, display lists and filters), which renderers draw with in either case, and owners for the scroll classes and for compositing (behind `RenderCompositingClient`).
4. `rendertree` version 1: the renderer classes, the render tree builder and its families, the element renderer factory, `RenderTreeTeardown`, `RenderTreeBuilderGeneratedContent`, `StyleableRenderAdapter` and `StyleImageRenderer` (all already in `rendering/`), `RenderDOMServices`.
5. This crate: the "Crate task" of the follow-on list below, with the tests of "Tests to add" (render tree shape for block, inline, anonymous blocks, `display: none` and contents, `::before`/`::after`; incremental updates; transitions restarted through `animtimeline`).
6. `boxlayout` part 2 (layout boxes from the render tree), then its later parts.

**Done in this package** (each changed engine file passes the remote syntax check, `scripts/margen-vendor --syntax-check`; all 22 crates build and pass their tests with the same counts as on `main`):

- `svgdom` no longer holds a composer header. `SVGElement::colorInterpolation()` reads `color-interpolation-filters` through the DOM's style layer (`DOMStyleLayer::computedPropertyValue`, without updating layout), which the composer's computed-style services answer with the same extractor call as before. `stylecompose/StyleUsedValueExtractor.h` moved back to `webkit/Source/WebCore/stylecompose`. Without the composer the answer is that of an element without computed style ([STUBS.md](../STUBS.md), "stylecompose").
- Style image realization moved to the render tree: `stylecompose/StyleImageRenderer.{h,cpp}` and `StyleImageEffects.cpp` are now `rendering/StyleImageRenderer.{h,cpp}` and `rendering/StyleImageEffects.cpp`, class `WebCore::StyleImageRenderer` (was `StyleCompose::StyleImageRenderer`), unchanged otherwise. The style image kinds in `cssparse` and `cssstyle` name it as their friend; the 12 renderer, layout and paint callers, the event handler and the G4 P8 plumbing check use the new name.

After these, the only file below the composer (outside `stylecompose/`, `page/`, `editing/`, `loader/`, `history/`, `accessibility/` and `Source/Margen`) that includes a `stylecompose/` header or names `StyleCompose::` is `rendering/editing/EditingStyle.cpp` (11 uses of the used-value extractor). No crate includes one.

**Remaining** before the render tree can be a crate without the composer:

- `RenderDocumentExtension` (rendering) owns the composer's per-document driver and pending `Style::Update`, and its constructor, destructor, `ensure` and `renderViewOf` are defined in `stylecompose/DocumentUpdateDriver.cpp`, where the constructor binds the composer's style services. The cut is the one under "RenderDocumentExtension (rendertree) owns the compose driver" above: a `DocumentExtensionSlot::Compose` in `domtree` (with its place in the document's teardown order, before `Style`, because the pending update holds computed styles) and a way for the composer to create it.
- `DocumentUpdateDriver` still mixes composition with view work (hit testing, caret from point, event and wheel regions, scroll animations, page box, view transitions); the split into an update driver and a view driver, and the 10 `Document::` members defined in `DocumentUpdateDriver.cpp`, are as described above.
- `rendering/editing/EditingStyle.cpp`: its 11 used-value extractor uses go through `DOMStyleLayer`'s computed-value operations; it passes the extractor between functions, so it needs a careful rewrite.

## Status 2026-12-16: first cut set (branch agent/stylecompose-prep)

The crate itself is not created: it needs `cssstyle` and a full `rendertree`, which do not exist yet. Only the cuts were made. All edits are in `webkit/` (no crate owns these files yet). Each touched C++ file passed the remote syntax checker (`margen-vendor --syntax-check`, 51 files) against the tree as it was before the source flip, the last tree the checker can configure; the crates themselves are unchanged and build as on `main`.

Measured with the same grep as "Remaining upward includes" (files outside `stylecompose/`, `page/`, `editing/`, `loader/`, `history/` and `accessibility/` that include a `stylecompose/` header, counting `StyleUsedValueExtractor.h`): 42 before, 23 after. None remain in `style/`, `rendering/updating/`, `rendering/svg/`, `rendering/RenderDOMServices.cpp`, `rendering/RenderListBox.cpp` or `WebCoreStylePrefix.h`.

**Done**

- Dead includes removed (`StyleResolutionContexts.cpp`, `RenderTreeBuilderTable.h`, `RenderTreeBuilderRuby.h`, `RenderSVGDOMUpdates.cpp`, the prefix header).
- `dom/PostResolutionCallbackScope.h` replaces `Style::PostResolutionCallbackDisabler` in `Editor`, `FrameSelection`, `CachedFrame`, `FrameLoader` and `RenderListBox`.
- getComputedStyle() goes through `StyleComputedValueProvider` (declared in `style/StyleDOMServices.h`, implemented in `stylecompose/StyleComputedStyleServices.cpp`, which replaces `style/StyleDOMServices+ComputedStyle.cpp`). `StyleSVGDOMServices` and `RenderViewTransition` use it. `style/StyleExtractor.{h,cpp}` are deleted.
- `StyleCompose::registerUpdateDriver()` and `registerComputedStyleServices()` are called from `Margen::composeEngine()`; `registerRenderLayer()` no longer registers the driver.
- Teardown moved to `rendering/updating/RenderTreeTeardown.{h,cpp}`, generated-content renderer creation to `rendering/updating/RenderTreeBuilderGeneratedContent.{h,cpp}`, and `StyleableRenderAdapter` to `rendering/` (namespace `WebCore`). The decisions behind these are in [DECISIONS.md](../DECISIONS.md) (2026-12-16, "how the style composer's lower layers reach it").

**Remaining, and why**

- `svg/SVGElement.cpp` (now in the `svgdom` crate) still calls `StyleUsedValueExtractor`, so `svgdom` still holds `stylecompose/StyleUsedValueExtractor.h`. The fix (`DOMLayerRegistry::style().computedPropertyValue(target, CSSPropertyColorInterpolationFilters, ComputedStyleLayout::No, ComputedStyleValueType::Resolved)`) is in a file this work item does not own; after it, the header can move back to the composer.
- `StyleImageRenderer` (12 lower files): moving it into the render tree needs the friend declarations in `style/values/images/kinds/*.h` (style layer) changed in the same step. Left for the render tree work, together with `StyleImageEffects.cpp`.
- `StyleAnimationCoordinator` (5 animation files, 4 rendering files, 1 paint file): waits for the owner of `animation/` (a parallel work item is making it a crate). The read-only queries (`hasRunningAcceleratedAnimations`, `isRunningAcceleratedTransformRelatedAnimation`, `computeAnimationExtent`, `computeAnimatedStyle`) should then be answered by that crate's interface.
- `StyleUsedValueExtractor` in `rendering/editing/EditingStyle.cpp` (11 uses), `animation/KeyframeEffect.cpp` and `animation/WebAnimation.cpp`: these should use the `DOMStyleLayer` computed-value operations; `EditingStyle` passes the extractor between functions and needs a careful rewrite.
- Set 3 (split `DocumentUpdateDriver` into update and view drivers, `RenderDocumentExtension`'s definitions into the render tree, `DocumentExtensionSlot::Compose`): needs `dom/` edits in the `domtree` crate and a `pagerun` home for the view half.
- The include boundary check (`scripts/g7-includes.py`) and the manifests in `docs/cut/` were not updated: both are outside this work item.

## Purpose

Owns style composition: Style::TreeResolver, Style::Update, the StyleCompose::StylePipeline that interleaves style resolution with render-tree updates, the RenderTreeUpdater family, the live per-document style-service adapters, and the G3 D8 DocumentUpdateDriver implementation (RenderDocumentUpdateDriver). It is the only crate allowed to see both the style engine (cssstyle) and the render tree (rendertree). Its job is to turn a domtree Document plus stylesheets into computed styles and a built or updated render tree.

## Depends on

- margen-wtf
- cssparse
- domtree
- cssstyle (does not exist yet: G4 P12)
- rendertree (does not exist yet: G5 N1)
- animtimeline (exists since 2026-12-18, first part; it owns `animation/` and `StyleAnimationCoordinator`, which moved there from `stylecompose/` and lost the `StyleCompose` namespace, so the composer's tree resolver, the render tree and paint call `WebCore::StyleAnimationCoordinator` from that crate; see [DECISIONS.md](../DECISIONS.md), "The animtimeline crate runs animations on host time")
- dev-dependency only: markdom (parse test input), boxlayout (layout parity tests)

## Where its code comes from

- webkit/Source/WebCore/stylecompose/*.cpp, *.h (18 .cpp, 19 .h, 11,601 lines; manifest: docs/cut/G4-compose-sources.txt and docs/cut/G7-stylecompose-sources.txt)
- webkit/Source/WebCore/style/StyleExtractor.{h,cpp}, StyleExtractorCustom.h (152 KB) and StyleExtractorGenerated.h. The G7 manifest assigns these to stylecompose, and only stylecompose/StyleUsedValueExtractor* includes them. StyleExtractor.cpp is an empty 127-byte TU to delete. StyleExtractorState.h stays in cssstyle because ComputedStyleSerializer.h includes it.
- webkit/Source/WebCore/style/StyleDOMServices+ComputedStyle.cpp: its 7 StyleCompose::StyleUsedValueExtractor uses make it compose code, so it should move here as a decorator of the style layer.
- New: crates/stylecompose/{build.rs, native/, shim/stylecompose_ffi.cpp, src/lib.rs, tests/} and scripts/native/stylecompose.{flags,sources}
- Leaves stylecompose, going to rendertree: stylecompose/StyleImageRenderer.{h,cpp}, StyleImageEffects.cpp, StyleableRenderAdapter.{h,cpp}, the RenderTreeUpdater::tearDown* family and GeneratedContent::{createContentRenderers, updateStyleForContentRenderers}.
- Leaves stylecompose, going to pagerun/paintcompose: the view, hit-test and interaction half of DocumentUpdateDriver.cpp (hitTest, caretPositionFromPoint, event and wheel regions, scroll animations, page box sizes, pageswap/reveal, AX regions)

## Status before this plan

All G4 source packages are merged: P1 #50, P2 #52, P3 #34, P4 #38, P5 #62, P6 #47, P7 #48, P8 #63, P9 #51, P10 #64, P11 #54, P11b #59. Together they filled webkit/Source/WebCore/stylecompose/. G4 R (relocation), G4 P12 (the cssstyle crate) and G4 Z are not merged: no merge commit exists, and crates/cssstyle does not exist.

G3 D8 put the update-driver body in stylecompose/DocumentUpdateDriver.cpp, so the G7 manifest comment "file not created yet" is stale. G3 Z2 (#61) closed domtree/markdom/svgdom, but Z36 is reopened. Due 2026-12-17, it includes the Document members defined in stylecompose/DocumentUpdateDriver.cpp: G3-design.md:1214, and lines 1646-1792 of the file define 10 Document:: members.

G5 has merged only A1 #49, A2 #53, B1 #60, B2 #65 and V #57. Its 23 other source packages, R, N1 (rendertree), N2 (boxlayout) and Z are not done.

G6 has merged only P0 (#25). The support crates gfxtypes, textshape and imgcodec, which N1/N2 depend on, do not exist.

On the G7 side, P0 #24 created the stub and the manifest. Package SK (the stylecompose_update_rendering C ABI) is not done: crates/stylecompose/src/lib.rs is a 3-line doc comment. X-SC (crate extraction) is blocked by its own preconditions: G7-packages.md:30 requires G4 R + P12, G3 Z2 and G5 N1/N2. scripts/native has no stylecompose.{flags,sources}, and scripts/vendor-crates.sh knows only margen-wtf, cssparse, htmlparse, domtree, markdom and svgdom.

Last recorded measurement (G1-design.md:1772, G7-design.md:62): the g7-includes scan reports 90 file/header violations for stylecompose, against 201 at P0. The G7 partition table, which shows 6 stylecompose TUs, is stale: there are 18 .cpp files today.

## Dependencies to cut

### Image realization lives in stylecompose but is called from rendertree, boxlayout and paint, so a lower crate depends on an upper one

**Evidence.** stylecompose/StyleImageRenderer.h is #included by rendering/{BackgroundPainter,BorderPainter,InlineBoxPainter,NinePieceImagePainter,RenderElement,RenderImageResource,RenderLayerBacking,RenderListMarker}.cpp, rendering/shapes/ShapeOutsideInfo.cpp, layout/algorithms/g5/b2/RenderBoxModelLayout.cpp, paint/g5/{a2/RenderElementPaint,b1/RenderBoxPaint}.cpp and page/EventHandler.cpp. Calls include isLoaded x9, canRender x9, imageSize x5 and hasOpaqueImage x3. Its whole API takes const RenderElement*. G5-design.md:224 records the boxlayout->StyleImageRenderer bridge as outstanding.

**Cut.** Move StyleImageRenderer.{h,cpp} and StyleImageEffects.cpp into rendertree, next to the existing rendering/style-images/G4StyleImageClient.cpp, for example as rendering/style-images/RenderStyleImage*.cpp. The class only needs Style::Image descriptors (cssstyle), RenderElement and SVG resource renderers (rendertree), CachedImage (resload) and Image/GraphicsContext (gfxtypes/paintlist). After the move, stylecompose no longer depends on the image, resload or graphics crates.

### Styleable renderer mapping called from animation, rendering and paint

**Evidence.** stylecompose/StyleableRenderAdapter.h is included by 7 animation/*.cpp, 6 rendering/*.cpp, rendering/anchors/G4AnchorGeometry.cpp, paint/g5/b2/RenderBoxModelPaint.cpp and paint/g5/v/FrameViewStyle.cpp. In lower directories there are 19 calls to StyleCompose::StyleableRenderAdapter::fromRenderer, 14 to ::renderer and 2 to ::setCapturedInViewTransition.

**Cut.** Move StyleableRenderAdapter.{h,cpp} into rendertree, for example as rendering/RenderStyleable.{h,cpp}. The bodies only map Styleable to RenderElement (fromRenderer, renderer, mayHaveNonZeroOpacity, willChangeRenderer), which is render-tree knowledge, not composition.

### Animation orchestration has a cycle with animation/ and rendering/

**Evidence.** stylecompose/StyleAnimationCoordinator.h is included by animation/{AnimationTimeline,CSSTransition,DocumentAnimationExtension,StyleOriginatedAnimation,WebAnimation}.cpp, rendering/{RenderElement,RenderLayer,RenderLayerBacking,RenderLayerCompositor}.cpp and paint/g5/b2/RenderBoxModelPaint.cpp. Calls include animationWasAdded/Removed x4 each and hasRunningAcceleratedAnimations/isRunningAcceleratedTransformRelatedAnimation x2 each. G4-transitional-entries.tsv T-P9-animation-callers marks this as an upward edge. Separately, no crate manifest owns animation/ (118 files): grep '^animation' over G3-domtree-sources.txt, G4-cssstyle-sources.txt and G7-pagerun-sources.txt returns 0.

**Cut.** (1) Fold the list management (animationWasAdded/Removed, removeStyleOriginatedAnimationFromListsForOwningElement, elementWasRemoved, cancelStyleOriginatedAnimations) into animation/DocumentAnimationExtension, as T-P9 prescribes. (2) Move the read-only accelerated queries (hasRunningAcceleratedAnimations, isRunningAcceleratedTransformRelatedAnimation, computeAnimationExtent) to a lower header backed by DOMAnimationLayer, so rendertree asks the layer registry. (3) Keep updateCSSAnimations/Transitions/ScrollTimelines/ViewTimelines, computeAnimatedStyle and applyKeyframeEffects in stylecompose. (4) Get a lead decision that gives animation/ a crate (recommended: an 'animtimeline' crate between cssstyle and stylecompose, or fold it into cssstyle).

### Used-value (computed CSSOM) extractor reached from cssstyle, svgdom and animation

**Evidence.** style/StyleExtractor.h:3 includes StyleUsedValueExtractor.h, and style/StyleExtractor.h:6 subclasses StyleCompose::StyleUsedValueExtractor. style/StyleDOMServices+ComputedStyle.cpp:22 calls it directly. style/StyleSVGDOMServices.cpp:105 does too. svg/SVGElement.cpp:708 (colorInterpolation) does too, and crates/svgdom/native/Source/WebCore/stylecompose/StyleUsedValueExtractor.h is vendored into svgdom (MODIFIED.tsv:77). It is also included by animation/{KeyframeEffect,WebAnimation}.cpp, rendering/RenderViewTransition.cpp and rendering/editing/EditingStyle.cpp.

**Cut.** Route svgdom through the existing DOMStyleLayer interface: change SVGElement::colorInterpolation to call DOMLayerRegistry::style().computedPropertyValue(target, CSSPropertyColorInterpolationFilters, ComputedStyleLayout::No, ...) (dom/DOMStyleLayer.h:144). Move StyleDOMServices+ComputedStyle.cpp, StyleSVGDOMServices::propertyValueSerialization and style/StyleExtractor* into stylecompose. There they become a decorator installed over StyleDOMServices; the hook already exists: StyleScopeInvalidationAdapter.h:22 and Source/Margen/g4_services_decorator.h. Animation and rendering callers use the same DOMStyleLayer computed-value operations. Then re-vendor svgdom so it no longer carries any stylecompose/ header.

### rendertree calls the updater and registers the compose driver

**Evidence.** rendering/RenderDOMServices.cpp:343-358 calls RenderTreeUpdater::tearDownRenderers, tearDownRenderersForShadowRootInsertion, tearDownRenderersAfterSlotChange and tearDownRenderer. rendering/RenderDOMServices.cpp:1289 calls registerDocumentUpdateDriver(), which is defined at stylecompose/DocumentUpdateDriver.cpp:1797. rendering/updating/RenderTreeBuilder{List,FormControls}.cpp call RenderTreeUpdater::GeneratedContent::createContentRenderers and updateStyleForContentRenderers. rendering/updating/RenderTreeBuilder{Table,Ruby}.h include RenderTreeUpdater.h but use nothing from it.

**Cut.** Move the teardown family (RenderTreeUpdater.cpp:696-1013: tearDown*, destroyAndCancelAnimationsForSubtree) to rendertree as rendering/updating/RenderTreeTeardown.{h,cpp}; the animation cancel goes through DOMAnimationLayer. Move createContentRenderer x4, createContentRenderers and updateStyleForContentRenderers to rendering/updating/RenderTreeBuilderGeneratedContent.cpp. Remove the two dead includes. Delete registerDocumentUpdateDriver() from registerRenderLayer(): the composition root (MargenComposition.cpp, G4 slot) calls a new StyleCompose::registerUpdateDriver() instead, and the stylecompose crate test calls it through the shim.

### RenderDocumentExtension (rendertree) owns the compose driver and Style::Update

**Evidence.** rendering/RenderDocumentExtension.h holds std::unique_ptr<RenderDocumentUpdateDriver> driver and std::unique_ptr<Style::Update> pendingRenderTreeUpdate. Its constructor, destructor, ensure() and renderViewOf() are defined in stylecompose/DocumentUpdateDriver.cpp:1770-1787, and the constructor calls StyleCompose::bindDocumentStyleServices.

**Cut.** Shrink RenderDocumentExtension to renderView and inboundViewTransitionParams, and define its constructor, destructor, ensure and renderViewOf in a rendertree TU. Add a compose extension that holds the driver and the pending update, plus a DocumentExtensionSlot::Compose entry (dom/DocumentExtension.h:23 today: Style, Render, Animation, SVG). That needs a one-line edit in domtree and a re-vendor.

### DocumentUpdateDriver is a fat interface that mixes composition with page and view work

**Evidence.** dom/DocumentUpdateDriver.h has about 55 virtuals. The implementation includes about 250 headers (DocumentUpdateDriver.cpp:1-360: ScrollAnimator, ScrollbarTheme, PlatformScreen, SleepDisabler, DeviceMotion/Orientation, HTMLDocumentParserFastPath, XMLDocumentParser, VisibleSelection, and more). Its bodies cover hitTest (1515, 1533), caretPositionFromPoint (1590), absoluteRegionForWheelEventTargets (1572), the event-region and AX-region updates (1338-1384), serviceScrollAnimations, pageSizeAndMarginsInPixels (1265) and the view-transition and pageswap Document members (1646-1764, Z36).

**Cut.** Split the interface. DocumentUpdateDriver keeps style, render-tree and layout entry points: resolveStyle, updateStyleIfNeeded*, styleForElementIgnoringPendingStylesheets, create/destroy/update render tree, text/SVG renderer updates, updateLayout*, post-resolution callbacks and needsLayout. Its implementation stays in stylecompose. A new DocumentViewDriver gets hit testing, caret-from-point, coordinate conversion, event/wheel/AX regions, scroll animations, page box, repaintView and the view-transition and pageswap members; it is implemented in pagerun or rendertree, plus paintcompose for repaint. Trim the includes to what the remaining bodies use. Move the 10 Document:: definitions out under G3 Z36.

### Layout driving pulls boxlayout into stylecompose

**Evidence.** resolveStyle calls frameView.layoutContext().interleavedLayout() (DocumentUpdateDriver.cpp:700) and updateLayout calls layoutContext->layout() (:950). LocalFrameViewLayoutContext and LocalFrameViewBase are in the rendertree manifest (docs/cut/G5-native-rendertree.sources), not boxlayout. G7-design.md:188 still lists boxlayout as a stylecompose dependency.

**Cut.** Drop boxlayout from stylecompose's [dependencies]. Layout goes only through rendertree's LocalFrameViewLayoutContext and its G5 stage client (registered by boxlayout at composition). boxlayout becomes a dev-dependency used only by the layout parity test.

### Post-resolution-callback RAII forces upper code to include the tree resolver

**Evidence.** Style::PostResolutionCallbackDisabler is declared at stylecompose/StyleTreeResolver.h:272. It is used by editing/FrameSelection.cpp:1536, editing/Editor.cpp:4057, loader/FrameLoader.cpp:2602 and history/CachedFrame.cpp:109. rendering/RenderListBox.cpp:248 uses Style::postResolutionCallbacksAreSuspended(), a rendertree-to-stylecompose edge. dom/DocumentUpdateDriver.h already exposes suspend/resume tokens.

**Cut.** Add a dom-level RAII class, dom/PostResolutionCallbackScope.h, that wraps DocumentUpdateDriver::suspendPostResolutionCallbacks/resumePostResolutionCallbacks through DOMLayerRegistry::style().updateDriver(doc). Switch the five callers to it. Keep Style::PostResolutionCallbackDisabler as a stylecompose-internal alias.

### Remaining upward includes into stylecompose headers

**Evidence.** style/StyleResolutionContexts.cpp:55 includes StyleAnchorSessionAdapter.h with no use. rendering/svg/RenderSVGDOMUpdates.cpp:59 includes StyleUpdate.h, but only SVGRendererUpdateType (already in its own header) is used. WebCoreStylePrefix.h includes StyleUpdate.h and TreeResolutionState.h. Overall, 42 lower-layer files include a stylecompose header (animation 10, rendering 21, paint 4, layout 1, style 4, svg 1, prefix 1), with 146 StyleCompose:: references in rendering/layout/paint/animation/style/svg.

**Cut.** Delete the dead includes and drop the prefix-header entries. Add a fail-closed check to scripts/g7-includes.py (or a new scripts/check-stylecompose-boundary.py): no file outside stylecompose/, page/, editing/, loader/, history/, accessibility/ and Source/Margen may include a stylecompose/ header or name StyleCompose::.

## Ready to start

No.

### Waits for

- cssstyle crate (G4 P12, after G4 R): Style::Resolver, ComputedStyle, Scope and the theme are not vendored anywhere. cssparse holds 171 style/ value TUs, not the resolver.
- rendertree crate (G5 N1): this in turn waits for G5 R, 23 more G5 source packages and the G6 gfxtypes/textshape/imgcodec leaf crates (G5-design.md:207)
- A lead decision giving webkit/Source/WebCore/animation/ (118 files) a crate owner. No manifest lists it today.
- domtree test-link fix in progress by another team (Settings::create(Page*), URLKeepingBlobAlive, ThreadableBlobRegistry::getCachedOrigin, FormData::~FormData, cryptographicDigestForBytes). stylecompose tests link domtree, so they inherit it.
- G3 Z36 (due 2026-12-17) for the 10 Document:: members defined in stylecompose/DocumentUpdateDriver.cpp:1646-1792
- Access to the configured build/htmlcss tree (old build container) to run extract-native.py for the stylecompose case and to re-vendor svgdom/domtree after the cuts
- Not blocked: the boundary cuts (Phase A, first_task_brief) can start today. They are on rendertree's critical path too, because N1 cannot link while rendering/ calls RenderTreeUpdater::tearDown*, registerDocumentUpdateDriver and StyleImageRenderer.

## First task

GOAL (Phase A, cut set 1; unblocked today): make stylecompose a strict upper layer. After this task no lower-layer source (dom, html, svg, style, rendering, layout, paint/g5, animation) includes a stylecompose/ header or calls into StyleCompose::. This is a precondition for building stylecompose AND rendertree as separate crates. Do this set first; StyleImageRenderer, StyleableRenderAdapter and StyleAnimationCoordinator are set 2, coordinated with G5 and G3 AN.

REPO: branch from main (planned against d03ba494) as agent/stylecompose-a1, on a machine with a configured reference build (build/htmlcss).

STEPS
1. Dead includes. Delete #include <WebCore/StyleAnchorSessionAdapter.h> at style/StyleResolutionContexts.cpp:55. Delete #include "RenderTreeUpdater.h" from rendering/updating/RenderTreeBuilderTable.h:28 and RenderTreeBuilderRuby.h:28. Delete #include "StyleUpdate.h" at rendering/svg/RenderSVGDOMUpdates.cpp:59; keep SVGRendererUpdateType.h. Remove StyleUpdate.h and TreeResolutionState.h from WebCoreStylePrefix.h. Fix any TU that relied on them transitively by including what it uses.
2. Post-resolution callbacks. Add dom/PostResolutionCallbackScope.h, an RAII class that calls DOMLayerRegistry::style().updateDriver(doc).suspendPostResolutionCallbacks(drain) in its constructor and resumePostResolutionCallbacks(token) in its destructor, plus a free postResolutionCallbacksAreSuspended(Document&). Switch editing/FrameSelection.cpp:1536, editing/Editor.cpp:4057, loader/FrameLoader.cpp:2602, history/CachedFrame.cpp:109 and rendering/RenderListBox.cpp:248, and drop their StyleTreeResolver.h includes. The NullDocumentUpdateDriver in dom/DOMLayerRegistry.cpp:437 must answer suspend and resume as no-ops.
3. svgdom edge. Rewrite svg/SVGElement.cpp:708 to use DOMLayerRegistry::style().computedPropertyValue(DOMStyleLayer::ComputedStyleTarget{...}, CSSPropertyColorInterpolationFilters, ComputedStyleLayout::No, <value type used by CSSComputedStyleDeclaration>) and remove the include at :78. The behavior with UpdateLayout::No must be identical.
4. Used-value extractor ownership. Move style/StyleExtractor.h, StyleExtractorCustom.h and StyleExtractorGenerated.h to stylecompose/; delete the empty style/StyleExtractor.cpp. Move style/StyleDOMServices+ComputedStyle.cpp to stylecompose/StyleComputedStyleServices.cpp, and StyleSVGDOMServices::propertyValueSerialization to stylecompose as well. Install them as overrides of the style layer through the decorator hook in stylecompose/StyleScopeInvalidationAdapter.h:22 or an explicit setter on StyleDOMServices. StyleDOMServices (cssstyle) keeps renderer-free defaults equal to the null layer's answers.
5. Render-layer registration. Remove registerDocumentUpdateDriver() from registerRenderLayer() (rendering/RenderDOMServices.cpp:1289). Rename it StyleCompose::registerUpdateDriver(), declare it in stylecompose/G4StyleServices.h, and call it from initializeG4StyleServices() or the G4 slot of Source/Margen/MargenComposition.cpp, before registerEngineDOMLayers(). Keep the order: the provider must be set before the first Document gets render state. Remove the declaration from rendering/RenderDocumentExtension.h.
6. Teardown and generated content. Move RenderTreeUpdater::tearDown* and destroyAndCancelAnimationsForSubtree (stylecompose/RenderTreeUpdater.cpp:686-1013) to a new rendering/updating/RenderTreeTeardown.{h,cpp} (class RenderTreeTeardown). Move createContentRenderer x4, createContentRenderers and updateStyleForContentRenderers (RenderTreeUpdaterGeneratedContent.cpp:148-221) to a new rendering/updating/RenderTreeBuilderGeneratedContent.{h,cpp}. Keep forwarding names inside stylecompose so its callers keep their spelling. Switch rendering/RenderDOMServices.cpp:343-358 and RenderTreeBuilder{List,FormControls}.cpp to the new rendering headers. The animation cancel in teardown must go through DOMLayerRegistry::animation(), never StyleAnimationCoordinator.
7. Update the manifests (G4-compose-sources.txt, G7-stylecompose-sources.txt, G5-native-rendertree.sources) and Sources.txt. Add a fail-closed boundary rule to scripts/g7-includes.py: a TU outside {stylecompose, page, editing, loader, history, accessibility, Source/Margen} may not include a stylecompose/ header. List the set-2 remainder (StyleImageRenderer, StyleableRenderAdapter, StyleAnimationCoordinator, StyleUsedValueExtractor in animation/rendering) as explicit, counted exceptions that the gate reports.
8. Re-vendor the affected crates: BUILD_DIR=build/htmlcss scripts/vendor-crates.sh svgdom domtree markdom.

DONE CRITERIA
- grep shows no stylecompose/ include in style/, svg/, rendering/updating/, rendering/RenderDOMServices.cpp, rendering/RenderListBox.cpp, rendering/svg/ or WebCoreStylePrefix.h.
- crates/svgdom/native contains no stylecompose/ directory.
- margen-build svgdom domtree markdom cssparse: the libraries build. Each test binary is no worse than before (the known domtree link failures may persist; no new undefined symbol).
- The g7-includes stylecompose count drops below 90 and the new boundary rule passes with only the listed set-2 exceptions.
- The monolithic final comparison passes: the integrated build plus scripts/check-quick.sh are GREEN, the reftest pass list is unchanged, and the g4_p5, g4_p9, g4_p11 and g3 plumbing checks PASS.
- No test, golden, tolerance or check script is weakened. Open a PR with the per-step evidence.

FOLLOW-ON TASKS (do not do here)
- Set 2: StyleImageRenderer, StyleImageEffects and StyleableRenderAdapter move to rendertree; the StyleAnimationCoordinator split under T-P9.
- Set 3: split DocumentUpdateDriver into DocumentUpdateDriver and DocumentViewDriver, trim its ~250 includes, move RenderDocumentExtension's definitions to rendertree, add DocumentExtensionSlot::Compose.
- Crate task, once cssstyle and rendertree exist: scripts/native/stylecompose.{flags,sources} plus a vendor-crates.sh case with --skip-vendored for margen-wtf, cssparse, domtree, cssstyle and rendertree; build.rs modeled on crates/domtree/build.rs with .dep("margen_rendertree").dep("margen_cssstyle").dep("margen_domtree").dep("margen_cssparse").dep("margen_wtf") and links = "margen_stylecompose"; shim stylecompose_ffi.cpp (stylecompose_register, stylecompose_update_rendering(doc), stylecompose_render_tree_dump, stylecompose_computed_value); the tests listed in tests_to_add.

## Tests to add

- crates/stylecompose/tests/resolve.rs::computed_style_from_author_sheet: markdom parses '<style>p{color:rgb(1,2,3);display:inline-block}</style><p>x</p>', stylecompose_update_rendering(doc) runs, and the computed color and display of <p> are read back through the shim's used-value query (exercises the decorator that replaces StyleDOMServices+ComputedStyle).
- resolve.rs::style_invalidation_incremental: change a class attribute through domtree, run the update again, and assert that only the affected element's style changed, using Style::Update size (Document::m_lastStyleUpdateSizeForTesting, set at DocumentUpdateDriver.cpp:705).
- rendertree.rs::render_tree_shape_basic: block/inline/text/list-item/table and ::before/::after with content: counter() and quotes. Assert the renderer class sequence and parentage from a shim dump (RenderBlockFlow, RenderInline, RenderText, RenderListItem, RenderQuote, RenderCounter).
- rendertree.rs::display_none_and_contents: display:none creates no renderer, display:contents children are reparented, and toggling back recreates them.
- rendertree.rs::teardown_and_lifetime: create, update, destroy the render tree, then destroy the document, repeated over 2 documents. This must stay clean under ISOLATION_PROFILE=debug (assertions on) and covers the CanMakeCheckedPtr pitfall in G3-design.md Z21.
- rendertree.rs::container_query_interleaving: a @container rule that depends on size, with boxlayout as a dev-dependency registered as the layout stage. The style must flip after interleaved layout. Skip nothing: if the stage is absent the test must fail.
- rendertree.rs::pseudo_element_animation_presence: a CSS transition on ::before still creates the pseudo renderer (needsPseudoElementForAnimation). Requires the animation owner crate.
- parity.rs::samples_match_integrated: for each tests/samples/*.html, the render-tree dump equals the dump from the integrated engine. The goldens are produced once by the monolithic build and checked in under crates/stylecompose/tests/golden/ (the final comparison the owner allows).
- Link-isolation check: scripts/check-isolation.sh stylecompose with the G7-design 5.3 forbidden set (pagerun set, AX set, Sk[A-Z], GPU) and deps cssstyle, rendertree, domtree. Also run g7-partition.py to confirm 0 duplicate TUs between stylecompose, rendertree and cssstyle.

## Files outside the crate that change

- webkit/Source/WebCore/stylecompose/*: the moves out (StyleImageRenderer*, StyleImageEffects.cpp, StyleableRenderAdapter*, the teardown and generated-content halves of RenderTreeUpdater*.cpp), the DocumentUpdateDriver.cpp split and include trim, and the new StyleCompose::registerUpdateDriver()
- webkit/Source/WebCore/dom/DocumentUpdateDriver.h (interface split; new DocumentViewDriver.h), dom/DocumentExtension.h (DocumentExtensionSlot::Compose), new dom/PostResolutionCallbackScope.h. These are G3-owned and need a domtree re-vendor.
- webkit/Source/WebCore/rendering/RenderDOMServices.cpp (lines 343-358 and 1289), rendering/RenderDocumentExtension.h plus a new rendering/RenderDocumentExtension.cpp, rendering/updating/RenderTreeBuilder{List,FormControls}.cpp, RenderTreeBuilder{Table,Ruby}.h, rendering/RenderListBox.cpp:67/248, rendering/svg/RenderSVGDOMUpdates.cpp:59, plus the 21 rendering/*.cpp, 4 paint/g5/*.cpp and layout/algorithms/g5/b2/RenderBoxModelLayout.cpp includers, which switch to the moved rendertree headers (G5-owned)
- webkit/Source/WebCore/animation/{AcceleratedEffectStackUpdater,AnimationTimeline,CSSTransition,DocumentAnimationExtension,DocumentTimeline,KeyframeEffect,ScrollTimeline,StyleOriginatedAnimation,ViewTimeline,WebAnimation}.cpp (G3 AN-owned)
- webkit/Source/WebCore/style/StyleExtractor*.h/.cpp (move), style/StyleDOMServices+ComputedStyle.cpp (move), style/StyleSVGDOMServices.cpp:105, style/StyleResolutionContexts.cpp:55, style/StyleDOMServices.{h,cpp} (decorator seam)
- webkit/Source/WebCore/svg/SVGElement.cpp:78 and :708
- webkit/Source/WebCore/editing/{Editor,FrameSelection}.cpp, loader/FrameLoader.cpp, history/CachedFrame.cpp, page/DocumentPageRuntime.cpp, page/EventHandler.cpp (switch to PostResolutionCallbackScope and the moved headers)
- webkit/Source/WebCore/WebCoreStylePrefix.h, webkit/Source/WebCore/Sources.txt, webkit/Source/WebCore/Headers.cmake (lead-serialized)
- webkit/Source/Margen/MargenComposition.cpp (G4 slot: StyleCompose::registerUpdateDriver()), webkit/Source/Margen/g4_p8_plumbing.cpp and g4_p9_plumbing.cpp (moved header names)
- crates/svgdom/native/** (re-vendor drops stylecompose/StyleUsedValueExtractor.h), crates/domtree/native/** (re-vendor for the dom header edits)
- scripts/vendor-crates.sh (add the stylecompose case), new scripts/native/stylecompose.{flags,sources}, scripts/g7-includes.py (boundary rule), workspace Cargo.lock
- docs/cut/G4-compose-sources.txt, docs/cut/G7-stylecompose-sources.txt, docs/cut/G5-native-rendertree.sources (receives the moved files), docs/cut/G4-transitional-entries.tsv (close T-P8-image, T-P9-styleable, T-P9-animation-callers)

## Risks

- Overlap with rendertree: StyleImageRenderer, StyleableRenderAdapter, the RenderTreeUpdater teardown and generated-content renderer creation, and RenderDocumentExtension's definitions all live in stylecompose today but are render-tree responsibilities. If they stay, rendertree (N1) cannot link without stylecompose, which makes a crate cycle. G5 must accept these files into G5-native-rendertree.sources.
- Overlap with pagerun, paintcompose and axtree: DocumentUpdateDriver.cpp implements hit testing, caretPositionFromPoint, wheel/event/AX regions, scroll-animation servicing, page box sizing, repaintView and pageswap/reveal view transitions. Without the split, stylecompose drags in page-runtime and interaction headers and conflicts with the pagerun forbidden set in G7-design.md 5.3.
- Overlap with cssstyle: the computed-value CSSOM path (StyleDOMServices+ComputedStyle.cpp, StyleExtractor*) is split across style/ and stylecompose/. The renderer-aware half must move up without duplicating ComputedStyleSerializer, which stays in cssstyle.
- animation/ has no crate owner and is two-way coupled with stylecompose (10 animation TUs include stylecompose headers; StyleTreeResolver.cpp and StyleAnimationCoordinator.cpp include about 12 animation headers). Without a lead decision this becomes either a cycle or a silent copy of animation TUs into stylecompose.
- The vendoring tool (extract-native.py, vendor-crates.sh) needs the configured build/htmlcss tree, which exists only on the old build container. Every cut that touches a vendored file (svg/SVGElement.cpp, dom/*) forces re-vendoring svgdom and domtree there, which serializes work. Suggested mitigation: commit the frozen flags and generated headers so extract-native can run without the CMake tree.
- Ownership collisions: most cut edits land in files owned by G3 (dom/, animation/), G5 (rendering/, layout/, paint/g5) or the lead (Sources.txt, Headers.cmake, Cargo.lock, MargenComposition.cpp). Per G4-packages.md section 'Cross-gate collision risks', this needs patch handoffs, not unilateral edits.
- Order-sensitive bootstrap: moving registerDocumentUpdateDriver from registerRenderLayer to the composition root can leave documents created before registration with no provider. StyleDOMServices.cpp:311 RELEASE_ASSERTs, and G3 Z20 already hit a similar bug. The crate tests must register explicitly through the shim.
- Behavior parity: the moved bodies must keep call order, guards and RefPtr/CheckedPtr protections (WORKFLOW.md checklist). The PostResolutionCallbackScope token semantics must match PostResolutionCallbackDisabler's nesting and drain behavior exactly.
- stylecompose tests depend on domtree's current link failures (Settings::create(Page*), FormData, blob registry). They stay red until the other team lands its fix.
- The docs are stale: G7-design.md lists boxlayout as a dependency and 6 TUs, and G7-stylecompose-sources.txt says the driver 'file not created yet'. Planning from the docs alone would misjudge scope.

## Size

About 26 hours; about 16 C++ files.
