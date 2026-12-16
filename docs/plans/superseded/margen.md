# Plan: `margen`

> **Dropped 2026-12-16: no facade crate; the crates are the API.** Kept for reference: parts of this plan (moving code out of the old C++ embedding layer) still apply to the crates that take that code.


> Written by a planning agent on 2026-12-16 from the state of the tree at that time. Later decisions in [ROADMAP.md](../../ROADMAP.md) and [DECISIONS.md](../../DECISIONS.md) take precedence (in particular: there is no `margen` facade or `hostbridge` crate, and `platsupport` content goes into `margen-wtf`). Line numbers refer to that tree.

## Purpose

The top-level facade: the one composition root that installs every layer once in a fixed order, the public Rust API that mirrors margen.h, its C ABI (margen_c.h), and the C++ API of margen.h for the Phase 1 tools. Per G7 design section 0, it holds no engine internals. Its native code should be at most one C++ shim with no WebCore/ includes, and all real work is delegated to the C ABIs of pagerun, docshot, axtree, stylecompose and paintcompose.

## Depends on

- hostbridge
- pagerun
- docshot
- axtree
- stylecompose
- paintcompose
- margen-wtf
- markdom
- svgdom
- domtree

## Where its code comes from

- webkit/Source/Margen/Engine.cpp (facade remnant: lifecycle logic moves to Rust; WebCore bodies go to pagerun under EMB1)
- webkit/Source/Margen/EngineInteraction.cpp (facade remnant; bodies go to pagerun PageInteraction under EMB2)
- webkit/Source/Margen/EngineImpl.h, webkit/Source/Margen/Internal.h
- webkit/Source/Margen/MargenComposition.{h,cpp} (the composition root; the Rust compose module mirrors it and both call the same per-crate installers)
- webkit/Source/Margen/include/margen/margen.h (public C++ API, tagged api in docs/cut/G7-margen-sources.txt)
- webkit/Source/Margen/config.h (shared prelude, only while any Margen TU still needs cmakeconfig.h)
- NOT owned, though the manifest lists them: webkit/Source/Margen/{RenderPage,FileProvider,PngWriter}.{h,cpp} (tool support, proposed to move to margen-tools); webkit/Source/Margen/include/margen/host.h (hostbridge)

## Status before this plan

