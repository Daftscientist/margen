# G1 implementation packages after P0

G1 removes page-runtime dependencies from the DOM, CSS, style and rendering layers of Margen, the HTML+CSS-only WebCore fork. The integrated renderer is the parity oracle. This file assigns **content edits**; all relocation and build-manifest changes belong to the lead. Each numbered section is a brief that can be handed to its package agent together with this introduction.

Read `CLAUDE.md`, `docs/CUT-PLAN.md`, then the relevant interface declarations and `docs/cut/G1-design.md` sections 0–4. The **P0 deviations** at the end of the design describe the implementation actually available. Preserve call order, guards, default arguments and object lifetimes. Existing page accessors coexist with the new services until closing step Z.

Work on the build container through `msh`, starting each command with `cd ../webcore-htmlcss-cut`. Coordinate the checkout/branch and build directory with the lead before editing; these briefs do not authorize creating worktrees or additional agents. Use the lead-assigned build tree (examples use `build/cut`). On the shared container, build detached:

```sh
nohup env BUILD_DIR=$PWD/build/cut JOBS=5 MEM_HIGH=10G MEM_MAX=12G \
  scripts/build.sh margen_render margen_reftest margen_features margen_snapshot margen_drive margen_smoke \
  > build/g1-package-build.log 2>&1 < /dev/null &
```

Poll only your own log/process, in commands lasting at most nine minutes. Never use `pkill`. File-level checks need the configured tree and generated headers:

```sh
BUILD_DIR=$PWD/build/cut scripts/syntax-check.sh webkit/Source/WebCore/dom/Node.cpp
```

For unified-source failures, find the owning bundle with `grep -l 'dom/Node.cpp' build/cut/WebCore/DerivedSources/unified-sources/*.cpp`. Its targeted build is `scripts/build.sh Source/WebCore/CMakeFiles/WebCore.dir/__/__/WebCore/DerivedSources/unified-sources/<bundle>.cpp.o` with the same environment and detached invocation above. Every package must build its changed translation units, then run `BUILD_DIR=$PWD/build/cut JOBS=5 MEM_HIGH=10G MEM_MAX=12G scripts/check-quick.sh` detached. Require ratchet GREEN and all 28 feature tests passing; keep both golden lists unchanged. P1 and P6 additionally run the full tier with the lead. Commit logical, compiling changes; end commit messages with `Co-Authored-By: GPT-6.1 Sol via Codex <noreply@openai.com>`.

The lead also owns the optional `margen_g1_plumbing` target (`webkit/Source/Margen/g1_plumbing.cpp`). Build it with the same capped build command and run `build/cut/bin/margen_g1_plumbing` to compare new services with legacy accessors and check replacement/teardown lifetimes. It is excluded from the default build and does not change the public F01–F28 suite.

The process-wide provider supplies `DocumentEditingController` in the integrated engine and null editing without a provider. `Document::host()` is weak and nullable; `styleEnvironment()`, `uiClient()` and `interaction()` follow it. `frameView()` follows `boundHost()`, retaining the frame's view until `detachFromFrame()`. `pageHost()` uses that binding while its frame still has a page, preserving page-guarded operations between `hostWillDetachPage()` and `Frame::detachFromPage()`. `RefPtr<DocumentHost>` protects the frame across callbacks. Sibling interfaces borrow that lifetime and must not be retained. `Document::editing()` is always present. `axSink()` only looks up an existing sink; `ensureAXSink()` may construct one. Resource requests use `resourceRequester()` and `ResourceRequester::defaultOptions()`. Never route lower-layer code through the transitional `DocumentHost::localFrame()` back pointer.

**Shared-file rule:** interface/data headers, service adapters, gate scripts, `Sources.txt`, `Headers.cmake` and every CMake file are owned by the lead for P0b/Z. If a needed operation is absent, send its exact signature, old call, fallback and package-owned caller to the lead; keep progressing on independent sites. P6 owns the view split files explicitly assigned below. Other packages must request missing `LocalFrameViewBase` operations rather than downcast to `LocalFrameView`. The include gate remains RED during the cut: `scripts/check-layer-includes.py --build build/cut --report-only` reports remaining work; it must become zero at Z. `scripts/g1-gate.sh --report-only` is an integrated measurement, run by the lead against a completed build.

## P1 — Document ownership and lifecycle

