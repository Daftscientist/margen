# Plan: `pagerun`

> Written on 2026-12-16 from the state of the tree at that time; line numbers refer to that tree. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence. In particular: there is no `margen` facade, `hostbridge`, `pageview` or `margen-tools` crate (where this plan gives them files or work, that goes to the crate that uses it, and each crate defines its own small host interface); `platsupport` content goes into `margen-wtf`; and the branch `rust-workspace` is now `main`. Effort estimates are rough working hours.

> **Update 2026-12-16 (supersedes parts of this plan):** `pagerun` must know nothing about windows, event loops or the operating system, so the same document runs in a native window, embedded in another application, on a remote surface or headless. Its embedding layer takes plain data (viewport, scale, input in document coordinates, time, fetched bytes) and returns plain data and callback requests (repaint areas, next wake-up, cursor, pickers, clipboard, drag, navigation). The platform-specific parts of `webkit/Source/Margen` (pasteboard and clipboard strategy, desktop defaults, the SDL viewer) go to host adapters, not into this crate. There is no `hostbridge` crate; `pagerun` declares its own host callbacks. See [ARCHITECTURE.md](../ARCHITECTURE.md#hosts-windows-and-platforms-stay-outside).

## Purpose

The interaction runtime above render and compose. It covers page/** (minus the DOM and render models that G1 Z-D moved out), loader/** except loader/cache, the editing runtime (Editor, FrameSelection, edit commands), history/**, events, focus, drag, scrolling and page overlays. It also owns the embedding layer: PageEmbedding with plain-data operations, plus the WebCore client and strategy adapters that speak pagerun's own host interface. It must not reach axtree, docshot, pixpaint/Skia or the GPU module, or any window or platform code.

## Depends on

- margen-wtf
- cssparse
- domtree
- markdom
- svgdom
- (not `hostbridge`, which was dropped: pagerun declares its own host interface)
- stylecompose
- paintcompose (without the compositing feature)
- resload (not yet a workspace crate)
- cssstyle (not yet a workspace crate)
- rendertree (not yet a workspace crate)
- boxlayout (not yet a workspace crate)
- paintlist (not yet a workspace crate)
- textshape (not yet a workspace crate)
- imgcodec (not yet a workspace crate)

## Where its code comes from

- webkit/Source/WebCore/page/** (177 manifest entries at top level, minus page/csp, VisualViewport, Screen, UserStyleSheet and SecurityOrigin*, which are not pagerun per G7-design 'P0 deviations')
- webkit/Source/WebCore/page/scrolling/** (72 entries). page/scrolling/coordinated/** (22) and page/skia/MemoryReleaseSkia.cpp must leave pagerun or go behind a feature (OVL)
- webkit/Source/WebCore/page/svgimage/** (SVGImage, SVGImageForContainer, SVGImageClients.h)
- webkit/Source/WebCore/page/embedding/** (today only EmbeddingHost.h; PageEmbedding.{h,cpp} still to come)
- webkit/Source/WebCore/page/*PageRuntime.cpp split TUs: DocumentPageRuntime.cpp, HitTestResultPageRuntime.cpp, RenderTreeAsTextPageRuntime.cpp, SettingsBasePageRuntime.cpp, editing/EditingStylePageRuntime.cpp
- webkit/Source/WebCore/loader/** except loader/cache/** (89 + archive 9 + mhtml 4 + icon 2 + soup 1)
- webkit/Source/WebCore/editing/** (126 entries: the runtime. The DOM editing model is in dom/editing and the layout-dependent model in rendering/editing, both below pagerun)
- webkit/Source/WebCore/history/** (15)
- webkit/Source/Margen/{MargenClients,MargenEditing,MargenLoaderStrategy,MargenPlatformStrategies,MargenPasteboardStrategy,WebKitDefaults}.{h,cpp}, MargenClipboard.h, MargenResources.h (13 manifest entries, to be moved to page/embedding/ by R7)
- the embedding bodies of webkit/Source/Margen/Engine.cpp (644 lines) and EngineInteraction.cpp (425 lines), to move into page/embedding/PageEmbedding.cpp (EMB1/EMB2)
- generated Settings.cpp (from Scripts/SettingsTemplates/Settings.cpp.erb, which defines Settings::create(Page*) at :68)
- authoritative manifest: docs/cut/G7-pagerun-sources.txt (565 lines, about 237 .cpp files, about 107.6k lines of C++)

## Status before this plan

The gate is G7 (docs/cut/G7-design.md, docs/cut/G7-packages.md). Only the preparation has merged: G7 P0 (#24, gate tooling, manifests, MargenComposition.cpp, the Engine.cpp/EngineInteraction.cpp split, page/embedding/EmbeddingHost.h) and G7 P0A (#28, dom/AccessibilityLayer.h, page/AccessibilityRuntimeHostImpl.cpp, and the new AXNotificationSink operations such as onPageLoadProgress, onDragEvent, handleScrolledToAnchor and onScrollbarUpdate, all present in dom/AXNotificationSink.h but with no caller yet). None of the pagerun cut packages has started: AXN1, AXN2, LFV, EMB1, EMB2, OVL, AXD, R7, SK and X-PR. Evidence: page/PageRuntimeServicesProvider.cpp:99-101 still does makeUnique<AXObjectCache>; 18 pagerun .cpp files still include AXObjectCache.h; page/embedding/ holds only EmbeddingHost.h; paint/compose/ does not exist; Engine.cpp:354-415 still calls ImageBuffer::create, view->paint, Snapshot::capture and AXObjectCache::enableAccessibility. X-PR's prerequisites in the plan are 'after G2 Z and every X above' plus EMB*, OVL, LFV and R7. Baselines in G7-design, P0 table: pagerun own seams 94, transitive 231, include violations 909 in 181 TUs (axtree 596, GPU 287, pixpaint 23, margen 3). G7 P0 maps 270 TUs to pagerun. Lower gates: G2 Z (#55) and G2 L (#58) merged, but there is no resload crate. G3 Z2 (#61) produced domtree, markdom and svgdom, whose test binaries do not link yet. The G4 packages up to P11b/P10 merged, but there is no cssstyle crate. G5 P0 through B2 merged (latest #65), but N1/N2 (rendertree and boxlayout crates) have not. G6 has only P0 (#25). crates/pagerun today is 4 lines of doc comment: no build.rs, no native/, no links key, no dependencies.

## Status notes

### 2026-12-17: package pagerun-prep (branch agent/pagerun-prep)

The crate is not created yet. Of the crates pagerun needs, only margen-wtf, cssparse, domtree, markdom, svgdom and webnames exist, and rendertree only as the render-stage contract; resload, cssstyle, boxlayout, paintlist, textshape, imgcodec, stylecompose and paintcompose do not. A `crates/pagerun` build would have nothing to link against, so this package did the cuts that need no missing crate.

Done (all in `webkit/`, except the two domtree headers):
- **Accessibility through the sink only (AXN1, AXN2, the accessibility half of LFV).** `PageRuntimeServicesProvider::createAXSink` asks the registered accessibility layer for the sink (MargenComposition.cpp registers `axtreeLayer()` before the first Page) and passes the process-lifetime `pagerunAccessibilityRuntimeHost()`; it never constructs AXObjectCache, and `AXObjectCache::runtimeHostIsAlwaysSet` is now true. ChromeClient, EventHandler (one `onDragEvent` call instead of five), FocusController, InteractionRegion, RemoteFrame, RemoteFrameView, Page, FrameLoader, DocumentPageRuntime, PrintContext and LocalFrameView call `document.axSink()` operations under the same null checks and in the same order. Page's accessors are `existingAXSink()` and `ensureAXSink()`, LocalFrameView's is `axSink()`. The editing runtime (Editor, EditCommand, CompositeEditCommand, TypingCommand, ReplaceSelectionCommand, FrameSelection, TextCheckingHelper, AppendNodeCommand, atspi/FrameSelectionAtspi.cpp) uses the sink too: `AccessibilityReplacedText` became the plain data `AXTextReplacement` (captured by `captureTextReplacedByEdit`, posted by `postTextReplacementForAccessibility`), and the replaced or deleted text comes from the sink's new `accessibilityText(range)`. FrameSelectionAtspi.cpp no longer holds AT-SPI code, so it stays in the editing runtime.
- **domtree headers (commit "domtree: the accessibility sink speaks the page runtime's vocabulary").** `dom/AXNotificationSink.h` defines `AXLoadingEvent` (moved from AXObjectCache.h), adds `TextCompositionState` (AXObjectCache converts it to its own `CompositionState`) and `accessibilityText`. `dom/AccessibilityLayer.h` drops the `USE(ATSPI)` host operation `accessibilityRootObject`. No crate implements either interface, so no crate code changed with them.
- **The runtime host names no accessibility class.** AccessibilityRuntimeHostImpl lost `accessibilityRootObject` and its AccessibilityRootAtspi.h include. Page still stores the AT-SPI root for the bridge, as an opaque weak pointer that only the bridge's files build and read.
- **Document's accessibility accessors.** `Document::existingAXObjectCache()` and `Document::axObjectCache()` are now defined in accessibility/AXObjectCache.cpp, next to their only users, instead of in page/DocumentPageRuntime.cpp. The declarations stay in dom/Document.h until the axtree plan replaces them with free functions.
- **AX data headers (part of AXD).** AccessibilityRemoteToken.h moved from accessibility/ to dom/ (git mv, plus the `wtf/ProcessID.h` include it was missing). RemoteFrame.h and RemoteFrameClient.h forward-declare `InheritedFrameState` instead of including AXObjectTypes.h. EditCommand.h and FrameSelection.h take `AXTextStateChangeIntent` from SetSelectionOptions.h. InteractionRegion.cpp and TextManipulationController.cpp map ARIA roles with dom/ARIARoles.h.
- **Memory release (part of OVL).** `PaintBackend::releaseMemory(Critical)` (does nothing by default) and `releaseBackendMemory()` (does nothing without a backend); `SkiaPaintBackend::releaseMemory` holds the body of page/skia/MemoryReleaseSkia.cpp, which is deleted. The page runtime no longer reaches Skia.
- **Removed as dead code:** `Page::accessibilityTreeData(IncludeDOMInfo)` and `Page::clearAccessibilityIsolatedTree()`, WebKit-process APIs with no caller in this tree; the sink's `treeData()` gives the same data (docs/DECISIONS.md, 2026-12-17).
- **Settings::create(Page*)** was settled on main by #79 (the page half of the generated settings stays with pagerun), so nothing was left to do here.

Evidence:
- Includes of accessibility/ headers from page/, loader/ (without loader/cache), editing/ and history/: 35 in 28 files on main, 1 now (ChromeClient.cpp, AXSearchManager.h, only under `PLATFORM(MAC)`, never built here). No file there includes AXObjectCache.h, AXObjectCacheInlines.h, AXIsolatedTree.h or AccessibilityRootAtspi.h. Measured with `grep -rnE '#include [<"](WebCore/)?<name>\.h'` against the header names in accessibility/. The only Skia include left there is page/scrolling/coordinated/ScrollerCoordinated.cpp (main: that file and MemoryReleaseSkia.cpp).
- `scripts/margen-vendor --syntax-check-built --bundles` over page/, editing/, loader/, history/, accessibility/, Source/Margen, PaintBackend.cpp and SkiaPaintBackend.cpp (base: main at #88): checked 400, failed 0. The 4 failures it reports (SnapshotSerialize.cpp, InsertListCommand.cpp, FrameDestructionObserver.cpp, LocalFrame.cpp) are in scripts/native/syntax-baseline.txt and fail the same way on main. Six baseline entries now pass: AXObjectCache.cpp, DictationCommand.cpp, TextInsertionBaseCommand.cpp, TypingCommand.cpp, LocalFrameView.cpp and MemoryRelease.cpp (they gained the includes they relied on).
- `margen-build domtree markdom svgdom` (main at #88): the same as main (each builds; each test binary fails to link on the same missing symbols of the crates below, as on main).

Remains, and why:
- **Lower crates (no cut possible):** pagerun's code still includes rendering/, style/ and platform/graphics headers; it links only once resload, cssstyle, boxlayout, paintlist, textshape and imgcodec exist.
- **Document members defined in DocumentPageRuntime.cpp** (implicitClose, open, cookies, prepareMouseEvent and the rest): moving them behind a document service changes domtree's Document.h and Document.cpp, and the plan asks to agree that split with the domtree link-failure work first.
- **Page overlays (rest of OVL) and the paint driver (LFV):** PageOverlayController is GraphicsLayer orchestration throughout, and `LocalFrameView::paint` drives RenderLayer painting. Both cuts move code into paintcompose, which does not exist. paintcompose sits below pagerun, so the overlay-layer interface must be paintcompose's (not page/PageOverlayLayers.h as written above), with an overlay-data interface that pagerun implements; that is a design for the paintcompose package. page/scrolling/coordinated/** must also leave pagerun's manifest.
- **Embedding API (EMB1, EMB2) and R7:** not started. PageEmbedding is the crate's public API; its bodies come out of Engine.cpp and paint through paintcompose. Nothing can link or test it until the lower crates exist, and the old integrated build that exercised Engine.cpp no longer builds, so the move could only be syntax-checked. It belongs with the crate's creation and its tests (tests/lifecycle.rs and the rest).
- **Composition:** pagerun still installs some layers itself (PageRuntimeServicesProvider's one-time registration of the DOM layers and the SVG image factories, reached from a static initialiser). Turning these into installer functions called by the composition root changes start-up order for every program that creates a Page; only the crate's own test composition can check that, so it goes with the crate.
- **CachedResourceLoader ownership:** #88 moved the request's page-runtime half (header updates, insecure-request upgrade) to `loader/CachedResourceRequestRuntime.{h,cpp}`, which is pagerun's. Who owns `CachedResourceLoader.cpp` itself (still in loader/cache) remains the lead's decision.
- **Records outside this package:** docs/cut/G7-pagerun-sources.txt still lists page/skia/MemoryReleaseSkia.cpp; docs/cut/G7-axtree-sources.txt lists accessibility/AccessibilityRemoteToken.h, now dom/AccessibilityRemoteToken.h; scripts/native/syntax-baseline.txt still lists the six files that now pass.

## Dependencies to cut

### Lower crates do not exist

**Evidence.** Cargo.toml workspace members have no resload, cssstyle, rendertree, boxlayout, paintlist, textshape or imgcodec. Pagerun .cpp files include 65 distinct rendering/ headers, 239 times in total: RenderView.h in 20 files, HitTestResult.h 18, RenderElement.h 15, RenderLayer.h 9, RenderLayerCompositor.h 6. They also include rendering/editing 110 times (TextIterator.h 23, VisibleUnits.h 20), style/ 32 times (StyleResolver.h 8), stylecompose/StyleTreeResolver.h 4 times and platform/graphics 143 times (58 headers). Measured by include scan over docs/cut/G7-pagerun-sources.txt.

**Cut.** No cut inside pagerun. Pagerun must not vendor these TUs, because the partition rule is one owner per TU (G5-design S12). Its native build can only be linked once G2's resload crate, G4 R/P12 (cssstyle), G5 N1/N2 (rendertree, boxlayout) and G6 Z (paintlist, textshape, imgcodec) produce crates with links metadata. Until then pagerun's cargo build is limited to a header-only and embedding-host slice (see risks).

### pagerun calls accessibility directly (notifications)

**Evidence.** AXObjectCache.h is included by page/{ChromeClient,EventHandler,FocusController,InteractionRegion,LocalFrameView,PageRuntimeServicesProvider,RemoteFrame,RemoteFrameView}.cpp, loader/FrameLoader.cpp, editing/{AppendNodeCommand,CompositeEditCommand,EditCommand,Editor,FrameSelection,ReplaceSelectionCommand,TextCheckingHelper,TypingCommand}.cpp and editing/atspi/FrameSelectionAtspi.cpp (18 files). page/PageRuntimeServicesProvider.cpp:99-101 constructs AXObjectCache.

**Cut.** G7 S1/S2: callers use document.axSink() with the AXNotificationSink operations that P0A already declared. createAXSink returns accessibilityLayer() ? layer->createSink(document, host) : nullptr. Split: AXN1 (page/ and loader/), AXN2 (editing/), LFV (LocalFrameView). editing/atspi/FrameSelectionAtspi.cpp moves to axtree, or behind an onSelectionChanged sink operation.

### pagerun's AccessibilityRuntimeHost implementation names an AX class

**Evidence.** page/AccessibilityRuntimeHostImpl.cpp:6-8 includes AccessibilityRootAtspi.h under USE(ATSPI), and :219 returns AccessibilityRootAtspi*. This was added by P0A and is not covered by design S3.

**Cut.** Move accessibilityRootObject(Document&) out of the host: axtree's AXAccessibilityLayer keeps the per-document AT-SPI root map. Alternatively, the host returns an opaque AccessibilityRootHandle* that is only forward-declared in dom/AccessibilityLayer.h.

### Document members defined in a pagerun file (one class split across two crates)

**Evidence.** page/DocumentPageRuntime.cpp:463-1112 defines Document::implicitClose, open, existingAXObjectCache, axObjectCache, window, prepareMouseEvent, attachToCachedFrame, canNavigate, cookie/setCookie and others. domtree's vendored dom/Document.cpp:2931 calls implicitClose() but domtree has no definition of it.

**Cut.** Move these bodies to pagerun-owned free functions or a DocumentPageRuntime service object reached through DocumentServicesProvider/DocumentHost (a dom-level interface that pagerun's PageRuntimeServicesProvider implements). Document keeps only forwarding members whose definitions live in domtree. Remove existingAXObjectCache/axObjectCache in favour of axSink(). Agree this with the team fixing the domtree link failures.

### Settings::create(Page*) ownership

**Evidence.** Scripts/SettingsTemplates/Settings.cpp.erb:68 defines Settings::create(Page*); its only caller is page/Page.cpp:348. The generated Settings.h is vendored in crates/cssparse/native/generated/WebCore/DerivedSources/Settings.h. domtree's test link fails on this symbol.

**Cut.** Generated Settings.cpp and Page-backed settings construction are pagerun-owned (pagerun native/generated/). domtree reaches settings only through SettingsBase or document setting facts and must not reference Settings::create.

### pagerun to GPU and Skia (page overlays, memory release, coordinated scrolling)

**Evidence.** page/PageOverlayController.h:28 and :42 derive from GraphicsLayerClient; PageOverlayController.cpp:70-71 and :199 call GraphicsLayer::create. page/skia/MemoryReleaseSkia.cpp. page/scrolling/coordinated/* (22 files). The design counts 32 seams and 137 GPU header dependencies.

**Cut.** G7 S7/OVL (startable now; G6 P0 #25 has merged). New page/PageOverlayLayers.h (abstract) with a factory installed by the composition root. The GraphicsLayer implementation moves to paint/compose/PageOverlayCompositing.cpp (paintcompose, compositing feature). Add PaintBackend::releaseMemory(Critical, Synchronous) in platform/graphics/PaintBackend.h; the Skia body moves to SkiaPaintBackend. Coordinated scrolling registers through the GPU module and leaves the pagerun manifest.

### No callable embedding API; Engine.cpp (the old C++ embedding layer) drives runtime internals

**Evidence.** webkit/Source/Margen/Engine.cpp (644 lines, 78 includes) includes AXObjectCache.h:22, FrameLoader.h:50 and RenderTreeAsText.h:63. It calls ImageBuffer::create at :354, view->paint at :357, Snapshot::capture(*frame, ...) at :379 and AXObjectCache::enableAccessibility() at :415. EngineInteraction.cpp includes EventHandler.h. page/embedding has only EmbeddingHost.h.

**Cut.** G7 S8: page/embedding/PageEmbedding.{h,cpp} with plain-data operations (create(EmbeddingHost&, w, h, dpr), loadHTML, setViewport, setMediaFeatures, layout, paint(GraphicsContext&) through paintcompose, document(), scroll, focus, input, IME, editing commands, clipboard, pickers, visitedLinksChanged, seekAnimations). Bodies move unchanged out of Engine.cpp. EMB1 takes lifecycle, load, layout, viewport and settings; EMB2 takes input, IME, focus, editing and clipboard. The snapshot and accessibility calls stay with whoever composes the crates (the program or a host adapter), not in pagerun; the G7 design put them in a facade crate, which was dropped.

### Embedding adapters live in Source/Margen and depend on the old embedding layer's types

**Evidence.** 13 pagerun manifest entries under Source/Margen (MargenClients.cpp 442 lines, WebKitDefaults.cpp 2136, MargenLoaderStrategy.cpp 178, MargenPlatformStrategies.cpp 105, MargenPasteboardStrategy.cpp 91, MargenEditing.cpp 139). EmbeddingHost.h includes <margen/host.h> from webkit/Source/Margen/include/margen/host.h, which hostbridge does not ship yet (crates/hostbridge is a stub). G7-design P0 measured 3 'margen' violations from the embedding including margen.h where host.h is enough.

**Cut.** G7 S9 and R7: git mv into page/embedding/; include only pagerun's own host interface header. (The original plan had a `hostbridge` crate export margen/host.h; that crate was dropped, so pagerun declares the host interface itself.)

### Paint driver inside LocalFrameView

**Evidence.** Engine.cpp:357 view->paint(buffer->context(), ...) goes into LocalFrameView::paint (pagerun) and then into RenderLayer painting. LocalFrameView.cpp also includes AXObjectCache.h. Pagerun includes RenderLayerCompositor.h (6 files) and RenderLayerBacking.h (3).

**Cut.** G7 S11/LFV: paint/compose/DocumentPainter.{h,cpp} (paintcompose) takes the render-tree half of paintContents. LocalFrameView keeps scrollbars, the scroll corner, overlays and paint timing, and calls paintDocument. Compositor access goes through paintcompose's compositing attachment interface, not RenderLayerCompositor.h.

### Loader / resload boundary (CachedResourceLoader)

**Evidence.** docs/cut/G2-resload-handoff.md:35 assigns CachedResourceLoader.cpp and CachedResourceRequest.cpp request building to G7 pagerun. Both are still in webkit/Source/WebCore/loader/cache/ and absent from G7-pagerun-sources.txt.

**Cut.** Lead decision before X-PR. Either add them to the pagerun manifest (move to loader/), or split out the Document- and FrameLoader-dependent request building so that resload keeps a runtime-free CachedResourceLoader. One owner either way.

### Composition and registration

**Evidence.** webkit/Source/Margen/MargenComposition.cpp:30-37 installs the paint backend, registerEngineDOMLayers, the G5 stage attach, registerAccessibilityLayer(axtreeLayer()) and registerAccessibilityPageFreeOperations(pagerunAccessibilityPageFreeOperations()). G5-design:84 says G5IntegratedStageRegistration.cpp is compiled directly into tool sources.

**Cut.** pagerun exposes installer functions and installs nothing itself (D2). Its cargo tests use a test-only composition in tests/common/compose.rs that calls the lower crates' explicit attach APIs (stylecompose, rendertree, boxlayout, paintcompose) as dev-dependencies, with no axtree and no pixpaint.

## Ready to start

Yes.

### Waits for

- Ready now: the pagerun-side cut packages AXN1, AXN2, LFV, EMB1, EMB2 and OVL (G6 P0 #25 has merged). Their file sets do not overlap, so they can run as six parallel agents. None of them touches a file vendored by an existing crate, except the Document/AccessibilityLayer edits noted above.
- (Dropped: the `hostbridge` crate. Pagerun's EmbeddingHost.h declares the host interface itself.)
- AXD and R7: G1 Z-D has merged (#30); they wait only for AXN1/AXN2 and EMB1/EMB2 respectively.
- domtree, markdom and svgdom test links fixed: the other team's current work. Settings::create(Page*) and the DocumentPageRuntime split must be agreed with them.
- resload crate (G2 Z #55 and G2 L #58 merged, but there is no crate in the workspace)
- cssstyle crate (G4 R + P12)
- rendertree and boxlayout crates (G5 N1/N2)
- paintlist, textshape and imgcodec crates (G6 Z)
- stylecompose crate (X-SC) and paintcompose crate (X-PC, which also needs LFV, OVL and AN)
- SK (C ABI and Rust bindings pattern for pagerun)
- X-PR proper: vendoring the pagerun native tree needs the configured whole-engine build dir (build/htmlcss) for extract-native.py and for generated Settings.cpp

## First task

Package AXN1 plus the AX-host cleanup: cut pagerun's page/ and loader/ code off the accessibility implementation, so a later pagerun crate links without axtree.

Context: Margen repository, branch main. Read CLAUDE.md, docs/cut/WORKFLOW.md, docs/cut/G7-design.md sections 0-3 (S1, S2, S3) and 'P0 deviations', and docs/cut/G7-packages.md (the AXN1 section, the 'Merge order' note and the table 'P0A operations that no caller uses yet'). G7 P0A (#28) already declared the sink operations in webkit/Source/WebCore/dom/AXNotificationSink.h: onPageLoadProgress, onPageLoadComplete, onDragEvent, handleScrolledToAnchor, onScrollbarUpdate, onTopDocumentLoaded, onNonTopDocumentLoaded, accessibilityEnhancedUserInterfaceEnabled, isIsolatedTreeEnabled and others. It also added the forwarding overrides in accessibility/AXObjectCache.cpp, plus dom/AccessibilityLayer.h with registerAccessibilityLayer/accessibilityLayer(). Nothing calls them yet.

Files, all pagerun-owned and none vendored by an existing crate. Do not edit LocalFrameView.cpp (package LFV) or editing/** (package AXN2).
1. page/PageRuntimeServicesProvider.cpp:99-101. createAXSink keeps the AXObjectCache::accessibilityEnabled() and document.frame() tests but returns accessibilityLayer() ? accessibilityLayer()->createSink(document, runtimeHost) : nullptr, and drops the AXObjectCache.h include. Check that MargenComposition.cpp:36 already registers axtreeLayer() before the first Page, so integrated behaviour is unchanged.
2. Switch every direct AXObjectCache use to document.axSink() operations, null-checked exactly where existingAXObjectCache() was checked, keeping call order and guards. The files are page/ChromeClient.cpp, page/EventHandler.cpp (dispatchDragEvent → onDragEvent; the two accessibilityEnhancedUserInterfaceEnabled reads), page/FocusController.cpp, page/InteractionRegion.cpp, page/RemoteFrame.cpp, page/RemoteFrameView.cpp, page/Page.cpp (progressEstimateChanged/Finished → onPageLoadProgress/onPageLoadComplete; doAfterUpdateRendering → isIsolatedTreeEnabled), loader/FrameLoader.cpp and page/DocumentPageRuntime.cpp (implicitClose → onTopDocumentLoaded/onNonTopDocumentLoaded; prepareForDocumentDestruction). Remove AXObjectCache.h, AXObjectCacheInlines.h and AXIsolatedTree.h from each file. If a needed operation is missing, add it in a separate 'P0b:' commit to AXNotificationSink.h plus an AXObjectCache override. That header is vendored by crates/domtree, so re-run scripts/vendor-crates.sh domtree on the build container and scripts/check-vendored-snapshots.py.
3. page/AccessibilityRuntimeHostImpl.{h,cpp}: remove the AccessibilityRootAtspi.h include (lines 6-8) and accessibilityRootObject() (line 219). Move that lookup into axtree's AXAccessibilityLayer, or make it an opaque forward-declared handle in dom/AccessibilityLayer.h, and update its AX callers.

Done criteria:
(a) grep finds no 'AXObjectCache.h|AXObjectCacheInlines.h|AXIsolatedTree.h|AccessibilityRootAtspi.h' include in page/*.cpp or loader/*.cpp, except LocalFrameView.cpp.
(b) python3 scripts/g7-includes.py --report-only shows pagerun's accessibility-header count strictly lower than the 596 baseline in G7-design's P0 table; record before and after. scripts/g7-closure.py shows pagerun own seams below 94.
(c) margen-build margen-wtf cssparse htmlparse domtree markdom svgdom: same results as before (no test weakened; any re-vendored snapshot is committed with the P0b commit).
(d) The comparison monolithic build and scripts/check-quick.sh are GREEN, with the accessibility F-tests and accessibilityTree() outputs unchanged and the golden lists untouched.
(e) The PR description lists every P0b commit and the include and seam counts, per WORKFLOW.md.

Parallelism: AXN2 (editing/**), LFV (page/LocalFrameView.cpp + paint/compose/DocumentPainter), EMB1/EMB2 (page/embedding/PageEmbedding from Engine.cpp) and OVL (PageOverlayController, MemoryReleaseSkia, scrolling/coordinated) touch disjoint files and should be dispatched to separate agents at the same time.

## Tests to add

- tests/lifecycle.rs: PageEmbedding::create(800x600, dpr 1) with a mock host implementing pagerun's host interface, then load_html('<title>t</title><p>x') and settle. Check document() is a domtree::Document, title == 't', and that dropping the page runs host callbacks in order (deferHostCall semantics)
- tests/load.rs: a subresource (<link rel=stylesheet>, <img>) requests go through the mock host's resource callback in document order with the resolved base URL. Covers the MargenLoaderStrategy path
- tests/layout.rs: after layout(), an element's bounding box from the domtree handle equals expected integer geometry; setViewport and setMediaFeatures re-layout
- tests/scroll.rs: loading '#frag' scrolls to the anchor; programmatic scroll clamps to the content size
- tests/history.rs: two loads followed by back and forward give the right BackForwardList state; visitedLinksChanged re-evaluates :visited
- tests/input.rs (feature interaction): a mouse click on <a href> calls the host navigation-policy callback once, deferred; a key event into a focused <input> changes its value; IME composition start, update and commit
- tests/editing.rs (feature interaction): selectAll then copy sends the selected text to the clipboard host callback; a paste command inserts the text; undo restores it
- tests/focus.rs: tab order through a form; a FocusController change calls AXNotificationSink::onFocusChange on a fake AccessibilityLayer registered by the test (so AX notifications are checked without axtree)
- tests/ax_host.rs: AccessibilityRuntimeHostImpl answers (selection, focusedElementInAnyFrame, loadingProgress, pressElement) on a live page, and gives detached answers without a page
- tests/paint.rs: paint() into paintlist's recording GraphicsContext produces a non-empty display list with the expected fill rects. No raster backend is linked
- tests/isolation.rs: nm over the pagerun static archive and the test binary finds no AXObjectCache, AccessibilityObject, Margen::Snapshot, GraphicsLayer, SkSurface/Sk[A-Z], TextureMapper or CoordinatedPlatformLayer symbol, and nothing defined by more than one crate archive
- C++ unit test shim (shim/pagerun_tests.cpp, called from Rust): EmbeddingHost picker open and close, and deferHostCall reentrancy (the host destroys the page inside a callback)

## Files outside the crate that change

- webkit/Source/Margen/Engine.cpp, EngineInteraction.cpp, EngineImpl.h, Internal.h (EMB1/EMB2: bodies move out; Engine becomes a thin owner of PageEmbedding)
- webkit/Source/Margen/MargenClients.{h,cpp}, MargenEditing.{h,cpp}, MargenLoaderStrategy.{h,cpp}, MargenPlatformStrategies.{h,cpp}, MargenPasteboardStrategy.cpp, MargenClipboard.h, MargenResources.h, WebKitDefaults.{h,cpp} (git mv to WebCore/page/embedding/ in R7)
- webkit/Source/Margen/CMakeLists.txt and webkit/Source/WebCore/Sources.txt / CMakeLists.txt (new page/embedding and paint/compose sources)
- webkit/Source/Margen/MargenComposition.cpp (new installer calls: overlay-layer factory, paint backend memory release)
- webkit/Source/WebCore/page/PageRuntimeServicesProvider.cpp (createAXSink through accessibilityLayer())
- webkit/Source/WebCore/page/AccessibilityRuntimeHostImpl.{h,cpp} and dom/AccessibilityLayer.h (remove AccessibilityRootAtspi; domtree must be re-vendored if AccessibilityLayer.h changes)
- webkit/Source/WebCore/dom/AXNotificationSink.h (only if a new operation is needed; it is vendored in crates/domtree/native, so it needs a domtree re-vendor and scripts/check-vendored-snapshots.py)
- webkit/Source/WebCore/accessibility/AXObjectCache.{h,cpp} (overrides forwarding the new sink operations), editing/atspi/FrameSelectionAtspi.cpp (moves to axtree)
- webkit/Source/WebCore/dom/Document.h and dom/Document.cpp (DocumentPageRuntime member split; vendored by domtree)
- webkit/Source/WebCore/page/PageOverlayController.{h,cpp}, new page/PageOverlayLayers.h, new paint/compose/PageOverlayCompositing.cpp (paintcompose)
- new webkit/Source/WebCore/paint/compose/DocumentPainter.{h,cpp} (paintcompose, LFV)
- webkit/Source/WebCore/platform/graphics/PaintBackend.h (releaseMemory) and platform/graphics/skia/SkiaPaintBackend (body of page/skia/MemoryReleaseSkia.cpp)
- AX data headers moved into dom/ by AXD: accessibility/AXObjectTypes.h, AXTextStateChangeIntent.h, the enum part of AccessibilityRole.h (domtree re-vendor)
- webkit/Source/WebCore/loader/cache/CachedResourceLoader.cpp and CachedResourceRequest.cpp (ownership decision with resload)
- docs/cut/G7-pagerun-sources.txt (manifest: drop scrolling/coordinated and skia, add page/embedding, decide CachedResourceLoader)
- scripts/vendor-crates.sh (new pagerun case with --skip-vendored for every lower crate and --exclude for accessibility/, Source/Margen/snapshot, platform/graphics/skia, texmap/), new scripts/native/pagerun.flags and scripts/native/pagerun.sources
- Cargo.toml (workspace: the lower crates must become members first)
- (Dropped: crates/hostbridge.)
- crates/internal/margen-build/src/lib.rs (possibly a helper for non-native include roots such as pagerun's C host header)

## Risks

- The crate cannot be built or tested alone on its real native code until seven lower crates exist (resload, cssstyle, rendertree, boxlayout, paintlist, textshape, imgcodec), and stylecompose/paintcompose stop being stubs. The only honest interim slice is the embedding-host adapter (EmbeddingHost.h needs only the host interface header, which pagerun now declares itself, and std headers). Vendoring the missing layers into pagerun would break the one-owner-per-TU partition and the 'smallest size' goal.
- Overlap with paintcompose: LocalFrameView::paint, the DocumentPainter split, PageOverlayController compositing, and RenderLayerCompositor/RenderLayerBacking (included by 6 and 3 pagerun files). Who owns 'frame-level' versus 'render-tree' paint must be decided per function in LFV. G5 V already moved rendering/LocalFrameViewBase.* and LocalFrameViewLayoutContext.* to rendering (G5-ownership.tsv:322-325).
- Overlap with stylecompose: LocalFrameView::updateLayoutAndStyleIfNeededRecursive and 4 pagerun files including stylecompose/StyleTreeResolver.h. Pagerun must call DocumentUpdateDriver, not the TreeResolver.
- Overlap with axtree: AccessibilityRuntimeHostImpl lives in pagerun but returns AccessibilityRootAtspi*. editing/atspi/FrameSelectionAtspi.cpp is AT-SPI code sitting in the editing runtime.
- Overlap with domtree: page/DocumentPageRuntime.cpp defines Document members (implicitClose, open, cookie, axObjectCache, prepareMouseEvent), and domtree's Document.cpp:2931 calls implicitClose(). The generated Settings::create(Page*) (Settings.cpp.erb:68, caller Page.cpp:348) is one of domtree's current link failures. The other team's fix could put these in the wrong crate unless pagerun's ownership is agreed first.
- Overlap with resload: CachedResourceLoader.cpp and CachedResourceRequest.cpp are assigned to pagerun by G2-resload-handoff.md:35 but are still in loader/cache and not in the pagerun manifest.
- Overlap with Engine.cpp: it still holds the embedding bodies. Until EMB1/EMB2 land, the crate has no API. (G7-design issue 3 warned that a facade would become a second page runtime; the facade has since been dropped.)
- The manifest contains port files that are not built for GTK (page/haiku/*, CaptionUserPreferencesMediaAF.*, page/glib, loader/soup). The vendoring step must use the configured GTK flags, or these will either fail to compile or bloat the crate.
- Vendoring needs the whole-engine configured build dir (extract-native.py -MM scans, generated Settings.cpp and other DerivedSources). It exists only on the old build container, which makes that container a serial bottleneck for X-PR and for every re-vendor of domtree triggered by AXNotificationSink.h or Document.h edits.
- Size: G7-design measured 22.51 MB transitive closure and 3.35 MB own code for pagerun. The interaction and editing runtime (EMB2, editing/** with 126 entries) should go behind a cargo feature (MARGEN_INTERACTION already gates EmbeddingHost.h pickers), so that a core profile build is smaller.
- Behaviour preservation: AX notification order and host-callback deferral (HostCallbackScope/flushHostCallbacks) are easy to break when moving code. Review must check call order and the null-checks around existingAXObjectCache().

## Size

About 60 hours; about 250 C++ files.
