# G7 design: compose and parity

Status: design, 2026-12-01. No package has started. This document covers gate G7 of `docs/CUT-PLAN.md`: "`pagerun` (page runtime on top), `docshot`, `axtree`, `hostbridge`, `pageview`, `margen` facade; the Phase 1 suites pass through the crate pipeline with the same pass lists." The packages are in `g7-packages.md` (committed by P0 as `docs/cut/G7-packages.md`). The Scope rule (2026-11-25) applies: every coupling below has an owner and a structural fix. Nothing is allowlisted, and no component is merged into another to avoid a cut.

G7 is the top of the stack. It composes what G1–G6 separate: G2's `cssparse`/`resload`/`webnames`, G3's `domtree`/`markdom`/`svgdom`, G4's `cssstyle` and its compose sources (`stylecompose`, lead decision L1 of G4), G5's `rendertree`/`boxlayout` and their paint adapters (`paint/g5/**`), and G6's `gfxtypes`/`paintlist`/`textshape`/`imgcodec`/`pixpaint`/`margen-skia` with the paint driver that G6 decision O1 assigns to G7. G7 therefore has two kinds of work. Its own couplings (sections 1–4) can be cut now, in parallel with the lower gates. Its crate extraction and parity run (sections 5–6) need the lower crates and come last.

Measurements were taken on 2026-12-01, read-only, from `/home/leo/projects/g1-zb/build/g1`, built from `53ebcfac` (tree identical to `rust-workspace` `9a941945`; G1 up to Z-B, G2 P0/P2/P3/P4/P6). Unlike earlier gates, the symbol graph also contains the Margen tool objects (`Source/Margen/CMakeFiles/margen_drive.dir/*.o`: Engine, clients, strategies, snapshot), because G7's roots live there: 788 objects, 109,582 sections, 31.6 MB. Scripts and raw output are on the container in `~/briefs/g7-files/` (appendix). P0 re-baselines on a fresh build of current `rust-workspace` (Z-C is merged since).

## 0. Components and what each must not reach

| Component (crate) | Content | Must not reach |
|---|---|---|
| `pagerun` | the interaction runtime: `page/**` except the DOM/render models that G1 Z-D relocates, `loader/**` except `loader/cache` (FrameLoader, DocumentLoader, ResourceLoader, SubresourceLoader, strategies), the editing runtime (`Editor`, `FrameSelection`, edit commands, `TextManipulationController`; G3 O3 places the layout-dependent editing model in `rendering/editing`, below), `history/**`, events (`EventHandler`, focus, pointer capture, drag), scrolling, page overlays, **and the embedding layer** (section 3, E): the plain-data page API and the adapters from WebCore clients/strategies to the host contract | `axtree` (accessibility implementation), `docshot`, the facade, `pageview`, `pixpaint` and the GPU module (paint backends are installed by the facade) |
| `axtree` | `accessibility/**` (AXObjectCache, the object classes, AT-SPI bridge, isolated tree, text markers) | `pagerun` classes (G1 PAGE set without its AX names, plus the loading runtime), `docshot`, the facade, `pixpaint`/GPU |
| `docshot` | `Source/Margen/snapshot/**` (capture into the columnar model, FlatBuffers/JSON serialization, layout text) | `pagerun`, `axtree`, the facade, `pixpaint`/GPU |
| `stylecompose` (G4 names it; G7 builds the crate) | G4 P11's `compose/**` (TreeResolver, Update, RenderTreeUpdater family, style pipeline, live adapters), G3 D8's `DocumentUpdateDriver` implementation | `pagerun`, `axtree`, `docshot`, `pixpaint`/GPU |
| `paintcompose` (new, decision L1) | the paint stage above render: the paint driver split out of `LocalFrameView::paint` (S11), G5's renderer paint bodies (`paint/g5/**`), the pure painters and `PaintInfo` that G6 owns as files but cannot place in the leaf `paintlist`, and the compositing attachments of G5 D3 (`RenderLayerBacking`, `RenderLayerCompositor`, page-overlay layers) under its `compositing` feature | `pagerun`, `axtree`, `docshot`, `pixpaint` (it paints into `paintlist`'s abstract `GraphicsContext`); the GPU module only with `compositing` |
| `hostbridge` | the host contract: resource provider, host client callbacks (navigation, cursor, focus, clipboard, pickers), media features, bitmap. Plain `#[repr(C)]` types, Rust traits and a C header | any engine code: no WebCore, no WTF, no native sources at all |
| `pageview` | window adapters: `view.cpp`, `view_support.cpp`, `popups*.cpp` (SDL), implementing `hostbridge` for an OS window and driving pages through `margen` | WebCore and WTF symbols in its own objects (it uses only `margen` and `hostbridge`) |
| `margen` (facade) | the composition root (one explicit registration of every layer, section 3 C), the Rust API, the C ABI, the C++ API `margen/margen.h` of Phase 1, and the tool support (`RenderPage`, `FileProvider`, `PngWriter`) | engine internals: its native shim includes no `WebCore/` header except the crate APIs it composes; no GPU symbols without the `gpu` feature |