**Own:** `dom/Document.{h,cpp}`, `DocumentInlines.h`, `DocumentEnums.h`, `DocumentParser.h`, `DocumentFullscreen.{h,cpp}`, `DocumentImmersive.cpp`, `DocumentTouch.cpp`, `DocumentFontLoader.cpp`, `DocumentMarkerController.cpp`, `DocumentFragment.cpp`, `DocumentOrShadowRootFullscreen.cpp` (all under `dom/`); `page/DocumentPageRuntime.cpp`; document compatibility helpers `page/DocumentPage.h`, `page/DocumentView.h`, `page/DocumentWindow.h`, `loader/cache/DocumentResourceLoader.h`, `loader/DocumentLoaderInlines.h`, `accessibility/AXObjectCacheDocument.h`, `dom/DocumentAXSink.h`, `dom/DocumentResourceRequester.h`. Also the document-binding/lifecycle portions of `page/LocalFrame.cpp` and `page/FrameDestructionObserverInlines.h`, coordinated with the lead. Other DOM files belong to P2/P8.

**Implement:** replace concrete resource/window/AX ownership by `RefPtr<ResourceRequester>`, `RefPtr<WindowServices>`, `unique_ptr<AXNotificationSink>` and `WeakPtr<AXNotificationSink>`. P0 already transferred Editor/FrameSelection ownership to `DocumentEditingController`; retain its destruction order. Build resources, window and AX through `DocumentServicesProvider::current()`. Keep one owning slot per service, including on lazy creation, window transfer, cached-frame restoration, AX clearing and teardown. Preserve the top-document AX rule.

Remove `FrameDestructionObserver` from Document; retain opaque weak frame storage only for page compatibility, synchronize `m_host` and frame binding, and have LocalFrame deliver the former callbacks explicitly. Preserve attachment before `didBecomeCurrentDocumentInFrame()`. P0 already attaches in construction/setDocument/cached-frame restoration and clears the host on detach; finish the transition without duplicate notifications.

For example:

```cpp
// Before
selection().nodeWillBeRemoved(node);
if (RefPtr page = this->page())
    page->dragCaretController().nodeWillBeRemoved(node);
// After: one adapter operation preserves both notifications.
editing().nodeWillBeRemoved(node);

// Before
m_cachedResourceLoader = CachedResourceLoader::create(nullptr);
// After (in the lazy initializer)
m_resourceRequester = DocumentServicesProvider::current().createResourceRequester(*this, host());
m_resourceRequester->setDocument(this);
```

Move page-only Document member bodies to the prelisted `page/DocumentPageRuntime.cpp`; list the moved members in your handback. Define transitional frame/page/view/window/editor/selection/loader/AX accessors in their page-layer helpers as inline functions when callers can include the appropriate helper. Do not leave an undefined-inline call in an existing TU: preserve out-of-line compatibility until its package has migrated, and coordinate final removal at Z. The declarations must remain usable by page callers.

Coordinate constructor/factory migration with P2/P3/P7 and the lead: adding both `LocalFrame*` and `DocumentHost*` overloads makes `nullptr` ambiguous. Keep existing entry points compiling until all users migrate; request any page caller changes outside your owned files as P0b. No package should guess a new factory spelling.

**Verify:** syntax-check `dom/Document.cpp` and `page/DocumentPageRuntime.cpp`; build the six targets and quick tier, then full tier with the lead. Exercise hosted creation, detached documents, window reuse and AX. Completion: Document's DOM TU no longer constructs or owns concrete page services; old page accessors work and lifecycle tests stay green.

**Do not touch:** other package directories, service-interface signatures, `DocumentEditingController`, Page provider, manifests, golden lists or gate allowlists. Request P0b for those changes.

## P2 — Remaining DOM and XML

**Own:** all `dom/**` content except P1's Document files/helpers, P0 interface/data headers, and P8's `Quirks*`, `IntersectionObserver*`, `ResizeObservation*`, `ResizeObserver*`; all `xml/**`. This includes Element, Node, TreeScope, Range, DOMImplementation, XMLDocument, DOM events, user gestures, ViewTransition, ShadowRoot and WindowEventLoop. P3 owns HTML subclasses; P7 owns SVG subclasses.

Replace frame/page boolean guards and calls with the corresponding document service; keep the original early-return value and event ordering:

```cpp
// Before
if (auto* frame = document().frame())
    frame->eventHandler().scheduleCursorUpdate();
// After
if (auto* interaction = document().interaction())
    interaction->scheduleCursorUpdate();

// Before
LocalFrameView::scrollRectToVisible(rect, renderer, insideFixed, options);
// After (retain the old frame guard if the document may be detached)
renderer.interaction().scrollRectToVisible(rect, renderer, insideFixed, options);

// Before
if (auto* cache = document().existingAXObjectCache())
    cache->childrenChanged(*this);
// After
if (auto* sink = document().axSink())
    sink->childrenChanged(*this);
```