G7 gate. Merged: G7 P0 (PR #24, commit 858a93db) added the composition root (webkit/Source/Margen/MargenComposition.cpp, Margen::composeEngine() called inside Engine::create's call_once after ensurePlatformStrategiesInstalled(), Engine.cpp:560-564). It also did the Engine.cpp/EngineInteraction.cpp split, the host.h split, docs/cut/G7-margen-sources.txt and the stub crates/margen. G7 P0A (PR #28, e45798ea) added registerAccessibilityLayer(axtreeLayer()) and registerAccessibilityPageFreeOperations(...) to composeEngine. The G4 bootstrap call is live: stylecompose/G4StyleServices.cpp exists and MargenComposition.cpp:27 calls initializeG4StyleServices.

Not started:
- MF (the margen facade crate package): crates/margen is only Cargo.toml plus a 2-line doc-comment src/lib.rs, with no build.rs, no shim and no tests.
- X-M: not started.
- EMB1/EMB2 (prerequisite): not started. webkit/Source/WebCore/page/embedding/ holds only EmbeddingHost.h, there is no PageEmbedding.*, and Engine.cpp still has 51 <WebCore/...> includes (AXObjectCache.h, LocalFrameView.h, FrameLoader.h, EventHandler.h, ImageBuffer.h, RenderTreeAsText.h...). EngineInteraction.cpp has 18.
- DS (prerequisite): not done. Margen/snapshot/SnapshotCapture.cpp still includes <WebCore/LocalFrame.h>, and Engine.cpp:379 calls Snapshot::capture(*frame, ...).
- The AX dump is still in the facade: Engine.cpp:385-416 has dumpAccessibility(AXCoreObject&) and AXObjectCache::enableAccessibility().
- The G5 stage attach slot in composeEngine is only a comment. G5 stages register through static initializers compiled into margen_COMMON_SOURCES (Source/Margen/CMakeLists.txt:26-31).
- The G6 paint-backend slot is only a comment. The Skia backend installs through a static initializer (SkiaPaintBackend.cpp:143) and from MargenPlatformStrategies.cpp:101.

Lead decision L6 (the temporary integrated-link mode) is approved in G7-design.md but was never built.

## Dependencies to cut

### Facade drives page-runtime internals directly (load, layout, paint target, scrolling, visited links, animation seek, settings)

**Evidence.** webkit/Source/Margen/Engine.cpp: 51 <WebCore/...> includes (lines 20-71). Page::Impl::createWebCorePage (129), settleAndLayout with RunLoop::cycle (182-235), Page::paint creating ImageBuffer and calling LocalFrameView::paint (341-372), applyWebKitDefaults(page->settings()) (150)

**Cut.** EMB1 moves the bodies unchanged into pagerun's page/embedding/PageEmbedding.{h,cpp}. pagerun exports a C ABI: pagerun_page_create(host vtable,w,h,dpr), _load_html, _set_viewport, _layout, _paint_rgba(out), _scroll_*, _seek_animations, _visited_links_changed, _document_handle. The margen Rust API calls only that ABI, and Engine.cpp is deleted from the crate path. Paint returns RGBA from pagerun/paintcompose, so the facade never names ImageBuffer.

### Facade drives interaction runtime (EventHandler, Editor, FocusController, FrameSelection, pickers)

**Evidence.** webkit/Source/Margen/EngineInteraction.cpp: 18 WebCore includes, runEditorCommand, keyInfoFor, openPicker (whole TU under #if MARGEN_INTERACTION)

**Cut.** EMB2 moves the bodies into pagerun PageInteraction and exports pagerun_page_mouse/_wheel/_key/_ime_*/_focus_*/_select_all/_copy/_cut/_paste/_picker_* behind pagerun feature `interaction`. margen feature `interaction` forwards to pagerun/interaction.

### Engine lifecycle installs pagerun-internal process globals (platform strategies, editor key handler, clipboard bridge, resource-provider std::function)

**Evidence.** Engine.cpp:560-590: ensurePlatformStrategiesInstalled(), setEmptyEditorKeyboardEventHandler(&Margen::handleKeyboardEvent), setClipboardBridge(...); Engine.cpp:605-620: Margen::setResourceProvider (MargenResources.h, classified pagerun)

**Cut.** pagerun exports pagerun_install_embedding(const hostbridge_host*) to install the platform strategies, key handler and clipboard bridge, plus pagerun_set_resource_provider(hostbridge provider). margen's Rust Engine::new calls them in S17 order. The GIO setenv block (Engine.cpp:551-557) moves verbatim into Rust, before any thread starts.

### Composition by central registrar in page/ (pagerun links every DOM-level layer)

**Evidence.** webkit/Source/WebCore/page/EngineDOMLayers.cpp:17-32: registerEngineDOMLayers() calls registerStyleLayer, registerRenderLayer, registerAnimationLayer, registerMarkupLayer, registerLinkLoading, registerHTMLMetaCharsetParser, registerSVGNamespace, registerEditorRenderNotifications. It is called from Page.cpp:415, PageRuntimeServicesProvider.cpp:81 and MargenComposition.cpp:33

**Cut.** Each owning crate exports its own idempotent extern "C" installer: markdom_install (markup layer, meta-charset parser), svgdom_install (registerSVGNamespace), stylecompose_install (style layer and G4 services), paintcompose_install / rendertree-side render layer, pagerun_install_link_loading. margen's Rust compose module calls them in one fixed order. MargenComposition.cpp calls the same installers so the monolithic build matches. Remove the Page::Page and registerOnce calls (X-M patch to their owners).

### G5 render-stage installers rely on static initializers (lost or reordered when linked from static archives)

**Evidence.** webkit/Source/WebCore/paint/g5/{a1,a2,b1,b2,p0,v}/*StageRegistration.cpp: `[[maybe_unused]] static const bool registered = [] { registerIntegratedRenderStageInstaller(...); }();`. These are compiled only through margen_COMMON_SOURCES in Source/Margen/CMakeLists.txt:26-31

**Cut.** Replace the six static initializers with one exported paintcompose_install_render_stages() that registers them in an explicit order (G7 S13 slot 'G5 stage attach'). Margen's compose calls it. In a crate archive nothing references these TUs, so today's pattern silently installs no stages.

### Paint backend installed by static initializer and by pagerun's platform strategies

**Evidence.** webkit/Source/WebCore/platform/graphics/skia/SkiaPaintBackend.cpp:143 `const bool didInstallSkiaPaintBackend = [] { installSkiaPaintBackend(); ...}();` and webkit/Source/Margen/MargenPlatformStrategies.cpp:101

**Cut.** Delete both. The raster-backend crate (pixpaint/margen-skia, not yet in the workspace) exports pixpaint_install(), and only margen's compose calls it. pagerun must not reference installSkiaPaintBackend (5.3 isolation forbids SkiaPaintBackend in pagerun).

### Accessibility dump implemented in the facade

**Evidence.** Engine.cpp:21-24 include AXCoreObject.h/AXObjectCache.h/AccessibilityObject.h; Engine.cpp:385-416 dumpAccessibility + AXObjectCache::enableAccessibility()

**Cut.** Move it into axtree as accessibility/AXTreeDump.{h,cpp}, exported as axtree_dump(document handle) -> string. margen calls that with pagerun's document handle. axtree_enable is installed by compose (registerAccessibilityLayer is already in composeEngine).

### Snapshot capture takes LocalFrame

**Evidence.** Engine.cpp:373-379 capturePage -> Snapshot::capture(*frame, sections, w, h, dpr); webkit/Source/Margen/snapshot/SnapshotCapture.cpp includes <WebCore/LocalFrame.h>, LocalFrameInlines.h, DocumentView.h

**Cut.** DS: capture(Document&, SnapshotViewport{w,h,dpr,scrollX,scrollY}, sections) exported as docshot_capture(doc, viewport, sections) -> bytes, plus docshot_to_json. margen fills the viewport from pagerun_page_scroll_position and dump_layout uses docshot_layout_text.

### Tool support reaches engine and pagerun internals

**Evidence.** webkit/Source/Margen/RenderPage.cpp:8,32-34 uses <WebCore/FontRenderOptions.h> singleton (MARGEN_PIXEL_ALIGNED_TEXT). FileProvider.h includes MargenResources.h (pagerun-classified) and returns ResourceProviderFunction. reftest.cpp:145, render.cpp:76, snapshot_tool.cpp:67, drive.cpp:85 call Margen::setResourceProvider(std::function) instead of Engine::setResourceProvider, because host.h ResourceResult has no response headers

**Cut.** Add the response headers field and an engine option for pixel-aligned text (forwarded to textshape's FontRenderOptions through pagerun/compose) to the public contract: hostbridge ResourceResponse gets headers, and EngineOptions{pixel_aligned_text}. Then FileProvider returns a hostbridge provider, the tools use only margen.h, and RenderPage, FileProvider and PngWriter move to margen-tools.

### C++ API implementation tied to WebCore (margen.h is implemented by Engine.cpp)

**Evidence.** webkit/Source/Margen/include/margen/margen.h declares Margen::Engine/Page with out-of-line bodies in Engine.cpp/EngineInteraction.cpp

**Cut.** The crate implements the logic in Rust and exports margen_c.h (#[no_mangle] extern "C"). A single crates/margen/shim/margen_cxx.cpp implements the unchanged margen.h classes over margen_c.h, with no WebCore/WTF includes, so the tools compile unchanged against the crate. The CMake build keeps Engine.cpp for the final monolithic comparison only.

## Ready to start

No.

### Waits for

- hostbridge filled (package HB): the repr(C) host contract types and traits that margen re-exports. It is pure Rust and can start now
- pagerun crate with a C ABI over PageEmbedding/PageInteraction (EMB1, EMB2, X-pagerun). Without it margen has nothing to drive
- docshot crate with capture(Document&, SnapshotViewport) (DS + X-axtree-docshot)
- axtree crate with AXTreeDump and axtree_dump(document) (X-axtree-docshot)
- paintcompose crate: paint driver (LFV) and explicit render-stage installer replacing the six static registrars
- stylecompose crate exporting the G4 bootstrap installer
- a raster paint-backend crate (pixpaint/margen-skia per G6). It is not a workspace member today
- domtree/markdom/svgdom test-link fixes (another team is doing these now) and their per-crate installers

## First task

Goal: make crates/margen a real Rust crate that builds and tests alone today (`margen-build margen`), holding the parts of the facade that need no engine. Later tasks only swap in the crate backends. Do not modify webkit/ in this task.

Files:
- crates/margen/Cargo.toml: deps hostbridge. If HB has not landed, define the minimal repr(C) mirrors of webkit/Source/Margen/include/margen/host.h in crates/hostbridge as part of this task, coordinating with the HB owner. Add features `interaction`, `gpu`, `accessibility`, `snapshot`, each empty for now and documented as forwarding to pagerun/interaction, paintcompose/compositing, axtree and docshot.
- crates/margen/src/lib.rs, src/compose.rs, src/engine.rs, src/page.rs, src/ffi.rs.
- crates/margen/include/margen_c.h.
- crates/margen/tests/*.rs.

Steps:
1. compose.rs: a `Layer` table in the fixed S17 order: wtf, pagerun_embedding, paint_backend, stylecompose, dom_layers(markdom, svgdom, link_loading), render_stages, accessibility, overlay_factory, animation_factory. Each entry is an `Option<unsafe extern "C" fn()>` filled behind a per-layer cfg/feature, all None today. `compose()` runs once (std::sync::Once) and records the installed layer names for a test query. Put the order and its rationale in doc comments that cite G7-design S13/S17 and MargenComposition.cpp.
2. engine.rs and page.rs: port the engine-free lifecycle logic of webkit/Source/Margen/Engine.cpp:544-644 to Rust:
   - one live engine per process (`Engine::new() -> Option<Engine>`, released on drop)
   - the GIO environment defaults of Engine.cpp:551-557, set only if unset and before compose
   - set_resource_provider / set_host_client storing hostbridge types, with C trampolines (Rust closure -> fn pointer + user_data)
   - create_page with unique names and monotonic PageId, and find_page.
   Page engine operations (load_html, layout, paint, snapshot, accessibility_tree, scrolling, interaction) return `Err(Error::BackendMissing)` until pagerun exists. Make each a one-line call site that a later task replaces with the pagerun/docshot/axtree ABI call. No fake rendering.
3. ffi.rs + include/margen_c.h: #[no_mangle] extern "C" functions for the lifecycle subset: margen_engine_create/destroy, set_resource_provider, set_host_client, page_create/destroy/find/id/name. Opaque handles, explicit release, no panics across the boundary (catch_unwind).
4. Tests: lifecycle.rs (singleton, duplicate names, find, ids, drop releases), compose.rs (runs once, order table matches the documented order, idempotent across engines), trampolines.rs (a Rust provider invoked through the C fn pointer returns bytes, MIME type and status exactly), c_abi.rs (a C11 file compiled with cc that includes margen_c.h and exercises the lifecycle).

Done when: `margen-build margen` passes, i.e. cargo build -p margen && cargo test -p margen with the new tests, plus `--features interaction` builds. No test is weakened or ignored without a linked TODO naming the package that unblocks it (EMB1/EMB2/DS/X-pagerun). The PR description lists the installer ABI convention (`<crate>_install()`, idempotent, extern "C") so the pagerun, docshot, axtree, stylecompose and paintcompose owners can adopt it.

## Tests to add

- crates/margen/tests/lifecycle.rs: only one Engine per process (second Engine::new() is None, after drop Some again); duplicate page name returns None; find_page; PageId monotonic. Mirrors Engine.cpp:544-644 semantics
- crates/margen/tests/compose.rs: compose runs once (call_once), calls every installer exactly once and in the S17 order (WTF -> pagerun embedding/platform strategies -> paint backend -> stylecompose -> DOM layers -> render stages -> accessibility), verified through each crate's exported *_is_installed() query. A second Engine::new does not reinstall
- crates/margen/tests/render.rs: load tests/samples/hello.html, layout, paint: bitmap is w*h*4 and not uniform. Pixel-exact PNG hash equals a committed expectation produced once from the integrated build (crates/margen/tests/data/hello.rgba.sha256)
- crates/margen/tests/snapshot.rs: snapshot_json and dump_layout of hello.html byte-equal committed expectations; snapshot_to_json(snapshot bytes) == snapshot_json
- crates/margen/tests/accessibility.rs: accessibility_tree of a sample equals committed text (feature `accessibility`)
- crates/margen/tests/resources.rs: a Rust closure ResourceProvider serves a stylesheet and an image; the page renders them; the provider is called with the expected (url, kind) sequence
- crates/margen/tests/host_client.rs: navigation, cursor and clipboard callbacks fire in the same order as HostCallbackScope today (feature `interaction`)
- crates/margen/tests/interaction.rs (feature interaction): click focuses an input, type text, select_all/copy round-trip through clipboard callbacks, IME composition commit/cancel, picker complete/cancel
- crates/margen/tests/c_abi.rs + tests/c/abi_smoke.c compiled by cc as C11 and tests/cxx/api_smoke.cpp including margen.h: both create an engine, load, paint and snapshot through margen_c.h / margen.h
- crates/margen/tests/isolation.rs: nm of the test binary: no GPU-set symbols (GraphicsLayer|TextureMapper|Gr[A-Z]|skgpu) without feature gpu, no JSC symbols, no libsoup/socket imports; with --features gpu the GPU set is present
- crates/margen/tests/scrolling.rs: scroll_to / scroll_position / scroll_element_to / scroll_to_fragment on a sample with an overflow container

## Files outside the crate that change

- webkit/Source/Margen/MargenComposition.cpp (call the same per-crate exported installers so the CMake and crate compositions stay identical)
- webkit/Source/WebCore/page/EngineDOMLayers.cpp and page/Page.cpp:415, page/PageRuntimeServicesProvider.cpp:81 (split the central registrar into per-crate installers; remove the duplicate calls at X-M, as patches to their owners)
- webkit/Source/WebCore/paint/g5/{a1,a2,b1,b2,p0,v}/*StageRegistration.cpp (static initializers -> one explicit exported installer; patch to G5/paintcompose owner)
- webkit/Source/WebCore/platform/graphics/skia/SkiaPaintBackend.cpp:143 and webkit/Source/Margen/MargenPlatformStrategies.cpp:101 (remove the static and the pagerun-side install; G6 owner)
- webkit/Source/Margen/RenderPage.cpp (FontRenderOptions use becomes an engine option), webkit/Source/Margen/FileProvider.h (stop including MargenResources.h)
- webkit/Source/Margen/include/margen/host.h (response headers, engine options; mirrored by crates/hostbridge)
- crates/hostbridge/** (the repr(C) types margen re-exports; package HB)
- crates/pagerun/shim + src (C ABI the facade calls: page ops, pagerun_install_embedding, document handle)
- crates/docshot, crates/axtree, crates/stylecompose, crates/paintcompose (exported *_install and API entry points)
- docs/cut/G7-margen-sources.txt (drop RenderPage/FileProvider/PngWriter to margen-tools; add the crate shim)
- docs/cut/G7-design.md / docs/DECISIONS.md (record: the facade logic lives in Rust over crate C ABIs; the integrated-link mode (L6) is dropped because it needs the CMake build dir)

## Risks

- Overlap with pagerun: G7 D3/L3 puts the embedding layer (MargenClients, MargenLoaderStrategy, MargenPlatformStrategies, WebKitDefaults, Engine.cpp's WebCore bodies) in pagerun. If EMB1/EMB2 stall, there is pressure to vendor them into margen, which would make margen a second page runtime and pull ~22 MB of closure into the facade. Hold the line: margen links only crate C ABIs.
- Overlap with margen-tools: the G7 manifest gives margen the tool support (RenderPage, FileProvider, PngWriter, libpng). An embedder does not need libpng or a filesystem provider, so moving them to margen-tools keeps margen smallest. Both MF and X-M list crates/margen-tools/** next to crates/margen/**, so ownership needs to be split explicitly.
- Overlap with hostbridge: margen.h includes host.h, and margen re-exports hostbridge types. Adding response headers and engine options touches the hostbridge contract owned by HB.
- Lead decision L6 (integrated-link feature linking libWebCore.a from $MARGEN_INTEGRATED_BUILD) conflicts with the owner's current goal (independently buildable, monolithic only as final comparison). The remote Depot builder also has no CMake build dir. Recommend not implementing it, and recording the deviation.
- Static-initializer registration (six G5 StageRegistration TUs, SkiaPaintBackend.cpp:143) is silently dropped when linked from a crate's static archive, because nothing references those objects. The pipeline would then render with no layout or paint stages installed instead of failing to link. compose tests must assert each layer is installed.
- Static-initializer order across the six registerIntegratedRenderStageInstaller calls is unspecified today. Making it explicit may change the installation order compared with the integrated build, so check against the parity harness.
- Duplicate definitions when crates are composed: each crate vendors its own closure (domtree has 522 TUs, svgdom 129). margen is the first link that pulls them all, so it hits duplicate strong symbols or ODR mismatches first. The G7 S16 partition check needs to run before margen's integration tests are meaningful.
- Process-global initialization: each crate shim initializes WTF itself (e.g. crates/cssparse/shim/cssparse_ffi.cpp:149 WTF::initializeMainThread). Composed, margen must guarantee one owner and the S17 order: WTF, platform strategies, paint backend, layers.
- The workspace does not contain crates the design assumes below margen (cssstyle, rendertree, boxlayout, paintlist, textshape, imgcodec, pixpaint/margen-skia, resload, webnames). The raster backend in particular has no crate, so Page::paint cannot be implemented until it does or paintcompose absorbs it.
- Parity: the C++ API implemented over the C ABI (shim/margen_cxx.cpp) must keep margen.h semantics exactly: host-callback deferral (HostCallbackScope / flushHostCallbacks), default arguments, empty results when no document. Byte-identical tool outputs against the CMake Engine.cpp are the acceptance check.
- Tools still bypass the public API (Margen::setResourceProvider std::function in reftest/render/snapshot_tool/drive; smoke.cpp includes WebCore/MIMETypeRegistry.h and wtf). Until the API gains headers and options, margen-tools cannot build against margen alone.

## Size

About 40 agent-hours; about 2 C++ files.