Layer order after G7 (extends G6's): `… < render < {stylecompose, paintcompose} < {axtree, docshot} < pagerun < margen < pageview`, with `hostbridge` a contract leaf used by `pagerun`, `margen` and `pageview`. `axtree` and `docshot` do not depend on `pagerun`, and `pagerun` does not depend on them (decision L2): runtime facts reach `axtree` through a dom-level host interface, and the facade registers accessibility.

## 1. Measured starting point

### 1.1 Link closure

Two measurements per component. **Own**: lower-crate directories (`dom`, `html`, `xml`, `svg`, `css`, `style`, `rendering`, `layout`, `animation`, `platform/**`, WTF, PAL) are boundary nodes, reached but not expanded and never counted as seams. This counts only G7's own couplings. **Transitive**: nothing is stopped. Seams that remain only through lower code belong to the lower gates, and G7's gate requires 0 at its close (so it depends on G1–G6 closing). The helper is `g7measure.py` (`g3measure.py` with stop nodes as dead ends).

| Component | Roots | Plain closure | Own seams | Own code after cuts | Transitive seams | After transitive cuts |
|---|---|---|---|---|---|---|
| `pagerun` | 16 (`Page::Page`, `LocalFrame::create`, `FrameLoader::load`, `EventHandler::handleMousePressEvent/keyEvent/handleWheelEvent`, `Editor::Command::execute`, `FocusController::setFocusedElement`, `LocalFrameView::layout/updateLayoutAndStyleIfNeededRecursive`) | 22.51 MB | **94** | 3.35 MB | 231 | 21.42 MB |
| `axtree` | 451 (`AXObjectCache::getOrCreate/postNotification/rootObjectForFrame`, `AccessibilityObject::{roleValue,title,stringValue,press,setValue,children,accessibilityHitTest}`, `AccessibilityRenderObject::*`, `AccessibilityNodeObject::*`, `AXCoreObject::*`) | 22.49 MB | **71** | 1.76 MB | 196 | 19.58 MB |
| `docshot` | 3 (`Snapshot::capture`, `Snapshot::toFlatBuffer`, `snapshotToJSON`) | 22.58 MB | **0** | 0.60 MB | 134 | 18.77 MB |
| paint driver | `Margen::Page::paint` | 22.47 MB | **10** | 1.38 MB | 231 | 21.37 MB |
| facade | 64 (`Margen::Engine::*`, `Margen::Page::*`) | 22.83 MB | inventory: 450 boundary nodes reached directly (page 351, dom 59, platform/graphics 48, loader 29, editing 17, history 7, rendering 5, accessibility 4, animation 3, style 1) | 0.78 MB | GPU set: 184 | 22.60 MB |

Own seams by coupling:

| Component | Target | Seams | Sources |
|---|---|---|---|
| pagerun → axtree | `AXObjectCache` 46, `AccessibilityReplacedText` 10, `AccessibilityObject` 4, `AccessibilityUndoReplacedText` 2 | 62 | `LocalFrameView` 11 (`willRemoveScrollbar`, `scrollbarFrameRectChanged`, `scrollToAnchor`, `removeFromAXObjectCache`), `TypingCommand` 10, `Editor` 12, `EventHandler` 7 (`dispatchDragEvent`), `FrameSelection` 6, `EditCommand` 5, `FrameLoader` 3, `ReplaceSelectionCommand` 2, `Page` 2 (`progressEstimateChanged/Finished`), `PageRuntimeServicesProvider` 2 (`createAXSink` constructs `AXObjectCache`), `FocusController` 1, `TextManipulationController` 1 (`AccessibilityObject::ariaRoleToWebCoreRole`) |
| pagerun → GPU module | `GraphicsLayerClient` 26, `GraphicsLayer` 6 | 32 | `PageOverlayController` (vtable derives `GraphicsLayerClient`; `createRootLayersIfNeeded → GraphicsLayer::create`, `layerWith*Overlays → GraphicsLayer::traverse`, `uninstallPageOverlay`) |
| axtree → pagerun | `Editor` 30, `Page` 14, `FrameSelection` 12, `LocalFrameView` 10, `FocusController` 2, `EventHandler` 1, `FrameLoader` 1, `Frame` 1 | 71 | `AccessibilityObject` 41 (`replaceTextInRange`, `performTextOperation`, `misspellingRange(s)`, `textInputMarkedTextMarkerRange`, `rangeOfStringClosestToRangeInDirection`, `setFocused`, `press`, `scrollToMakeVisible`, `visiblePositionForPoint`, `localMainFrame`, `focusedUIElementInAnyLocalFrame`, `loadingProgress`, `isWithinHiddenWebArea`, `isEditableWebArea`), `AccessibilityRenderObject` 10 (`setValue`, `setSelectedTextRange`, `setSelectedVisiblePositionRange`, `remoteSVGRootElement`), `AXObjectCache` 7, `AccessibilityNodeObject` 5 (`visiblePositionRangeForLine`), `AccessibilityScrollView` 3, `SVGImage` 2 (AX through `SVGImage::frameView`), `AccessibilityMenuListPopup` 1, `AccessibilityObjectAtspi` 1 |
| docshot | — | 0 | the coupling is the API and include level only (1.2): `Snapshot::capture(LocalFrame&, …)` |
| paint driver → axtree | `AXObjectCache` 10 | 10 | `LocalFrameView`, `FrameSelection`, `Page`, `FocusController`, `FrameLoader` (the same notifications as pagerun → axtree) |

Transitive seams that are owned by lower gates (reported here so the shared schedule sees them; G7 does not edit their files): render compositing `RenderLayerBacking` 42 and `RenderLayerCompositor` 27–30 → `GraphicsLayer` (G5 D3, G6 S13), `GraphicsContextSkia` 57 and `SkiaUtilities` 10 → GPU (G6 S12), `Path`/`ImageBuffer`/`NativeImage`/`Gradient` → Skia classes (G6 S2–S7), `FontCache`/`FontPlatformData` → `SkiaHarfBuzzFont`/`SkiaSystemFallbackFontCache` (textshape, allowed by G6 D3; the G7 gate allows textshape → Skia), `SVGImage` → AX/page (G1 Z-C merged since; re-measure), `createPotentialAccessControlRequest` → `Page` (Z-C), `KeyframeEffect` → `GraphicsLayerAnimation` (G3/G5 decision 5: G7 owns the accelerated-animation construction, package AN below).

### 1.2 Include closure

Ninja dependency records of the same build (`g7inc.py`; `inc-now.txt`): per object, the headers of a forbidden component.

| Component | Objects | Objects with a forbidden header | Forbidden header deps | Distinct headers | Main headers |
|---|---|---|---|---|---|
| `axtree` | 8 (unified) | 8 | 575 (pagerun 567, GPU 8) | 113 | `LocalFrameView.h`, `FrameViewServices.h`, `FocusControllerTypes.h`, `ScrollBehavior.h`, `ConsoleTypes.h`, and loader data headers (`CrossOriginEmbedderPolicyValue.h`, `LoadedFromOpaqueSource.h`, `IPAddressSpace.h`, `FetchOptionsDestination.h`, …) |
| `pagerun` | 49 | 48 | 474 (accessibility 337, GPU 137) | 50 | `SkiaGPUTypes.h` (47 objects), `ForcedAccessibilityValue.h` 32, `AXTextStateChangeIntent.h` 28, `AXObjectTypes.h` 22, `texmap/coordinated/CoordinatedPlatformLayer.h` 18, `TextureMapperAnimation.h` 18 |
| `docshot` | 2 | 1 (`SnapshotCapture.cpp`) | 60 (pagerun 55, accessibility 2, GPU 2, facade 1) | 60 | `LocalFrame.h`, `LocalFrameInlines.h`, `DocumentView.h` |
| facade (`Engine.cpp`, clients, strategies, `RenderPage`, `WebKitDefaults`) | 8 | n/a today | header dirs: platform 678, dom 270, loader 148, page 110, rendering 84, css 77, editing 48, style 46, html 26, layout 23, accessibility 21, animation 12 | | target: 0 `WebCore/` headers outside the composed crates' public APIs |
| `pageview` | `view.cpp`, `view_support.cpp`, `popups*.cpp` | 0 | 0 | 0 | already only `margen/margen.h` and SDL |

About 60 % of the axtree and docshot rows are loading/security value headers that G1 Z-D moves to `platform/network/` (Z-D step 2e) and settings enums it moves to `dom/`. P0 re-baselines after Z-D merges (done on branch g1-zd, PR #30, 2026-12-02: the pagerun and axtree manifests lose the 103 and 1 relocated entries and list the four split-off page-runtime TUs; the include scan then reports pagerun 830, axtree 1,451, docshot 36, paintcompose 239, stylecompose 90 file/header violations on the merged tree). What survives is real: `LocalFrameView.h`, `FrameViewServices.h`, the focus and console types, and the AX data headers used by pagerun.

The include gate for G7 is the per-TU compiler scan (5.2), as in G2/G4/G6. Ninja's per-object records mix unified neighbours.

## 2. Decisions

- **D1. pagerun, axtree and docshot are siblings above render; neither links another.** `pagerun` reaches accessibility only through `AXNotificationSink` (dom, G1), which already exists for dom and render. AX's needs from the runtime go through a new dom-level interface, `AccessibilityRuntimeHost` (S3), that pagerun implements. The facade registers the accessibility layer. Accessibility can then be left out of a pagerun build (the core profile has no AX use), and `axtree` can be used on a document without an interaction runtime (it then reports no focus, no selection and no editing, the same as AX on a detached document today).
- **D2. One composition root.** The integrated engine today relies on link-everything and on registrations scattered over `Page::Page`, `PageRuntimeServicesProvider::registerOnce`, static initializers (G6 O5) and the G5 integration-only registrar compiled into the tool sources. G7 adds `Source/Margen/MargenComposition.{h,cpp}` with one function, `Margen::composeEngine()`, called once from `Engine::create` before the first `Page`. It calls each layer's installer in a fixed order (section 3 C). Lower gates add their one-line installer calls **there** (additions only), not in `Engine.cpp`. G3's registration from `Page::Page` stays (downward and idempotent). Accessibility, the paint backend and the compose layers are installed only by the composition root.
- **D3. The embedding layer belongs to pagerun; the facade holds no engine internals.** Margen's `Engine.cpp` today drives `Page`, `LocalFrame`, `FrameLoader`, `EventHandler`, `Editor`, `FocusController`, `FrameSelection`, `ImageBuffer`, `AXObjectCache` and the snapshot directly, and `MargenClients.cpp`/`MargenEditing.cpp`/`MargenLoaderStrategy.cpp`/`MargenPlatformStrategies.cpp`/`MargenPasteboardStrategy.cpp`/`WebKitDefaults.cpp` implement WebCore client and strategy interfaces. That is the page runtime's embedding API, so it becomes pagerun's: `PageEmbedding` (plain-data operations, S8) and the client/strategy adapters talking to the `hostbridge` contract (S9). This makes pagerun callable without the facade (its Rust crate exposes the same operations), and the facade's native shim becomes a translation from `margen.h` types to crate APIs. Files are classified by manifest first (the G2 D1 method) and relocated to `page/embedding/` in R7.
- **D4. Paint stage above render is `paintcompose` (G6 O1).** G6 put `paintlist` below cssmodel. G5 then says its renderer paint adapters (`paint/g5/**`) are "consumed by G6's paintlist source manifest". A leaf below cssmodel cannot hold code that names render classes, so those adapters, the pure painters and `PaintInfo` (G6 owns them as files), and the paint driver need a crate above render. That crate is `paintcompose`. Ownership of the files does not change: G5 and G6 still edit them, and G7 only builds the crate (decision L1).
- **D5. hostbridge is the contract that `margen.h` already contains.** The host-facing types (`ResourceKind`, `ResourceResult`, `ResourceProvider`, `HostClient`, `NavigationRequest`, `Picker*`, `Modifier`, `MouseButton`, `MediaFeatures`, `Bitmap`) move unchanged into `include/margen/host.h`, which `margen.h` includes, so every includer compiles unchanged. The `hostbridge` crate is pure Rust (`#[repr(C)]` mirrors, traits, a C header); its isolation binary contains no `WebCore::`/`WTF::` symbol.
- **D6. Parity is differential and exact.** "Same pass lists" means: the pipeline run of a suite produces exactly the pass list of the integrated run on the same commit (both directions), and the ratchet against `tests/golden` is GREEN. The snapshot and drive suites additionally compare outputs byte for byte. A test that passes only in one of the two is a G7 defect, never a tolerance (section 6).
- **D7. Interfaces follow G1 D11** (pure abstract, no data, forward-declared types, `AbstractRefCounted`/`AbstractCanMakeCheckedPtr`). New dom-level interfaces live in `dom/`; pagerun's embedding API in `page/embedding/`; paintcompose's driver in `paint/compose/`.
- **D8. Transitional code only where a package boundary needs it, removed at Z.** P0A adds new `AXNotificationSink` operations and the `AccessibilityRuntimeHost` implementation next to the old call paths; each package switches its own callers. `MargenComposition.cpp` replaces the scattered registrations at X-margen. The facade's integrated link mode (section 6.2) exists until X-margen and is deleted there.

## 3. Couplings and their solutions

Each row names the restructuring, its owner package (`g7-packages.md`) and the behaviour to preserve.

| # | Coupling (measured) | Solution | Owner | Behaviour to preserve |
|---|---|---|---|---|
| S1 | `PageRuntimeServicesProvider::createAXSink` constructs `AXObjectCache` (pagerun creates the AX implementation) | `dom/AccessibilityLayer.h`: `class AccessibilityLayer { virtual std::unique_ptr<AXNotificationSink> createSink(Document& topDocument, AccessibilityRuntimeHost&) = 0; }`, `registerAccessibilityLayer(AccessibilityLayer&)`, `accessibilityLayer()` (null when none). `createAXSink` returns `layer ? layer->createSink(document, host) : nullptr` after today's `accessibilityEnabled()` test. axtree's `AXAccessibilityLayer` (new `accessibility/AXAccessibilityLayer.cpp`) constructs `AXObjectCache`; the composition root registers it | P0A (interface, registry, axtree implementation), AXN1 (caller) | sink created for the same documents at the same moment; null when AX is off, as today (`DocumentServicesProvider`'s null host already returns null) |
| S2 | pagerun posts AX notifications by calling `AXObjectCache` directly: `LocalFrameView` (scrollbar add/remove/frame change, `scrollToAnchor`, `removeFromAXObjectCache`), `FocusController`, `Page::progressEstimateChanged/Finished`, `FrameLoader`, `EventHandler::dispatchDragEvent`, `FrameSelection`, `Editor`, `RemoteFrame(View)`, `ChromeClient.cpp`, `InteractionRegion.cpp` | new `AXNotificationSink` operations, each forwarding in `AXObjectCache` to today's method: `onScrollbarUpdate(ScrollView&)`, `remove(Widget&)`, `childrenChanged(ScrollView&)`, `handleScrolledToAnchor(const Node&)`, `onFocusChange` (exists), `onPageLoadProgress(double)`/`onPageLoadComplete()`, `onDragEvent(Element&, const AtomString& type)`, `onSelectionChanged(const VisibleSelection&, AXTextStateChangeIntent)`, `onRemoteFrameChange(...)`. Callers use `document.axSink()` (null-checked exactly where today's `existingAXObjectCache()` is). The operation list is mined by P0 from the 23 pagerun files that include `AXObjectCache.h` (`grep` list in 1.1/appendix) | P0A (operations + `AXObjectCache` overrides), AXN1 (page/loader), AXN2 (editing), LFV (`LocalFrameView`) | same notifications in the same order; no notification when AX is disabled (same `existingAXObjectCache()` null checks) |
| S3 | axtree calls the runtime: `Editor` (insert/replace/clear text, spelling ranges, marked text, client), `FrameSelection` (set selection/range, focused-and-active), `Page` (focus controller, main frame, settings, loading progress), `LocalFrameView` (scroll, geometry, `visiblePositionForPoint`), `FocusController`, `EventHandler` (press: hit test/dispatch), `FrameLoader` (`resetMultipleFormSubmissionProtection`) | `dom/AccessibilityLayer.h` also declares `class AccessibilityRuntimeHost` (abstract): `insertText(Element&, const String&)`, `replaceSelectionWithText`, `clearText`, `setSelection(const VisibleSelection&, options)`, `setSelectedRange`, `selection()`, `isFocusedAndActive()`, `focusedElementInAnyFrame()`, `mainFrameDocument()`, `loadingProgress()`, `misspellingRanges(...)`, `markedTextRange()`, `scrollRectToVisible(...)`, `visiblePositionForPoint(...)`, `pressElement(Element&)` (today's `press` body: user-gesture scope, `resetMultipleFormSubmissionProtection`, dispatch), `setFocused(Element&)`, `editorClient` facts AX reads. P0 copies each signature and body from the AX call sites and implements the host in `page/AccessibilityRuntimeHostImpl.cpp` (pagerun) with today's code; packages switch the call sites | P0A (interface + implementation), AXR1 (`AccessibilityObject.cpp`), AXR2 (other AX files) | identical AX actions and values (F-test accessibility, `accessibilityTree()` outputs); a document without a host (detached or axtree-only use) gives today's detached-document answers (no focus, empty selection, actions fail) |
| S4 | editing commands build `AccessibilityReplacedText` (declared in `AXObjectCache.h`) and `AccessibilityUndoReplacedText` (`CompositeEditCommand.h`), read `AXObjectCache::gAccessibilityMode`, call `AccessibilityObject::stringForVisiblePositionRange` | text-change notifications become data: `dom/AXTextChange.h` (new, data) with `AXTextReplacement { String replacedText; VisibleSelection selection; AXTextEditType type; }` captured by the editing model's existing `plainText`/`stringForVisiblePositionRange` equivalent (`TextIterator`, the editing model); `AXNotificationSink::postTextReplacement(...)`, `postTextStateChange(...)`. `gAccessibilityMode` reads become `AXNotificationSink::accessibilityEnabled()`. `AccessibilityReplacedText` stays inside axtree and implements the new operation | AXN2 (editing callers, `CompositeEditCommand.h`), P0A (operations, `AXObjectCache` override) | same AT text-change notifications (insertion, deletion, paragraph separator, line break, replace, undo/redo), same strings |
| S5 | `TextManipulationController::observeParagraphs` → `AccessibilityObject::ariaRoleToWebCoreRole` (a string-to-role table) | the table moves to `dom/ARIARoles.{h,cpp}` (data: `AccessibilityRole` value from an ARIA role string); `AccessibilityObject::ariaRoleToWebCoreRole` forwards to it | P0A (table), AXN2 (caller), AXD (move `AccessibilityRole.h` data part) | same role for every string |
| S6 | pagerun includes AX data headers (`AXObjectTypes.h` 22 objects, `AXTextStateChangeIntent.h` 28, `ForcedAccessibilityValue.h` 32 — Z-D moves this one) | `git mv` of the pure data headers to `dom/` (same basename): `AXObjectTypes.h`, `AXTextStateChangeIntent.h` (already a forwarding header), the enum part of `AccessibilityRole.h` (split if it holds code). Pure moves, includers unchanged | AXD (after G1 Z-D) | none (header moves) |
| S7 | pagerun → GPU: `PageOverlayController` derives `GraphicsLayerClient` and creates/traverses root `GraphicsLayer`s (32 seams); `page/skia/MemoryReleaseSkia.cpp` and `Page.cpp` purge Skia caches; `page/scrolling/coordinated/ScrollerCoordinated.cpp`; 137 GPU header deps (`SkiaGPUTypes.h`, `texmap/coordinated/*`) | overlay compositing becomes an attachment: `page/PageOverlayLayers.h` (abstract: install/uninstall overlay layer, view/document overlay root, `setNeedsDisplay`, scale/flush callbacks) created by a factory the composition root installs; the implementation holding `GraphicsLayer`s and the `GraphicsLayerClient` moves to `paint/compose/PageOverlayCompositing.cpp` (paintcompose, `compositing` feature). `PageOverlayController` keeps the overlay list, painting into a context, hit testing. Memory release goes through G6's backend: P0b on `platform/graphics/PaintBackend.h` adding `releaseMemory(Critical, Synchronous)`; the Skia body moves to `SkiaPaintBackend`. Coordinated scrolling registers through the GPU module (G6 P8/P11 registration pattern) | OVL (after G6 P0) | identical overlay painting (debug overlays, find indicator path); in the full profile identical layer tree; `MemoryRelease` frees the same caches in the same order |
| S8 | the facade drives runtime internals (Engine.cpp: `Page::Impl::createWebCorePage`, `settleAndLayout`, load through `FrameLoader`/`DocumentWriter`, input through `EventHandler`, `Editor` commands, `FocusController`, `FrameSelection`, `VisitedLinkStore`, `WebAnimation` seek, `ImageBuffer` paint target, `AXObjectCache::enableAccessibility`, `Snapshot::capture(LocalFrame&)`, `RenderTreeAsText`) | `page/embedding/PageEmbedding.{h,cpp}` (pagerun): `class PageEmbedding` with plain-data operations matching `margen.h` (create with size/dpr and a `HostBridge` adapter, `loadHTML(content, baseURL, mime)`, `setViewport`, `setMediaFeatures`, `layout`, `paint(GraphicsContext&)` through paintcompose, `document()`, scrolling, focus, input events with `hostbridge` event structs, IME, selection and clipboard commands, picker completion, `visitedLinksChanged`, `seekAnimations`, `setForceStandardsMode`, `setOverlayScrollbarsHidden`). Bodies move unchanged from `Engine.cpp`. Engine.cpp's `Page` becomes a thin owner of a `PageEmbedding` plus docshot/axtree/pixpaint calls. Split by area: EMB1 (lifecycle, load, layout, viewport, media, scroll, visited links, animation seek, settings) and EMB2 (input, IME, focus, editing commands, clipboard, pickers) | P0 (mechanical split of `Engine.cpp` into `Engine.cpp` + `EngineInteraction.cpp`, no behaviour change), EMB1, EMB2 | every `margen.h` operation returns the same value and has the same side effects; host callbacks in the same order (`HostCallbackScope`/`flushHostCallbacks` semantics) |
| S9 | `MargenClients.cpp` (`MargenChromeClient`, `MargenFrameLoaderClient`, `MargenVisitedLinkStore`, popups), `MargenEditing.cpp`, `MargenLoaderStrategy.cpp`, `MargenPlatformStrategies.cpp`, `MargenPasteboardStrategy.cpp`, `WebKitDefaults.cpp` implement WebCore interfaces against `Margen::ClientHost` (an Engine.cpp-internal struct) | they become pagerun's host adapters: they depend on `hostbridge`'s contract (`margen/host.h`) through a small `page/embedding/EmbeddingHost.h` (the `ClientHost` operations as an abstract class), not on `Engine.cpp`. Classified pagerun by manifest; `git mv` to `page/embedding/` in R7 | EMB2 (clients, editing, pasteboard), EMB1 (loader and platform strategies, WebKit defaults) | same client behaviour (navigation policy, cursor, popups, visited links, clipboard bridge, resource loading through the provider, settings defaults) |
| S10 | `Snapshot::capture(LocalFrame&, sections, width, height, dpr)`; `SnapshotCapture.cpp` includes `LocalFrame.h`, `LocalFrameInlines.h`, `DocumentView.h` | `capture(Document&, const SnapshotViewport&{width, height, dpr, scrollX, scrollY}, sections)`; the scroll position and document come from `PageEmbedding`; the capture reads render geometry through `Document::renderView()` (G3's render-layer inline accessor) | DS | byte-identical snapshots (FlatBuffers and JSON), F24–F28 |
| S11 | the paint driver: `Margen::Page::paint` → `LocalFrameView::paint` (pagerun) → `RenderLayer` painting; `LocalFrameView`'s paint path posts AX notifications (10 seams) | `paint/compose/DocumentPainter.{h,cpp}` (paintcompose): `paintDocument(RenderView&, GraphicsContext&, const IntRect& dirty, OptionSet<PaintBehavior>, const PaintState&)` holds the render-tree half of `LocalFrameView::paintContents` (layer painting, paint-behaviour flags, the "in paint" state the render tree reads). `LocalFrameView::paint` keeps its frame-level duties (scrollbars, scroll corner, overlays, paint timing) and calls it. The AX calls switch to S2 operations | LFV | pixel-identical painting (full reftest tier) |
| S12 | accelerated-animation construction (`KeyframeEffect` → `GraphicsLayerAnimation`, 2 seams) — G5 decision 5 / G3: G7 owns the upper runtime half | the two constructions move into a registered `AcceleratedAnimationFactory` implemented in paintcompose's `compositing` module; `KeyframeEffect` (G3 file) calls the factory (patch supplied to G3) | AN (after G3 AN and G5 hand-off) | same accelerated-animation decision; Margen does not composite, so the CPU path is unchanged |
| S13 | registration is scattered (see D2) | `Source/Margen/MargenComposition.{h,cpp}`, `Margen::composeEngine()`: `registerEngineDOMLayers()` (G3), G4's compose bootstrap, G5's stage attach (`G5IntegratedStageRegistration`), `installSkiaPaintBackend()` (G6), the GPU module when built, `registerAccessibilityLayer(axtreeLayer())`, the overlay-layer and accelerated-animation factories (paintcompose). Called once from `Engine::create`; each installer idempotent | P0 (file and call), lower gates (one line each), X-margen (final order, removal of duplicate registrations) | every layer installed before the first `Page`/`Document`; double installation is a no-op (G6 O5) |
| S14 | margen.h mixes the host contract with Engine/Page | `include/margen/host.h` (D5) | P0 (split), HB (crate) | every includer compiles unchanged |
| S15 | the tools link the integrated archives through CMake (`margen_COMMON_SOURCES`); there is no crate-built engine | `margen` crate links the composed crates; `margen-tools` crate builds the unchanged tool sources (`reftest.cpp`, `features.cpp`, `snapshot_tool.cpp`, `drive.cpp`, `render.cpp`, `smoke.cpp`, `view.cpp` through pageview) against it into `build/pipeline/bin/` (section 6) | MF, PH, X-margen | tools behave identically (they only use `margen.h` and `RenderPage.h`) |
| S16 | each crate vendors its own native closure; composed, a TU vendored twice is a duplicate definition, and a TU no crate vendors is an undefined symbol | partition check (5.4): every native TU of every crate's `MANIFEST.tsv` exactly once across the workspace; every TU the integrated tools link maps to exactly one crate; no global symbol defined in two crate archives | P0 (tool), X-* (fix), Z (gate) | the pipeline links the same code the integrated engine links |
| S17 | process-global state initialized by the integrated engine's single link (WTF main thread, `ThreadGlobalData` slots of G2 S13, `FontCache`, platform strategies, settings defaults) | each global has exactly one owner crate (the partition guarantees one definition); initialization order is the composition root's: WTF (margen-wtf) → platform strategies (pagerun embedding) → paint backend → layers | X-margen | same initialization order as `Engine::create` today |

### 3.1 Interface sketches (P0)

```cpp
// dom/AccessibilityLayer.h (domtree; G1 D11 rules)
namespace WebCore {
class AXNotificationSink; class Document; class Element; class VisibleSelection; class Node; class IntRect;
struct SimpleRange; struct ScrollRectToVisibleOptions;

// What accessibility needs from the interaction runtime. Implemented by pagerun (page/AccessibilityRuntimeHostImpl.cpp).
class AccessibilityRuntimeHost : public AbstractCanMakeCheckedPtr {
public:
    virtual ~AccessibilityRuntimeHost() = default;
    virtual RefPtr<Document> mainFrameDocument() const = 0;
    virtual RefPtr<Element> focusedElementInAnyFrame() const = 0;
    virtual bool isFocusedAndActive(const Document&) const = 0;
    virtual double loadingProgress() const = 0;
    virtual bool setFocused(Element&) = 0;
    virtual bool pressElement(Element&) = 0;                       // body of today's AccessibilityObject::press runtime half
    virtual VisibleSelection selection(const Document&) const = 0;
    virtual void setSelection(Document&, const VisibleSelection&) = 0;
    virtual bool setSelectedRange(Document&, const std::optional<SimpleRange>&) = 0;
    virtual bool insertText(Document&, const String&) = 0;
    virtual bool replaceSelectionWithText(Document&, const String&, bool selectReplacement, bool smartReplace) = 0;
    virtual void clearText(Element&) = 0;
    virtual Vector<SimpleRange> misspellingRanges(const SimpleRange&) const = 0;
    virtual std::optional<SimpleRange> markedTextRange(const Document&) const = 0;
    virtual void scrollRectToVisible(Element&, const IntRect&, const ScrollRectToVisibleOptions&) = 0;
    // P0A completes the list from the 71 seams (exact signatures copied from the call sites).
};

class AccessibilityLayer {
public:
    virtual ~AccessibilityLayer() = default;
    virtual std::unique_ptr<AXNotificationSink> createSink(Document& topDocument, AccessibilityRuntimeHost&) = 0;
};
WEBCORE_EXPORT void registerAccessibilityLayer(AccessibilityLayer&);   // idempotent for the same layer
WEBCORE_EXPORT AccessibilityLayer* accessibilityLayer();               // null: accessibility not composed
}

// page/embedding/PageEmbedding.h (pagerun) — plain data in and out; no hostbridge type needs WebCore.
namespace WebCore {
class PageEmbedding {
public:
    static std::unique_ptr<PageEmbedding> create(EmbeddingHost&, int width, int height, float dpr);
    bool loadHTML(const String& content, const URL& baseURL, const String& mimeType);
    void setViewport(int width, int height, float dpr);
    void setMediaFeatures(const EmbeddingMediaFeatures&);
    void layout();                       // settleAndLayout()
    void paint(GraphicsContext&, const IntRect&);   // LocalFrameView::paint → paintcompose
    Document* document() const;          // for docshot and axtree, which the facade calls
    ScrollPosition scrollPosition() const;
    // EMB1/EMB2 add the rest with the Engine.cpp bodies; one operation per margen.h Page operation.
};
}
```

## 4. What the current architecture cannot do as planned, and the refactor that makes it possible

1. **CUT-PLAN puts accessibility inside pagerun.** The rule of direction lists "pagerun (page runtime: Page, Frame, Chrome, loader, editing, events, accessibility)", while the G7 paragraph lists `axtree` as its own crate. Measured, both depend on each other (62 + 71 own seams). **Refactor:** D1 with S1–S6. Decision L2.
2. **The paint stage has no crate.** G6 O1 says the paint step above render is G7 compose code, G5 puts its paint adapters into "G6's paintlist manifest", and paintlist is a leaf below cssmodel. **Refactor:** `paintcompose` (D4, S7, S11, S12). Decision L1.
3. **The facade is the page runtime's embedder.** `Engine.cpp` has 66 WebCore includes and reaches 351 page-runtime nodes directly. A Rust `pagerun` crate would have no API. **Refactor:** D3, S8, S9.
4. **There is no crate-built engine to run the suites on.** All seven tools build from CMake against the archives. **Refactor:** S15, the `margen-tools` crate and `build/pipeline` (section 6).
5. **Composition relies on the linker.** Static initializers, link-time `GraphicsLayer::create`/`ControlFactory::create` selection (G6 S13/S14) and the G5 integration-only registrar compiled into tool sources work only when everything links together. **Refactor:** D2/S13.
6. **Crates vendor overlapping closures.** Nothing checks that the crates partition the engine. **Refactor:** S16.
7. **The integrated engine's include and link numbers for the upper components are dominated by lower-gate couplings** (transitive seams 134–231, mostly G5 compositing and G6 backends). **Refactor:** none in G7; the gate measures "own" and "transitive" separately, and its close depends on G1–G6 (section 7).

## 5. Gate measurement: `scripts/g7-gate.sh [--report-only]`

P0 implements the script. It does not change `symbol-closure.py`: a helper `scripts/g7-closure.py` imports its graph functions (as G2's measurement helper did) and adds the boundary-as-dead-end mode, a graph that includes the Margen tool objects, and the per-component reports. Artifacts go to `build/closure/g7/` with git HEAD and build identity. The graph cache is private (`build/closure/g7-graph.pkl`), rebuilt for the selected build. `BUILD_DIR` selects the tree (default `build/cut`).

### 5.1 Link (integrated build)

Components, roots and forbidden sets as in sections 0 and 1.1 (the regexes are in `~/briefs/g7-files/run.sh` and `run2.sh`; P0 copies them into the script). The pagerun set is G1's PAGE regex without the accessibility alternatives plus the loading runtime. The AX set is the accessibility class list (from `accessibility/**`, not the `AX` prefix; G3 C10's false positives are allowed by `^WebCore::AX[A-Za-z]+(Text|Label|Description|String)\(`). The GPU set is G6's `gpu-rx` (until G6 Z, then G6's `pixpaint-gpu` manifest classes). Skia classes are forbidden for pagerun, axtree, docshot and paintcompose except under textshape (G6 D3).

**Pass:** own seams 0 for pagerun (today 94), axtree (71), docshot (0), paint driver (10), paintcompose roots (`paint/compose` entry points, P0 records the baseline); transitive seams 0 for each (today 231, 196, 134, 231); facade: no GPU-set symbol in the closure of a build without the `gpu` feature (today 184 in the full profile, where GPU is compiled).

### 5.2 Include (per translation unit)

`scripts/g7-includes.py [--report-only] [FILE...]`: the per-TU scan of `extract-native.py` with the engine's flags over the manifests `docs/cut/G7-{pagerun,axtree,docshot,paintcompose,stylecompose,margen,pageview}-sources.txt`. A pagerun TU fails on accessibility, docshot, facade, `platform/graphics/skia/**` (pixpaint) and GPU headers; axtree and docshot fail on pagerun headers (by manifest, so data headers already relocated by Z-D do not count), each other's and the facade's; the facade's native shim fails on any `WebCore/` header that is not a public crate API header listed in its manifest; pageview fails on any engine header. No allowlist. **Pass:** 0 (today: axtree 575 deps in 8 objects, pagerun 474 in 48, docshot 60, facade n/a, pageview 0; P0 records the per-TU baseline).

### 5.3 Isolation (crates)

`scripts/check-isolation.sh` for each G7 crate with its declared dependencies (G4 P0's fail-closed wrapper is reused once it exists: at least one test binary that links the crate's shim entry points; isolation runs are serialized because the helper uses fixed `/tmp` paths):

- `hostbridge`: forbidden `WebCore::|WTF::|bmalloc` (no native code at all), deps none.
- `docshot`: forbidden `WebCore::(Page|LocalFrame|LocalFrameView|FrameLoader|EventHandler|Editor|FrameSelection|AXObjectCache|Accessibility[A-Za-z]*)\b|Margen::Engine|GraphicsContextSkia|Gr[A-Z]|skgpu`, deps `domtree cssstyle rendertree boxlayout` and their lower crates.
- `axtree`: forbidden the pagerun set, `Margen::`, Skia (except textshape), GPU; deps as docshot.
- `stylecompose`: forbidden the pagerun set, the AX set, Skia, GPU; deps `cssstyle rendertree boxlayout domtree`.
- `paintcompose`: forbidden the pagerun set, the AX set, `GraphicsContextSkia|ImageBufferSkia|PathSkia|Sk[A-Z]` (no raster backend), GPU unless `--features compositing`; deps `rendertree boxlayout paintlist textshape imgcodec`.
- `pagerun`: forbidden the AX set, `Margen::Snapshot`, `GraphicsContextSkia|SkiaPaintBackend|Sk[A-Z]` outside textshape, GPU; deps everything below except axtree/docshot/pixpaint.
- `margen`: features `default` (CPU) must contain no GPU-set symbol; `--features gpu` must; no JSC, no network library (`check-phase1.sh` D2/D3 criteria on the pipeline binaries).
- `pageview`: its own objects (`nm -u` of the pageview archive) reference no `WebCore::`/`WTF::` symbol.

**Pass:** ISOLATION OK for each, sizes recorded.

### 5.4 Partition

`scripts/g7-partition.py`: (a) collect every crate's `MANIFEST.tsv` native TU list; each TU appears in exactly one crate; (b) `nm --defined-only` over every crate's native static archive: no global symbol defined twice (weak/COMDAT template instances excepted, as the linker accepts them); (c) the integrated tools' link inputs (`ninja -t deps`/`-t inputs` for `margen_drive`, `margen_features`, `margen_reftest`, `margen_snapshot`, `margen_render`, `margen_smoke`, `margen_view`) mapped to source TUs: each linked TU is in exactly one crate or in `docs/cut/G7-unlinked.txt` with a reason (only TUs the pipeline provably does not reach, e.g. the fuzz drivers). **Pass:** 0 duplicates, 0 unmapped.

### 5.5 Parity

`scripts/g7-parity.sh [--tier quick|full] [--profile full|core]` (package PH; section 6). **Pass:** every suite's pipeline pass list equals the integrated pass list of the same commit, the ratchet against the golden is GREEN, snapshot and drive outputs are byte-identical, viewer checks pass with the pageview binary.

Script changes: new `g7-gate.sh`, `g7-closure.py`, `g7-includes.py`, `g7-partition.py`, `g7-parity.sh`, `g7-parity-compare.py`, `docs/cut/G7-*-sources.txt`, `docs/cut/G7-unlinked.txt`. At Z: `g7-gate.sh` without `--report-only`, wired into `check-quick.sh` after the lower gates' steps (link, include, partition), and `g7-parity.sh --tier full` into `check-full.sh`.

## 6. The crate pipeline and the parity harness

### 6.1 Pipeline

```
hostbridge ─────────────────────────────────────────────┐
margen-wtf · webnames · gfxtypes · paintlist · textshape · imgcodec · margen-skia · pixpaint   (support / G2 / G6)
cssparse (cssmodel native) · resload                                                    (G2)
domtree · markdom · svgdom                                                              (G3)
cssstyle                                                                                (G4)
rendertree · boxlayout                                                                  (G5)
stylecompose · paintcompose                                                             (G7 crates from G4/G5/G6 sources)
axtree · docshot                                                                        (G7)
pagerun  (runtime + embedding: PageEmbedding, host adapters → hostbridge)               (G7)
margen   (composition root, Rust API, C ABI, margen.h)  ── margen-tools (Phase 1 tools)  (G7)
pageview (SDL window host: hostbridge implementation + margen)                          (G7)
```

A page operation in the pipeline: `margen::Page::load_html` → `PageEmbedding::loadHTML` (pagerun) → `FrameLoader`/`DocumentWriter` → `markdom` parses into a `domtree::Document` (G3 D13) → `PageEmbedding::layout` → `DocumentUpdateDriver` (stylecompose) resolves style (`cssstyle`) and builds/updates renderers (`rendertree`), layout (`boxlayout`) → `paint` → `paintcompose::paintDocument` records into `paintlist`'s `GraphicsContext` backed by `pixpaint`'s raster `ImageBuffer` (installed backend) → `Bitmap`. `snapshot` calls `docshot::capture(Document&, viewport)`; `accessibility_tree` calls axtree's dump over the document's `AXNotificationSink`-created cache.

The Rust API of `margen` mirrors `margen.h` one to one (`Engine::new`, `set_resource_provider`, `set_host_client`, `create_page`; `Page::load_html`, `set_viewport`, `set_media_features`, `layout`, `paint`, `dump_layout`, `accessibility_tree`, `snapshot`, `snapshot_json`, the interaction operations under feature `interaction`, scrolling, `seek_animations`, `set_force_standards_mode`, `set_overlay_scrollbars_hidden`). It calls a C ABI (`margen_c.h`, shim `crates/margen/shim/margen_c.cpp`) that wraps the C++ API. Features: `interaction` (= `MARGEN_INTERACTION`), `gpu` (= full profile's `USE(MARGEN_GPU)`), `tools`. The examples of ARCHITECTURE-PHASE2 order-of-work step 5 that need the whole pipeline (`render-png`, `inspect-layout`, `interactive-view`) live in `crates/margen/examples/` (X-margen); `parse-dom` and `resolve-css` belong to G3/G4.

### 6.2 Harness

1. **Pipeline tools.** `crates/margen-tools` compiles the unchanged tool sources (`reftest.cpp`, `features.cpp`, `snapshot_tool.cpp`, `drive.cpp`, `render.cpp`, `smoke.cpp`, `PngWriter.cpp`, `FileProvider.cpp`, `RenderPage.cpp`) with the `cc` crate against `margen`'s headers. Each tool's `main` is renamed by `-Dmain=margen_<tool>_main`, and a Rust `[[bin]]` calls it, so the binaries are exactly the C++ tools. `scripts/g7-parity.sh` copies them as `build/pipeline/bin/margen_{reftest,features,snapshot,drive,render,smoke}`; `pageview` builds `build/pipeline/bin/margen-view`. The existing scripts select binaries through `BUILD_DIR`, so `BUILD_DIR=build/pipeline scripts/run-reftests.sh …` and `scripts/run-features.sh` run unchanged.
2. **Integrated mode (transitional, D8).** Until the lower crates exist, `margen` has a feature `integrated-link` whose build script links the CMake archives of `$MARGEN_INTEGRATED_BUILD` instead of the crates. It lets MF, PH and the Rust API be built and tested now, and it proves the harness end to end (integrated-vs-integrated must be identical). X-margen deletes it.
3. **Runs and comparisons** (`scripts/g7-parity-compare.py`):
   - reftests: `--tier quick|full`; pipeline `pass.txt` == integrated `pass.txt` of the same commit (both directions; the integrated run is taken from `check-full` of the same build, or run by the script), and `ratchet.py check` against `tests/golden/reftest-pass.txt` GREEN; per-test result lines (`results.tsv`) equal, including fuzzy metadata.
   - features: F01–F29 (`tests/golden/features-pass.txt`, 29 lines), `results.tsv` equal; core profile (`--profile core`: `margen` without `interaction`/`gpu`) against `features-core.txt`.
   - snapshot: `margen_snapshot --sections all` over `tests/samples/*.html` and the quick reftest inputs: byte-identical FlatBuffers and JSON between integrated and pipeline.
   - drive: there is no stored drive corpus today (`margen_drive` reads commands on stdin). PH adds `tests/parity/drive/*.drive` (new G7 test inputs, not golden lists): load/dump/click/key/type/IME/focus/selection/clipboard/pickers/seek/fragment/media/pixel over `tests/samples/*.html`. Integrated and pipeline stdout must be byte-identical.
   - render: `margen_render` PNGs of `tests/samples/*.html`: identical bytes.
   - viewer: `scripts/check-viewer.sh` with `BIN=build/pipeline/bin/margen-view` (headless screenshots and scripted session).
   - phase-1 criteria on pipeline binaries: no JSC symbols, no network libraries, no socket (`check-removed.sh d2`, `check-network.sh` pointed at the pipeline binaries).
4. **Determinism.** Two pipeline runs of the full tier give identical results (`check-phase1.sh` D7 rule), so a difference to the integrated run is a pipeline defect, not noise.

## 7. Order of work and dependencies

| Step | Waits for | Why |
|---|---|---|
| P0 (tooling, manifests, composition root, `Engine.cpp` split, `host.h`, workspace stubs) and P0A (accessibility interfaces) | nothing | new files; `Engine.cpp` split is mechanical; the two are disjoint |
| AXR1, AXR2, AXN1, AXN2, LFV | G7 P0, P0A | disjoint files |
| DS, HB, EMB1, EMB2, SK, PH | G7 P0 | disjoint files |
| MF | G7 P0, HB | the Rust API uses `hostbridge` |
| OVL | G7 P0, G6 P0 (`PaintBackend.h`) | adds `releaseMemory` to G6's interface |
| AXD, R7 | G1 Z-D | Z-D relocates data headers and owns the relocation convention |
| AN | G3 animation package and G5 hand-off of the `KeyframeEffect` callers | file owners |
| X-stylecompose | G4 R and P12 (`cssstyle` exists), G3 Z2 (`domtree`), G5 N1/N2 (`rendertree`, `boxlayout`) | crate deps |
| X-paintcompose | G5 N1/N2, G6 Z (`paintlist`, `textshape`, `imgcodec`) | crate deps |
| X-axtree-docshot | G3 Z2, G4 P12, G5 N1/N2, AXR*, AXN*, AXD, DS | crate deps; own cuts |
| X-pagerun | all X above, G2 Z (`resload`), EMB*, OVL, LFV, R7 | crate deps |
| X-margen | X-pagerun, G6 Z (`pixpaint`, `margen-skia`), MF, PH, pageview | composition |
| Z | everything; G1–G6 closed | strict gate, full parity |

G7's tail (X-*, Z) is the critical path of the whole project: it needs every lower crate. Everything that does not need them is front-loaded into packages that start now.

## 8. Open decisions for the lead

- **L1. `paintcompose`.** A G7 crate for the paint stage above render: the paint driver split from `LocalFrameView::paint`, G5's `paint/g5/**` renderer paint bodies, the painters and `PaintInfo` that G6 owns as files, and the compositing attachments (G5 D3) under a `compositing` feature. G5's sentence "consumed by G6's paintlist source manifest" becomes "consumed by paintcompose's manifest". File ownership is unchanged. *Recommended:* paintlist cannot hold render-typed code and stay a leaf below cssmodel (G6 O1).
- **L2. pagerun and axtree are siblings.** Record in CUT-PLAN that accessibility is not part of pagerun: pagerun reaches it only through `AXNotificationSink`, axtree reaches the runtime only through `AccessibilityRuntimeHost`, the facade registers accessibility. *Recommended.* Alternative: axtree above pagerun (axtree may call pagerun). That is less work (the 71 axtree seams stay) but makes accessibility unusable without the interaction runtime and leaves 62 pagerun → AX seams through the registry anyway.
- **L3. The embedding layer is pagerun's** (D3): `Engine.cpp`'s WebCore bodies and the Margen clients/strategies become pagerun's `page/embedding/` code; the facade shim includes no engine-internal header. *Recommended*, because otherwise the `pagerun` crate has no callable API and the facade is a second page runtime.
- **L4. One composition root**, `Source/Margen/MargenComposition.cpp` (D2). Lower gates put their installer calls there, one line each (additions only), instead of `Engine.cpp`; G7 X-margen fixes the final order. *Recommended*; please forward this to the G3–G6 package owners (G4 P0's "single Engine bootstrap hook", G6 O5's process-init install, G5's integration registrar, G3 O6).
- **L5. Parity definition** (D6): exact equality with the integrated run of the same commit plus the golden ratchet; byte-identical snapshot, drive and render outputs. *Recommended.*
- **L6. Transitional `integrated-link` feature** in the `margen` crate so the facade and harness can start now (D8); deleted in X-margen. *Recommended.*
- **L7. Profiles.** `margen` default features = CPU-only core runtime without interaction; `interaction` and `gpu` features reproduce the full profile. The full-profile parity run uses `--features interaction,gpu`; the core run uses no features against `features-core.txt`. *Recommended.*
- **L8. Accelerated animation (S12).** G7 owns the upper factory (paintcompose `compositing`), G3 owns `KeyframeEffect.cpp` and applies the caller patch. This answers G5 decision 5. *Recommended.*
- **L9. Shared files.** G7 P0 adds all G7 crates to the workspace `Cargo.toml` at once (stub crates), so later G7 packages never edit `members`. `Engine.cpp` stays G7's (EMB1/EMB2); other gates' bootstrap edits go to `MargenComposition.cpp` (L4). The Margen `CMakeLists.txt` lines for new Margen sources (`MargenComposition.cpp`, `EngineInteraction.cpp`, `page/embedding/*` via `Sources.txt`) are G7 P0's P0b wiring commit.

## Appendix: how it was measured

On the container, in `~/briefs/g7-files/`:

```sh
find ~/projects/g1-zb/build/g1/Source/Margen/CMakeFiles/margen_drive.dir -name '*.o' > margen-objs.txt
python3 g7graph.py ~/projects/g1-zb/build/g1 graph.pkl margen-objs.txt      # engine archives + Margen objects
bash run.sh     # g3measure.py runs: {pagerun,axtree,docshot}-{own,all}.txt, facade-gpu.txt, paintdrv-all.txt (*-own here hit the cap)
bash run2.sh    # g7measure.py (stop nodes as dead ends): pagerun-own, axtree-own, docshot-own, facade-edges, paintdrv-own
python3 g7inc.py ~/projects/g1-zb/build/g1 ~/projects/g1-zb/webkit/Source > inc-now.txt   # Ninja include census
```

The authoritative own-seam numbers are from `run2.sh` (`g7measure.py`). The `-all` (transitive) numbers are from `run.sh`.

## Lead decisions (2026-12-01)

Binding; recorded here as received.

- All recommendations of section 8 are approved:
  - L1: create the `paintcompose` crate for the paint step above render.
  - L2: `pagerun` and `axtree` are siblings. `docs/CUT-PLAN.md`'s layer order is updated to match (G7 P0).
  - L3: the embedding code becomes pagerun's.
  - L4: one composition root, `MargenComposition.cpp`.
  - L5: parity means exact equality with the integrated run on the same commit.
  - L6: a temporary `integrated-link` mode in the `margen` crate.
  - L7: the profile and feature mapping as proposed.
  - L8: G7 owns the accelerated-animation factory.
  - L9: shared-file ownership as proposed.
- G4 bootstrap: G7 P0 calls `WebCore::StyleCompose::initializeG4StyleServices()` (G4 P0, PR #23) from `MargenComposition.cpp`, right after `ensurePlatformStrategiesInstalled()`. It is not added to `Engine.cpp`.

## P0 deviations

Measured by G7 P0 on its own build tree (`build/g1` of the `g7-p0` worktree, after merging `rust-workspace` at `ddc2c673`: G1 Z-C and G2 P5 merged). Where this section and the text above differ, this section is current.

### Composition root

- `Margen::composeEngine()` is called inside `Engine::create`'s one-time process initialization (`std::call_once`), right after `ensurePlatformStrategiesInstalled()`, and not literally as the first statement of `Engine::create`. The installers need WTF and the platform strategies (S17 order: WTF, platform strategies, paint backend, layers), the lead placed the G4 bootstrap right after `ensurePlatformStrategiesInstalled()`, and `call_once` gives "called once" for free. It still runs before the first `Page`.
- The slot list in `MargenComposition.cpp` orders G4 first (lead decision), then G6's backend, G3's DOM layers, G5's stage attach, P0A's accessibility layer and the paintcompose factories (OVL, AN). X-margen fixes the final order.
- The G4 call itself: see "G4 bootstrap call" in the PR. It needs `stylecompose/G4StyleServices.h`, which exists only after PR #23 merges.

### `Engine.cpp` split

- `Page::Impl` and `HostCallbackScope` move into `Source/Margen/EngineImpl.h`. `HostCallbackScope` leaves its anonymous namespace (a header type used by two TUs); its body is unchanged.
- `EngineInteraction.cpp` holds every `MARGEN_INTERACTION` operation of `Margen::Page` plus `Page::Impl::openPicker` (the picker half of `Page::Impl`), `toPlatformModifiers`, `KeyInfo`/`keyInfoFor` and `runEditorCommand`, in their original order. The whole TU is under `#if MARGEN_INTERACTION`, so it is compiled (empty) in the core profile too. `Engine::create` keeps its clipboard-bridge and editor-key-handler setup: they are engine lifecycle, not page operations.
- Six WebCore headers used only by the moved code (`HTMLInputElement.h`, `HTMLSelectElement.h`, `PlatformKeyboardEvent.h`, `PlatformWheelEvent.h`, `PlatformMouseEvent.h`, `UserGestureIndicator.h`) move with it. `Engine.cpp`'s other includes are unchanged (EMB1/EMB2 remove them with the bodies).

### `host.h` and `EmbeddingHost.h`

- `include/margen/host.h` holds `PageId`, `ResourceKind`, `ResourceResult`, `ResourceProvider`, `Modifier`, `MouseButton`, `NavigationRequest`, `PickerKind`/`PickerOptionFlag`/`PickerRequest`/`PickerResult`, `HostClient`, `Bitmap` and `MediaFeatures`, unchanged and in their original order. The profile block (`MARGEN_INTERACTION` from `MARGEN_PROFILE_CORE`) moves with them because `host.h` needs it. `MouseAction` and `KeyAction` stay in `margen.h` (they are page API, not in D5's list).
- `page/embedding/EmbeddingHost.h` is `Margen::ClientHost` renamed into namespace `WebCore`. Its two parameter types, `PickerSpec` and `PendingPicker`, move with it (also into `WebCore`). `MargenClients.h` keeps `Margen::ClientHost`, `Margen::PickerSpec` and `Margen::PendingPicker` as `using` aliases, so every Margen source compiles unchanged. It names the host contract as `Margen::PageId`, `Margen::HostClient` and so on from `<margen/host.h>`.
- No WebCore TU includes `EmbeddingHost.h` yet. WebCore's include path does not contain `Source/Margen/include`. Adding that path would change every WebCore compile command and invalidate the shared compiler cache, so the first `page/embedding/*.cpp` (EMB1, or R7) should add it only to those sources (for example with `set_source_files_properties(... INCLUDE_DIRECTORIES ...)`). The header is published through `Headers.cmake` (`<WebCore/EmbeddingHost.h>`).

### Gate (`scripts/g7-gate.sh`)

- **Paint driver.** Until LFV moves the driver, the paintcompose roots are `Margen::Page::paint` and `LocalFrameView::paint`, and the forbidden set is AX, Skia and GPU (the design's "paint driver" measurement). Pagerun and `Margen::` cannot be forbidden while the driver is `LocalFrameView::paint`, because every path would be cut at the root. LFV switches the roots to the `paint/compose` entry points and adds the pagerun and Margen sets. `LocalFrameView::paint` is not a global definition in the graph, so the root count is 1, as in the design measurement.
- **Facade.** Two measurements: `inventory` (every engine directory is a boundary; the seams are the docshot calls) and `gpu` (the GPU set in the facade's closure). Strict mode fails the GPU set only on a core-profile build (`MARGEN_PROFILE_CORE` in `CMakeCache.txt`), as 5.1 requires "no GPU-set symbol in a build without the `gpu` feature".
- **Includes.** The scan works per TU (`-MM -MG`), using the compile command of a WebCore unified TU for WebCore files and of `margen_drive`'s `Engine.cpp` for Source/Margen. Two shared preludes are neutral: `Source/Margen/config.h` and `platform/PlatformExportMacros.h`. The design gives no rule for `margen-tools`, so P0 applies pageview's rule to it: only margen API headers, hostbridge and its own headers. `Source/Margen/MargenResources.h` is classified as pagerun (the loader strategy's resource-provider form) and tagged `api`. The facade may include it, but tools and pageview may not.
- **Partition.** (b) needs crate archives, and the G7 crates have no native code before X-*, so (b) reports "not run". For (c), the owners of a TU are the draft manifests: the seven G7 manifests, the G2 cssmodel manifest (as crate `cssparse`) and the vendored crates' `sources.txt`. Unified sources are expanded to their member files.
- **Run time.** About 5 minutes on the build container: graph parse about 30 s (cached), 10 closure measurements over 3 workers, about 380 TU scans.

### Manifests

- Classification is by directory per section 0, with G1's model rules taken from `check-layer-includes.py`: `page/csp/**`, `VisualViewport`, `Screen`, `UserStyleSheet`, `SecurityOrigin*`, `loader/cache/**`, `ImageLoader`/`LinkLoader` and the editing `MODEL` stems are not pagerun. Data headers still in `page/` or `loader/` count as pagerun until G1 Z-D or AXD moves them. That is the design's "by manifest" rule.
- Source/Margen: 50 files, each classified exactly once. The pagerun embedding gets `MargenClients`, `MargenEditing`, `MargenLoaderStrategy`, `MargenPlatformStrategies`, `MargenPasteboardStrategy`, `MargenClipboard.h`, `MargenResources.h` and `WebKitDefaults`. Docshot gets `snapshot/**`; its `SnapshotCapture.h` and `SnapshotModel.h` are tagged `api`. Margen gets `Engine*`, `Internal.h`, `MargenComposition`, `RenderPage`, `FileProvider`, `PngWriter`, `config.h` and `margen.h`, and `host.h` is tagged hostbridge. margen-tools gets `drive`, `features`, `feature_images.h`, `reftest`, `render`, `smoke` and `snapshot_tool`. Pageview gets `view*` and `popup*`. `G7-unlinked.txt` takes `fuzz_html.cpp` and `g1_plumbing.cpp`.
- `stylecompose` copies the existing entries of G4's `G4-compose-sources.txt` from `g4-p0` (PR #23, not merged yet) and adds the pattern `stylecompose/*`. G4 owns that list.
- `paintcompose` lists patterns. `paint/compose/*` and `paint/g5/*` are still empty. The painters and `PaintInfo` that G6 owns as files are included, and the G5 D3 compositing attachments carry the `compositing` tag. G5 and G6 confirm the painter list when their manifests close.

### Baselines (P0, `g7-gate.sh --report-only`)

Link (seams; plain closure / code after cuts):

| Component | Roots | Own | Transitive | Plain | Own after cuts | Transitive after cuts |
|---|---|---|---|---|---|---|
| pagerun | 16 | **94** | 231 | 22.51 MB | 3.41 MB | 21.41 MB |
| axtree | 451 | **71** | 186 | 22.49 MB | 1.76 MB | 19.57 MB |
| docshot | 3 | **0** | 123 | 19.05 MB | 0.60 MB | 18.75 MB |
| paint driver (paintcompose roots) | 1 | **10** | 231 | 22.47 MB | 1.38 MB | 21.37 MB |
| facade | 64 | inventory 7 (docshot calls) | GPU set 184 | 22.83 MB | 0.78 MB | 22.60 MB |

The design measured transitive axtree 196 and docshot 134 (docshot plain 22.58 MB). G1 Z-C (merged since) removed `SVGImage` → AX/page and `createPotentialAccessControlRequest` → `Page`, which accounts for the difference. The own seams are unchanged: 94/71/0/10.

Include (per TU, file/header violations; `g7-includes.py --report-only`):

| Component | TUs scanned | TUs with a violation | Violations | Distinct headers | By layer |
|---|---|---|---|---|---|
| pagerun | 277 | 181 | 909 | 51 | axtree 596, GPU 287, pixpaint 23, margen 3 |
| axtree | 63 | 55 | 2,434 | 114 | pagerun 2,401, GPU 33 |
| docshot | 2 | 1 | 59 | 59 | pagerun 55, axtree 2, pixpaint 1, GPU 1 |
| paintcompose | 14 | 14 | 561 | 50 | pagerun 532, axtree 14, GPU 12, pixpaint 3 |
| stylecompose | 6 | 6 | 201 | 38 | pagerun 192, axtree 5, GPU 4 |
| margen (facade) | 6 | 3 | 1,083 | 662 | WebCore 893, pagerun 168, axtree 20, GPU 2 |
| margen-tools | 6 | 5 | 6 | 3 | pagerun 4, WebCore 2 |
| pageview | 6 | 1 | 1 | 1 | pagerun 1 (`MargenResources.h` through `FileProvider.h`) |
| **total** | 380 | 266 | **5,254** | | |

The facade rows are `Engine.cpp` 652, `EngineInteraction.cpp` 430, `RenderPage.cpp` 1 (`platform/graphics/FontRenderOptions.h`), and 0 for each of `FileProvider.cpp`, `PngWriter.cpp` and `MargenComposition.cpp`. The margen-tools rows are `MargenResources.h` through `FileProvider.h` (drive, reftest, render, snapshot_tool) and `smoke.cpp`'s two WebCore headers (`MIMETypeRegistry.h`, `ThreadGlobalData.h`). In the pagerun rows, `margen` 3 is the embedding including `margen/margen.h` where `margen/host.h` is enough. The design's 1.2 table counts Ninja per-object records of unified objects, so its numbers are not comparable with these per-TU ones. These are the gate's baseline.

Partition: (a) 188 native TUs in 3 crates (margen-wtf 178, htmlparse 6, cssparse 4), 0 duplicates. (b) not run. (c) The seven tools link 1,716 objects, which hold 3,785 TUs. 961 of them are mapped (cssparse 408, pagerun 270, margen-wtf 178, axtree 59, paintcompose 14, margen 6, margen-tools 6, pageview 6, htmlparse 6, stylecompose 6, docshot 2), 2,824 are unmapped and 0 have more than one owner. Most of the unmapped TUs belong to lower-gate manifests that do not exist yet: skia 840, platform/graphics 346, dom 181, style 171, libpas 157, svg 138, html 135, rendering 129, … (full list in `build/closure/g7/g7-partition.txt`).

### Running the profile check from a shared-env worktree

`scripts/check-profiles.sh` runs `scripts/configure.sh --profile core`, and that honours an exported `BUILD_DIR`. With `~/g1env.sh` sourced (`BUILD_DIR=$PWD/build/g1`), the core configure therefore rewrites the package's full tree as core. Run the check with `BUILD_DIR` unset and `build/htmlcss` pointing at the package tree (`ln -s g1 build/htmlcss`). `check-viewer.sh` also reads `build/htmlcss`. P0 did this. Nothing in the scripts was changed.

### PR #24 gate review corrections (2026-12-02)

The six binding review findings are fixed in the gate tooling. The engine sources and golden lists are unchanged by these fixes. The branch first merged `origin/rust-workspace` (G3 P0 and G5 P0) in `95616e5e`.

1. The driver requests native/static archive discovery. Partition checks all static archives in the configured tools' link inputs and all discovered workspace Cargo native outputs, recording each archive's owner and provenance. Native owners are required by `native/sources.txt` or Cargo's `links` declaration. Missing native owners are explicitly unavailable evidence and cannot pass strict mode. Missing selected static inputs fail even in report mode. Discovery searches `CARGO_TARGET_DIR` (default `target`) and `build/cargo`; ambiguous Cargo variants fail. `G7_ARCHIVE_INVENTORY` can select an authoritative JSON mapping of native crate names to archive-path lists; it must cover every required native owner. The regressions build two real archives defining the same strong symbol, and run the actual gate driver with otherwise-clean duplicate/unavailable-evidence fixtures.
2. Textshape owns the font implementations classified in `G7-textshape-backend-sources.txt` (the approved G6 draft ownership snapshot), including the private FontCache slot and HarfBuzz callbacks. Its internal font-backend edges and Skia-internal CPU edges are permitted per G6 D3. Traversal continues through them: GPU edges, direct upper-component Skia access, and non-font WebCore raster backend access remain forbidden. This snapshot is classification metadata, not an extraction manifest; G6's final textshape manifest supersedes it when extraction lands.
3. Link objects and common Margen compile flags use the configured `margen_snapshot` target in core and `margen_drive` in full. Objects come from Ninja link inputs, so stale disabled-tool objects cannot supply evidence. Include scanning expands configured unified-source members and includes WebCore TUs compiled directly into tools (G5's registrar). Other ports and disabled tools are listed explicitly as unconfigured. Viewer sources use their tool's actual SDL flags.
4. More specific manifest patterns take precedence independently of file order. Conflicting owners and equally specific conflicting tags fail. `PageOverlayCompositing.cpp` receives `compositing` and may include GPU headers under that feature.
5. Every required root expression must match; a forbidden root is an error. The inherited/inline `LocalFrameView::layout` and non-global `LocalFrameView::paint` entries are explicitly optional. Recursive layout and `Margen::Page::paint` remain required. Core disables the interaction roots (`EventHandler`, `Editor::Command`, `FocusController`).
6. Include scans no longer use `-MG`. Missing headers fail with their names, including report mode. Every emitted dependency must exist before classification; existing generated headers may remain neutral.

Run the regressions with `python3 scripts/g7-selftest.py` (eight cases, covering all six findings).

Corrected link baselines, measured on the merged tree with identical build inputs before/after the rule correction:

| Component | Full own (unchanged) | Full transitive before | Full transitive corrected | Core own | Core transitive |
|---|---:|---:|---:|---:|---:|
| pagerun | 94 | 231 | 217 | 94 | 210 |
| axtree | 71 | 186 | 172 | 71 | 165 |
| docshot | 0 | 123 | 109 | 0 | 102 |
| paintcompose | 10 | 231 | 217 | 10 | 210 |

Facade inventory remains 7 seams. The GPU measurements are 184 (full) and 111 (core); the core check now runs on its actual built target, rather than requiring drive objects. These are existing P0 couplings, not a strict pass.

| Component | Configured TUs scanned | Violating TUs | File/header violations |
|---|---:|---:|---:|
| pagerun | 270 | 179 | 906 |
| axtree | 59 | 53 | 2346 |
| docshot | 2 | 1 | 59 |
| paintcompose | 15 | 15 | 564 |
| stylecompose | 6 | 6 | 201 |
| margen | 6 | 3 | 1083 |
| margen-tools | 6 | 5 | 6 |
| pageview | 6 | 1 | 1 |
| **Total** | **370** | **263** | **5166** |

The scan lists 11 unconfigured port/profile TUs explicitly. The earlier include baseline scanned unbuilt ports with `-MG`, so its total is not an equivalent configured-TU measurement. G5's tool-owned registrar is included (3 pagerun header violations).

Partition: 6 selected static archives checked with `nm`; 0 duplicate strong symbols; native archive evidence explicitly unavailable for cssparse, htmlparse, margen-wtf. There are 0 duplicate native TUs and 0 multiply owned linked TUs; 3794 linked TUs, 2832 unmapped pending lower-gate extraction manifests.

Verification on the merged tree:

- All eight regressions pass; Python compilation, shell syntax and `git diff --check` pass.
- Full-profile build: `margen_render margen_reftest margen_features margen_snapshot margen_drive margen_smoke margen_g1_plumbing`; final log lines: `[541/541] Linking CXX executable bin/margen_drive`, `build finished in 132s`.
- Quick tier on a freshly deleted reftest manifest: `golden: 480 current: 484 lost: 0 newly passing: 4`, ratchet GREEN; F01–F29 pass (`29 passing, 0 failing`); `QUICK TIER OK`.
- Core build: `margen_snapshot margen_features margen_smoke`, 411 steps, `build finished in 902s`. All core closure components run successfully (730 objects, 9 required pagerun roots). Core Engine/EngineInteraction/snapshot-capture/serialization include scans run successfully: 4 TUs, 912 existing violations in 3 TUs. No drive target/objects are required.
- `g7-gate.sh --report-only` completes with exit 0. Its report remains RED for P0 couplings, unmapped lower TUs and unavailable native archives; the strict-driver regressions prove those missing archives cannot silently pass. Full artifacts are preserved in `build/closure/pr24-full/`; core link/include evidence is in `build/closure/pr24-core/`.
- G1 link remains GREEN (0 PAGE cuts; STOP cuts 343/340/340/0); include violations remain 378. G2 link counts remain 37 css / 48 resload seams; includes remain 17,970 violations in 266/408 TUs.
- No C++ was changed by the review fixes; the binding conditional full-tier rerun therefore does not apply. Golden lists, tolerances, harnesses and check scripts are unchanged. No new P0b wiring commit or cross-package patch was needed.

Re-verification at `c59a8e62` (2026-12-02): the eight regressions fail on the pre-fix scripts (`95616e5e`: 2 failures, 5 errors; only the helper case for configured unified members passes there) and pass on the fixed scripts. `g7-gate.sh --report-only` on the full tree reproduces the table above. The complete driver on the core tree (`BUILD_DIR=build/profile-core`, no `margen_drive` configured) exits 0 with link counts 94/210, 71/165, 0/102, 10/210 and facade GPU 111, includes 4866 violations in 246/346 configured TUs, and partition 3451 linked TUs (2513 unmapped), 0 duplicate symbols, native evidence unavailable. Quick tier on a freshly deleted manifest: `golden: 480 current: 484 lost: 0`, F01–F29 29 passing, `QUICK TIER OK`. Artifacts: `build/closure/v2-full/`, `build/closure/v2-core/`.

### P0A review corrections (PR #28, 2026-12-02)

- **Host lifetime.** The `AccessibilityRuntimeHost` is process-lifetime: one stateless instance, installed once by AXN1, never torn down. `AXObjectCache::runtimeHost()` carries a debug ASSERT behind `runtimeHostIsAlwaysSet`, which AXN1 enables. The two page-free operations are a separate interface, `AccessibilityPageFreeOperations`, registered by `composeEngine()` and never null afterwards. AXN1 merges before AXR1/AXR2 (see `G7-packages.md`).
- **Transitional violations (a lower file includes an accessibility header; each is removed by the named package, none is allowlisted).**

  | File | Include | Removed by |
  |---|---|---|
  | `dom/ARIARoles.cpp` | `accessibility/AccessibilityRole.h` (the role enum; includes only `<cstdint>`) | done: the lead moved the whole header (pure enum) to `dom/AccessibilityRole.h` at the P0A merge; no violation remains |

  `dom/AXTextChange.h` now also defines `VisiblePositionIndex` and `VisiblePositionIndexRange`, moved unchanged from `accessibility/AXObjectTypes.h`, which includes it; this is a lower-layer definition and adds no accessibility include to a lower file.
- **Sink additions after review.** `onTopDocumentLoaded`/`onNonTopDocumentLoaded` operations; static dom-level reads `accessibilityEnhancedUserInterfaceEnabled()`, `isIsolatedTreeEnabled()` and `shouldSpellCheck()` beside `accessibilityEnabled()`; `AXTextReplacement::replacedRange`.
- **ATSPI.** This build has `USE_ATSPI 1`, so `AccessibilityRuntimeHost::accessibilityRootObject` is compiled and linked.