Use `editing()` for mutation/selection notifications, `uiClient()` for focus/chrome notifications, `windowServices()` for window services and `windowEventTarget()` for generic window event dispatch. `document().hasHost()` replaces a frame-presence test. `Page::maxNumberOfFrames` becomes `maxNumberOfFrames` from `FrameLimits.h`; `AXObjectCache::accessibilityEnabled()` becomes `AXNotificationSink::accessibilityEnabled()`.

XMLDocumentParserScope changes its weak loader reference to `WeakPtr<ResourceRequester>`; use `resourceRequester().document()/setDocument()` for the scoped document swap, preserving restoration. DOMImplementation/XMLDocument factory signatures depend on P1's coordinated constructor transition; keep old entry points working until that agreement. Disabled feature code keeps its original `#if` guards.

**Verify:** syntax-check every changed `.cpp`, particularly Element, Node, DOMImplementation and XML parser files; run the six-target build and quick tier. Inspect focus/blur/refocus and pointer-capture notification ordering. Completion: active DOM/XML code includes only interface/data/model headers from the page layer, with no concrete page-class calls or `RefPtr<Page/LocalFrame>` lifetimes.

**Do not touch:** P1/P8 files, HTML/SVG subclasses, P6 view implementations, interfaces/adapters, manifests or scripts. Ask P0b for missing operations or constructor glue.

## P3 — HTML elements, shadow controls and parser

**Own:** all `html/**`, including `html/shadow/**`, `html/parser/**` and `html/closewatcher/**`. Shared interface/data declarations in other directories belong to the lead. This includes text controls and input types, forms, anchors, select/popups, HTMLFrameOwnerElement, ImageDocument/TextDocument and parser scheduling.

Rewrite resource loads through `ResourceRequester`, navigation/form/meta-refresh through `DocumentHost`, control UI through `DocumentUIClient`, input events/focus through `DocumentInteraction`, and selection/editor hooks through `DocumentEditing`:

```cpp
// Before
if (auto* frame = document().frame())
    frame->eventHandler().setCapturingMouseEventsElement(this);
// After
if (auto* interaction = document().interaction())
    interaction->setCapturingMouseEventsElement(this);

// Before
auto popup = document().page()->chrome().createPopupMenu(*this);
// After (inside the existing hosted-document path)
auto popup = document().uiClient()->createPopupMenu(*this);

// Before
document().editor().textDidChangeInTextField(*this);
// After
document().editing().textDidChangeInTextField(*this);
```

`FrameSelection::SetSelectionOption` is now `WebCore::SetSelectionOption` from `SetSelectionOptions.h`; numeric values are unchanged and old aliases still work. The new editing methods intentionally spell every argument: preserve FrameSelection's old defaults explicitly when rewriting `setSelection`/`moveWithoutValidationTo`; request a shared data helper from P0b if needed. `selectionContains(point)` replaces `FrameSelection::contains(point)`; `executeCommand`/`isCommandEnabled` replace the exposed editor command chain where their semantics match.

HTMLFrameOwnerElement stores `WeakPtr<BrowsingContext>` instead of `WeakPtr<Frame>` and uses `contentDocument()`, `contentFrameView()`, `contentWidget()`, `browsingContextID()` and `ownerElementDidChangeSandboxFlags()`. Preserve remote-frame null behavior. Methods consumed by page callers may need compatibility wrappers through the lead; do not downcast from BrowsingContext below page.

HTMLParserScheduler uses `host()->customHTMLTokenizerTimeDelay()` (an optional Seconds value), not Page's raw double. ImageDocument uses `host()->mainResourceData()/isLoadingMultipartContent()` and `uiClient()->imageOrMediaDocumentSizeChanged()`. Coordinate Document constructor/factory signatures with P1 before changing subclass constructors; retain old entry points during integration.

**Verify:** syntax-check every changed HTML `.cpp`, especially text controls, input types, HTMLFrameOwnerElement and parser drivers; six-target build and quick tier. Selection-range/focus ordering and form feature tests must be unchanged. Completion: active HTML TUs have no page-runtime include/call/lifetime dependency.

**Do not touch:** Document, interfaces/adapters, non-HTML parser infrastructure, P6 view files, manifests/scripts/goldens. Ask P0b for missing control operations or page caller compatibility.

## P4 — CSS, style and animation

**Own:** all existing `css/**`, `style/**`, `animation/**` implementation files and their model headers, except P0's `ResourceRequester.{h,cpp}`, `StyleEnvironment.h`, `CachedResourceType.h`, `ClearPreloadsMode.h`, `ImageLoadingTypes.h`, `ResourceErrorOr.h`. Own the image load signature changes in CSSImageValue, StyleImage and each derived Style*Image, StyleFilterReference and StylePendingResources.

```cpp
// Before
float zoom = document.frame()->pageZoomFactor();
// After, inside the equivalent old frame guard
float zoom = document.styleEnvironment()->pageZoomFactor();

// Before
ResourceErrorOr<RefPtr<CachedImage>> loadImage(CachedResourceLoader& loader);
auto options = CachedResourceLoader::defaultCachedResourceOptions();
// After
ResourceErrorOr<RefPtr<CachedImage>> loadImage(ResourceRequester& loader);
auto options = ResourceRequester::defaultOptions();

// Before
return page->focusController().isActive();
// After, preserving the no-page result
return document.interaction() && document.interaction()->isPageActive();
```

Use `StyleEnvironment` for media type, media-query layout size, screen query widget, pointer/hover facts, viewport-unit sizes, scale/zoom, appearance, pagination and animation cadence. Preserve each old no-frame fallback separately; a null environment does not always mean a zoom of 1 or a successful query. `DocumentServicesProvider::nullStyleEnvironment()` supplies explicit defaults only where they match the previous behavior. `ResourceRequester::requestUserCSSStyleSheet(request)` no longer takes Page.

Animation scheduling uses `host()->scheduleRenderingUpdate(steps)`; chrome notifications use `uiClient()`. Selection pseudo classes use `editing().isFocusedAndActive()` and interaction page-active state. Some style-to-render geometry edges remain allowed until G4, but P0's `LocalFrameViewBase` is initially empty: request P0b/P6 support for `frameView()->layoutContext()` rather than changing the base or downcasting yourself.

**Verify:** syntax-check changed `.cpp` plus representative consumers of changed virtual image-load headers; six-target build and quick tier. Review media queries, zoom, dark appearance, image-set selection and fonts against the golden. Completion: no concrete page runtime is required by active CSS/style/animation TUs; G2 cached resource boundaries remain intact.

**Do not touch:** ResourceRequester/StyleEnvironment or other interfaces/adapters, DOM/view members, resource implementations in loader, manifests/scripts/goldens. Ask P0b for user-style-sheet client facts or additional environment methods.

## P5 — Rendering core and layout

**Own:** `rendering/**` and `layout/**` except the P6 files listed in its brief and P0 interface/data headers. Include rendering/svg, updating, adwaita, shapes and rendering/style; SVG element code under top-level `svg/` is P7. P6 exclusively owns RenderView, compositing/backing/scrollable-area TUs and the moved view/layout-context/scroll-anchor files. P5 owns RenderObject/RenderLayer headers and their inline helpers.

```cpp
// Before
page().addRelevantRepaintedObject(*this, rect);
// After
viewHost().addRelevantRepaintedObject(*this, rect);

// Before
frame().editor().compositionNode();
// After
editing().compositionNode();

// Before
if (auto* cache = document().existingAXObjectCache())
    cache->remove(*this);
// After
if (auto* sink = axSink())
    sink->remove(*this);
```

`RenderObject` now has `viewHost()`, `editing()`, `styleEnvironment()`, `interaction()` and `axSink()`. RenderLayer has `viewHost()`. Settings getters continue through `settings()`. Cursor/autoscroll use interaction; caret/composition/drag caret use editing. Wheel-test monitor attachment uses `viewHost().attachWheelEventTestMonitorIfNeeded(animator)`. Keep `FrameViewHost`/registry pointers borrowed; protect the DocumentHost across callbacks where needed.

Retype RenderScrollbar's weak owning frame to a weak view as P6 supplies the necessary base surface. Keep page-facing HitTestResult methods declared; move their concrete frame-dependent bodies into the existing `page/DocumentPageRuntime.cpp` only via a coordinated request to P1/lead (one writer). Identify every such member in the handback. A required new TU/manifest is a P0b request.

`RenderObjectDocument.h` still contains transitional LocalFrame/frame definitions in P0; after converting its own sites, coordinate with the lead/P6 to move/remove that include and accessor at Z without breaking the other package. Obtain missing `LocalFrameViewBase` methods from P6/P0b; keep independently convertible sites moving.

**Verify:** syntax-check changed rendering/layout `.cpp`, rebuild unified bundles affected by inline headers, then six-target build and quick tier. Caret, marked text, composition and selection painting must remain pixel-identical. Completion: core rendering/layout uses service interfaces and no concrete page-class calls; remaining dependencies have named P6/P0b owners.

**Do not touch:** P6 files, SVG element files, shared service interfaces/adapters, Document members, manifests/scripts/goldens. Ask P0b for new host/editing/interaction operations.

## P6 — View extraction and compositing

**Own:** `rendering/FrameView.{h,cpp}`, `LocalFrameViewBase.{h,cpp}`, `LocalFrameViewLayoutContext.{h,cpp}`, `ScrollAnchoringController.{h,cpp}`; `page/LocalFrameView.{h,cpp}`, `LocalFrameViewInlines.h`, `RemoteFrameView.{h,cpp}`; `rendering/RenderView.{h,cpp}`, `RenderLayerCompositor.{h,cpp}`, `RenderLayerBacking.{h,cpp}`, `RenderLayerScrollableArea.{h,cpp}`, `RenderLayoutState.{h,cpp}`, `SubtreeScrollbarChangesState.h`; `page/scrolling/ScrollingCoordinator.{h,cpp}`, `AsyncScrollingCoordinator.{h,cpp}` and `ScrollingNodeRegistryAdapter.cpp`. The lead owns FrameViewHost/ScrollingNodeRegistry contracts and FrameViewServices forwarding changes as P0b.

P0 inserted **empty** LocalFrameViewBase between FrameView and LocalFrameView. Both local and remote views return a page-owned `FrameViewServices` adapter from `host()`; LocalFrameView does not multiply inherit FrameViewHost (its ScrollView methods have incompatible const signatures). Preserve this adapter arrangement.

Before starting, coordinate the latest main integration with the lead. Extract section 4's groups from LocalFrameView into the rendering base, one group and quick-tier check per commit. Start with layoutContext and geometry so P2/P4/P5 can consume them. Publish the newly available base methods to the lead. Retype RenderView's checked view reference only after the base exposes its required surface.

```cpp
// Before
page().scrollingCoordinator()->frameViewRootLayerDidChange(frameView());
// After
viewHost().scrollingNodeRegistry()->frameViewRootLayerDidChange(frameView());

// Before
view().page().scheduleRenderingUpdate(steps);
// After, in the layout context
view().host().scheduleRenderingUpdate(steps);
```

`LocalFrameViewLayoutContext::view()` becomes `LocalFrameViewBase&`; remove its `frame()` accessor. FrameView geometry/runtime lookups use `host()`. Compositor/backing/scrollable areas use FrameViewHost and ScrollingNodeRegistry, whose base-typed overloads currently dispatch to existing LocalFrameView overloads through `ScrollingNodeRegistryAdapter.cpp`. Retype the coordinator implementations and remove those bridges in a coordinated commit; retain dynamic dispatch to AsyncScrollingCoordinator.

P0 corrected paint hooks to `willPaintContents(bool flattened)` and `didPaintContents(bool flattened, bool paintingDisabled)`: they perform cross-frame widget notifications and page milestones. The extracted base keeps paint timestamps, PaintingState, paint behavior and painting flags; call these hooks exactly where the old runtime portions ran. `didLayout(bool)` is the platform chrome notification; retain FrameLoader milestone calls separately via DocumentHost.

**Verify:** syntax-check each moved implementation and its consumers, rebuild affected unified objects, then six-target build/quick tier for every extracted group. Run the full tier at least once after the completed split. Audit prepareForDetach/willDestroyRenderTree/destructor ordering and all inherited virtuals. Completion: RenderView retains only the base; all rendering-owned view/compositing TUs compile without page-runtime headers.

**Do not touch:** P5 RenderObject/RenderLayer files, DOM/HTML/style/SVG call sites, shared interface contracts or build manifests. Ask P0b for new hooks and forwarding changes; enumerate any member deliberately retained up in LocalFrameView with the reason.

## P7 — SVG elements and SVG images

**Own:** all top-level `svg/**` content, including `svg/animation/**` and `svg/graphics/SVGImageCache.cpp`; the moved `page/svgimage/SVGImage*` implementation/header contents. P5 owns `rendering/svg/**`. SVGImage and SVGImageForContainer now belong to the page runtime and must stay there.

```cpp
// Before
auto resource = document().cachedResourceLoader().requestSVGDocument(WTF::move(request));
// After
auto resource = document().resourceRequester().requestSVGDocument(WTF::move(request));

// Before
if (!Page::nonUtilityPageCount())
    return;
// After
if (!DocumentServicesProvider::nonUtilityPageCount())
    return;

// Before
document().selection().isFocusedAndActive();
// After
document().editing().isFocusedAndActive();
```

Navigation in SVGAElement goes through DocumentHost with the same changeLocation arguments and guards. SVG use/FEImage/font-face URI resources use ResourceRequester. SVG text uses DocumentEditing; frame facts and SVG sizing use host()/styleEnvironment()/frameView() as appropriate. Request missing base geometry from P6/P0b. Coordinate SVGDocument constructor/factory changes with P1's compatibility transition.

`SVGImage` intentionally constructs Page; do not invert or strip this behavior. Its moved TUs are outside G1's lower SVG include gate. Lower SVG code must see those objects through Image's virtual interface; request a lead-approved factory/bridge if IsolatedSVGDocumentContext or SVGImageCache still requires concrete page behavior.

**Verify:** syntax-check changed SVG TUs and moved page/svgimage TUs; build six targets and quick tier. SVG-as-image, nested image/container sizing, SMIL timing, selection and resource loading must remain unchanged. Completion: lower SVG code has no concrete page dependency, while page/svgimage remains functional.

**Do not touch:** rendering/svg, shared interfaces/adapters, Document, manifests/scripts/goldens or the moved paths. Ask P0b for SVG-specific operations or factory glue.

## P8 — Reclassified DOM models

**Own:** `dom/Quirks.{h,cpp}`, `QuirksData.h`, all `dom/IntersectionObserver*`, `ResizeObservation*`, `ResizeObserver*`; `page/VisualViewport.{h,cpp}`, `Screen.{h,cpp}`, `SecurityOrigin*`, `UserStyleSheet*`; `loader/ImageLoader.{h,cpp}`, `LinkLoader.{h,cpp}` and DOM-level `LinkLoader*` model headers; editing model `Editing`, `markup`, `VisiblePosition`, `VisibleSelection`, `VisibleUnits`, `TextIterator`, their inlines/behavior helpers, `EditingBehavior`, `EditingBehaviorType`, `TextAffinity`, `TextGranularity`, `CompositionHighlight`, `CompositionUnderline`, `WritingSuggestionData`, `CharacterRange` where those files exist under editing/. Also `docs/layers.txt`. Position already lives in dom and remains P2-owned.

These classes are lower-layer models despite some remaining page/loader/editing paths. Do not wrap them in new page interfaces or move files during this package. `scripts/dir-deps.py` now supports file-stem prefixes, so classify exact `WebCore/editing/VisiblePosition`, `WebCore/loader/ImageLoader`, etc. under dom; retain concrete Editor/FrameSelection/edit commands under page. rendering/ and page/svgimage/ already classify through directory prefixes.

```cpp
// Before, in Quirks (inside the same hosted path)
auto* mainDocument = m_document->page()->localMainFrame()->document();
// After
auto* mainDocument = m_document->host()->mainFrameDocument();

// Before
auto mimeType = m_document->loader()->response().mimeType();
// After
String mimeType = m_document->host()->responseMIMEType();

// Before, in ImageLoader/LinkLoader
auto result = document.cachedResourceLoader().requestImage(WTF::move(request));
// After
auto result = document.resourceRequester().requestImage(WTF::move(request));
```

Quirks top URL reads use `host()->mainFrameURL()` or `responseURL()` according to the old source. Preserve remote-main-frame null handling. ImageLoader/LinkLoader request counts, lifecycle and options use ResourceRequester; other runtime hooks use host()/uiClient()/interaction()/axSink(). Reclassified editing model files may already have zero direct hits; remove transitive runtime includes and verify rather than redesigning editing behavior.

**Verify:** syntax-check changed model `.cpp` and consumers of model headers; six-target build and quick tier. Run the include report and verify reclassified sources are checked; ask the lead to synchronize its MODEL/allowlist policy if an additional model is classified. Completion: every explicitly reclassified source is page-runtime-free and docs/layers.txt assigns it correctly.

**Do not touch:** Document, other dom files, Editor/FrameSelection/edit commands, view split or SVG files, interfaces/adapters, manifests/scripts/goldens. Send any newly discovered data/model header boundary to P0b.
