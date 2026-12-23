# Plan: `axtree`

> Written on 2026-12-16 from the state of the tree at that time; line numbers refer to that tree. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence. In particular: there is no `margen` facade, `hostbridge`, `pageview` or `margen-tools` crate (where this plan gives them files or work, that goes to the crate that uses it, and each crate defines its own small host interface); `platsupport` content goes into `margen-wtf`; and the branch `rust-workspace` is now `main`. Effort estimates are rough working hours.

> **Update 2026-12-16 (supersedes parts of this plan):** `axtree` builds the accessibility tree only. The AT-SPI bridge (`accessibility/atspi/**`) is platform integration and becomes a separate host adapter, not a feature of this crate. See [ARCHITECTURE.md](../ARCHITECTURE.md#hosts-windows-and-platforms-stay-outside).

## Status note, 2026-12-23 (axtree-crate): the crate exists

`crates/axtree` owns WebKit's accessibility tree, and the whole engine compiles it from there. It builds, links and runs with the crates below it alone, and has a Rust API ([crates/axtree/README.md](../../crates/axtree/README.md)). The two notes below and the plan after them are history; where they differ from this note, this note is right.

**What the crate does alone.** For a document without a page that has a render tree (`rendertree::RenderTree`): builds the accessibility tree, walks it, and brings it up to date after changes. Roles, names, descriptions, values, text, states, ranges, heading levels, nodes, parents and children. Tested in `crates/axtree/tests/tree.rs`.

**What it does not do alone, and who has it:**

| What | Missing symbols, or the place | Owner |
|---|---|---|
| Bounds, `State::Showing`, the text of list markers, and leaving out images and canvases of a pixel or less | No symbol is missing: the code links and answers "no layout". The layout of the render tree (the renderers' layout halves in `webkit/Source/WebCore/rendering`, and `layout/`) is not linked | The whole engine today; `boxlayout` when it lays out a render tree |
| Scrolling an object into view, and extending a selection to the end of its line | `AccessibilityPageFreeOperations::scrollRectToVisible` and `selectionExtendedToLineBoundary`, an interface of `domtree`. The page runtime implements it (`page/AccessibilityRuntimeHostImpl.cpp`), with `LocalFrameView::scrollRectToVisible` and `FrameSelection::modify`. Without a page runtime nothing registers it, and the Rust API calls neither | `pagerun` |
| Focus, selection, frames, editing, spelling | `AccessibilityRuntimeHost`: the page runtime's host for a page, `AXDetachedRuntimeHost` (this crate) for a document without one | `pagerun` |
| The compositing layer around a range (`computeEnclosingLayer`) | Was part of `rendering/editing/EditingLayout.cpp`. It asks the compositor, so it stayed in `webkit/Source/WebCore/rendering/editing/EnclosingLayer.cpp` when that file moved to `rendertree`; accessibility does not use it | `paintcompose` |
| AT-SPI | `webkit/Source/WebCore/accessibility/atspi`: implements `AXPlatformBridge`, installed by the program (`Source/Margen/MargenComposition.cpp`) | A host adapter, in a package of its own |

There is no placeholder definition for any of them. `stylecompose` is not needed: `rendertree` builds the renderers.

**What moved, besides the accessibility files:** the layout-dependent editing model (`rendering/editing`: `VisiblePosition`, `TextIterator`, `VisibleUnits` and the files around them), `RenderedPosition` and `TextDecorationStyles` to `rendertree`, which owns the renderers they read; and seven small files that the editing model and accessibility share (`TextBoundaries.cpp`, `TextChecking.h` and others) to `domtree`.

**What was removed** is listed in [STUBS.md](../STUBS.md) ("axtree"), and the decisions are in [DECISIONS.md](../DECISIONS.md) (2026-12-23).

**Tests.** `cargo test -p axtree`; `margen_axtree_plumbing` in the engine job, which has a real layout and so checks bounds; and the accessibility dumps of `margen_drive` over the test pages, which are the same before and after the move.

**Next:** a tree from a `Window` (with `Layout` on the `Window`), bounds on its own (with a layout of the render tree in a crate), telling a program which objects changed, and the AT-SPI adapter as a package.

## Status note, 2026-12-22 (axtree-prep, second pass)

On main after #170. Since the first pass (#96, the note below) `cssstyle`, `boxlayout` (first part), `gfxtypes`, `textshape`, `imgcodec`, `resload`, `paintlist` and `pixpaint` became crates, and the frame view's lower half (`LocalFrameViewBase`, with `Document::frameView()`) is in the crates below the page. This pass cuts what those made possible and what needed no lower crate. The `axtree` crate itself is still not created: `rendertree` holds only the stage contract, not the renderers that 50-odd accessibility files read, the layout-dependent editing model (`rendering/editing`: `VisiblePosition`, `TextIterator`, `VisibleUnits`) has no crate yet, and `stylecompose`, which the tests need to build renderers, builds only inside the whole engine.

**Done in this pass**

- **AXF, a cache without a frame.** `AXObjectCache(Document&, FrameIdentifier)` replaces `AXObjectCache(LocalFrame&, Document*)`, and `AXObjectCache::create(document, host)` no longer returns null for a document without a frame. The identifier comes from the new host operation `frameIdentifier(document)`; a document without a frame gets one generated for its cache, so the isolated tree and frame geometry (compiled out here) keep their key. `rootObjectForDocument(Document&)` replaces `rootObjectForFrame(LocalFrame&)`: the scroll view of the document's frame view, as before, or, for a document without a frame, the document's own object (its web area); `rootWebArea()` follows it. `Source/Margen/Engine.cpp` and the AT-SPI root call it with the frame's document. The two sink operations that pass frames (`frameLoadingEventNotification(LocalFrame*)`, `onRemoteFrameGainedFocus(RemoteFrame&)`) ask the host for what they need of the frame (`documentOfFrame`, `remoteFrameView`), and a deferred remote-frame focus keeps the frame's view instead of the frame. `AXObjectCache.cpp` includes `LocalFrame.h`, `RemoteFrame.h`, `RemoteFrameView.h` and `DocumentView.h` only for the isolated tree and local-frame proxies, which this port compiles out.
- **A sink for a document without a page.** `accessibility/AXDetachedRuntimeHost.{h,cpp}`: the host whose every operation gives the answer the page runtime's host gives a document without a frame or page, and `attachDetachedAccessibility(document)`, which builds the document's cache with it and installs it with the new `Document::setAXSink` (domtree; refused for a document in a frame or one that has a sink). The page runtime's path is unchanged.
- **The frame view through the DOM.** `AXObjectCache.cpp`, `AXCoreObject.cpp`, `AXUtilities.cpp` and `AXLogger.cpp` read the document's frame view as `document.frameView()` (`LocalFrameViewBase`, its layout state) instead of `document.view()`, so they no longer include `DocumentView.h` (which brings `LocalFrame.h` and `LocalFrameView.h`).
- **No page-runtime definitions left in the live code.** `AccessibilityNodeObject.cpp` gives a simulated key event the document's window as `eventView(document.windowServices())` instead of `Document::window()`, which the page runtime defines (`page/DocumentPageRuntime.cpp`), and no longer includes `LocalDOMWindow.h`. `AccessibilityObject.cpp` checks spelling through the host (`checkTextOfParagraph`, the editing runtime's function) and no longer includes `TextCheckingHelper.h`.
- **No painting in accessibility.** `AccessibilityObject::imageData` asks the host for the pixels (`imagePixelData`: the drawing half of the function, moved unchanged to `page/AccessibilityRuntimeHostImpl.cpp`) and no longer includes `ImageBuffer.h` or `PixelBuffer.h`. The detached host has no pixels to give.
- **`RenderTheme.h` stays, legally.** `RenderTheme` is the style layer's (G4 P7, `G4-ownership.tsv`), below `axtree`, and the one call (`inflateRectForControlRenderer`) is a control metric, not painting.

Checks:

- `grep -nE '#include "(Chrome|ChromeClient|Editor|EditorClient|EventHandler|FocusController|FrameLoader|FrameSelection|Page|LocalFrameView|LocalFrame|LocalFrameInlines|RemoteFrame|RemoteFrameView|ContextMenuController|DocumentView|LocalDOMWindow|TextCheckingHelper|SVGImage|ImageBuffer|PixelBuffer)\.h"' webkit/Source/WebCore/accessibility/*.{h,cpp}` finds only includes that this port compiles out: the guarded blocks of `AXObjectCache.cpp`, `AccessibilityScrollView.cpp` and `AXLocalFrame.cpp` (now guarded too: it is compiled, only its frame code is not) and of `AXGeometryManager.cpp` (isolated tree). The AT-SPI bridge (`accessibility/atspi/`) still includes `DocumentView.h`, `LocalFrameView.h` and `Page.h`; it leaves with the bridge.
- `grep -rn 'rootObjectForFrame' webkit/Source crates/*/native` finds nothing; `grep -n 'LocalFrame&' webkit/Source/WebCore/accessibility/AXObjectCache.h` finds only the local-frame functions (`ENABLE(ACCESSIBILITY_LOCAL_FRAME)`, off).
- The remote syntax checker passes on every touched `.cpp`, and a sweep of every unified bundle and non-unified translation unit of WebCore and Source/Margen (`scripts/margen-vendor --syntax-check-built --bundles webkit/Source/WebCore webkit/Source/Margen`, 3335 translation units) fails only where it already fails without these changes: the seven files of `scripts/native/syntax-baseline.txt`, and `page/LocalFrameServices.cpp` and `rendering/svg/legacy/LegacyRenderSVGTransformableContainer.cpp`, which fail the same way on main.
- `margen-build domtree markdom svgdom cssstyle animtimeline boxlayout margen engine-tests` (domtree and every crate that uses it): all build and all their tests pass (17, 8, 5, 63, 28, 32, 4 and 6 tests), on main after #170.

**Remaining, and why**

- Parity of the accessibility dumps (`margen_drive` on `tests/samples/*.html`) and the F23 feature test: they need the integrated engine (`scripts/margen-engine`, the engine job that runs on every pull request), which this package does not run. The rewrite keeps every body it moved and the answer for a document in a frame.
- The sink still passes `LocalFrame*` and `RemoteFrame&` (`dom/AXNotificationSink.h`, domtree's, outside this package). The cache never looks inside them, it asks the host; passing the frame's document instead would make the two host operations unnecessary.
- `AccessibilityPageFreeOperations` (`selectionExtendedToLineBoundary`, a standalone `FrameSelection`, and `scrollRectToVisible`, `LocalFrameView`'s) is registered only by the page runtime, and `accessibilityPageFreeOperations()` asserts that it is. A program without the page runtime (the crate's tests) needs both from their owners: the editing model's crate and `rendertree`'s scrolling.
- The detached host answers the page's questions; nothing yet runs it. Its first users are the crate's C interface and tests (`detached.rs`).
- The AT-SPI bridge (`accessibility/atspi/**`) is still compiled with the tree and becomes a host adapter in its own package.
- `docs/cut/G7-axtree-sources.txt` lists none of `AXTreeDump.*`, `AXDetachedRuntimeHost.*`, and still lists the files this port compiles out (see the first note); it is outside this package's paths.
- Crate work (native code, tests, `src/lib.rs`, the C interface) waits for the renderers in `rendertree`, a crate for the layout-dependent editing model, and `stylecompose` building on its own.

## Status note, 2026-12-17 (axtree-prep)

Done in `webkit/` and `crates/domtree` (each file edited where it lives since the source-flip), on top of the pagerun cut (#91), which already did AXN1, AXN2 and most of AXD. The `axtree` crate itself is not created: it has no native code until the crates it depends on exist (`rendertree` is a stub; `cssstyle`, `boxlayout`, `gfxtypes`, `textshape`, `imgcodec` and `resload` do not exist), so `margen-build axtree` is not a check yet.

Checks run: every touched `.cpp` passes the remote syntax checker (`scripts/margen-vendor --syntax-check`); a sweep of every unified bundle and non-unified translation unit of WebCore and Source/Margen (`--syntax-check-built --bundles`) has no failure that is not already in `scripts/native/syntax-baseline.txt` or a bundle holding one of those files; `domtree`, `markdom` and `svgdom` build, and their tests fail to link with the same undefined symbols as on main (as before).

**Done by the pagerun cut (#91), not repeated here**

- AXN1 and AXN2: the page, loader and editing runtimes post through `document.axSink()`; `createAXSink` asks the registered layer; `runtimeHostIsAlwaysSet` is true; `AccessibilityReplacedText` is plain data. `grep -rnE '#include .*(AXObjectCache|AccessibilityObject|AXCoreObject|AXUtilities)' webkit/Source/WebCore/{page,loader,editing,dom,rendering,paint,style,platform} crates/*/native/Source` finds nothing.
- `AccessibilityRemoteToken.h` moved to `dom/`; `AXObjectTypes.h` and `AXTextStateChangeIntent.h` stay in `accessibility/` (the runtimes no longer include them: `RemoteFrame*.h` forward-declare `InheritedFrameState`, and the editing headers take the intent from `SetSelectionOptions.h`), so the plan's AXD move of those two is not needed. `InteractionRegion.cpp` and `TextManipulationController.cpp` use `ARIARoles`.

**Done here**

- Document accessors: `Document::existingAXObjectCache()` and `axObjectCache()` are gone from `dom/Document.h` (domtree). `existingAXObjectCache(document)` and `ensureAXObjectCache(document)` in `accessibility/AXObjectCacheDocument.h` replace them, and the accessibility call sites and `Source/Margen` were rewritten. Check: `grep -n 'existingAXObjectCache\|axObjectCache' crates/domtree/native/Source/WebCore/dom/Document.h` finds nothing, and no `Document::axObjectCache` definition is left.
- Upward includes: `dom/Quirks.cpp` uses `ARIARoles::ariaRoleToWebCoreRole` (no `AccessibilityObject.h`); `paint/g5/a1/RenderObjectPaint.cpp` no longer includes `AXUtilities.h` (its two debugger helpers are in `AXUtilities.cpp`); `rendering/AccessibilityRegionContext.*` includes no `accessibility/` header (only `AXNotificationSink.h`), so it is a legal lower-layer client and needs no exception.
- AXTreeDump: `accessibility/AXTreeDump.{h,cpp}` holds the dump `margen_drive` prints; `Engine.cpp` calls it.
- Paint and compose internals: `TextDecorationStyles` (new `rendering/TextDecorationStyles.{h,cpp}`) is the style half of `TextDecorationPainter`, which now draws from it; `AXCoreObject.cpp` no longer includes the painter. `RenderTreeMutationScope` (new `rendering/RenderTreeMutationScope.h`) replaces `RenderTreeBuilder::current()` in `AXUtilities.cpp`, which no longer includes the tree builder. `AccessibilityRenderObject.cpp` reaches an SVG image's document through the host's `svgImageDocument` and no longer includes `SVGImage.h`; its Cocoa-only text recognition request is removed (docs/STUBS.md). Includes that nothing used are gone from seven accessibility files. Check: `grep -rn '#include .*\(TextDecorationPainter\|RenderTreeBuilder\|SVGImage\)' webkit/Source/WebCore/accessibility` finds nothing.
- AXR1 and AXR2, the part the host can answer: accessibility's own calls into the page, editing and loader runtimes in `AccessibilityObject.cpp`, `AccessibilityNodeObject.cpp`, `AccessibilityRenderObject.cpp`, `AccessibilityScrollView.cpp`, `AXObjectCache.cpp`, `AXSearchManager.cpp` and the AT-SPI component and text files now go through `AccessibilityRuntimeHost` (`runtimeHost()` on an object, keyed by the document) and `accessibilityPageFreeOperations()`. The operations the host lacked came in the separate "P0b" commit (see [DECISIONS.md](../DECISIONS.md)): the editor client's selection hooks, the simulated context menu and touch event, the loader client's remote-frame answers, writing `preventKeyboardDOMEventDispatch`, `hasFrame` and `hasPage`, the frame views of a document and a render view, the focus in a remote frame, and the documents of a page's local frames. `AXCoreObject::page()`, `AccessibilityObject::frame()` and `localMainFrame()` and `AXObjectCache::page()` are gone, and `documentFrameView()` returns a `ScrollView`. A direct-include scan of `accessibility/` (the scan that gave 81 includes of page, editing or loader headers in 21 files; the parts compiled out on this port are not excluded by hand) now counts 24 in 9 files: 8 in the block of `AccessibilityScrollView.cpp` that only `ENABLE(ACCESSIBILITY_LOCAL_FRAME)` or Cocoa compiles, 5 in `AXObjectCache.cpp`, 4 in `AccessibilityRootAtspi.cpp`, 2 in `AXObjectCacheAtspi.cpp`, 5 of `DocumentView.h` elsewhere, and one each of `LocalDOMWindow.h` and `TextCheckingHelper.h` (see below). Check: `grep -nE '#include "(Chrome|ChromeClient|Editor|EditorClient|EventHandler|FocusController|FrameLoader|FrameSelection|Page|LocalFrameView|ContextMenuController)\.h"' webkit/Source/WebCore/accessibility/*.cpp` finds only that guarded block. The syntax checker passes on every touched file and a sweep of all of WebCore and Source/Margen (`--syntax-check-built --bundles`) has no failure beyond `scripts/native/syntax-baseline.txt`.

**Remaining, and why**

- Parity check for AXR1 and AXR2: the before and after accessibility dumps of `tests/samples/*.html` (`margen_drive`, byte for byte) and the F23 feature test need the whole-engine build, which cannot run here. The rewrite keeps the body of every call it replaced and the detached-document answer where the call site tested for a missing frame or page, and the syntax checks pass, but the dumps have not been compared. Differences that a reader of the diff should know: `AccessibilityObject::document()` asks the ancestor's document, not its frame view's (the same document unless a document has no view); the check for a modal dialog in "the same frame" compares documents; `isVisiblePositionRangeInDifferentDocument` compares documents and uses `hasFrame`; a cache reads the page's loading progress and activity state when its host is set instead of in its constructor; the layout of a page's local frames is brought up to date from a list the host returns instead of while walking the frame tree.
- What AXR1 and AXR2 still leave in `accessibility/`: `AccessibilityScrollView.cpp`'s local and remote frame children (`ENABLE(ACCESSIBILITY_LOCAL_FRAME)` is off, and the Cocoa remote-process binding), and `AXObjectCache.cpp`'s `LocalFrame&` and `RemoteFrame&` parameters (constructor, `rootObjectForFrame`, `setFrameInheritedState`, `setFrameGeometry`, `frameLoadingEventNotification`, `onRemoteFrameGainedFocus`): they are part of the sink's interface, so they go with AXF. `DocumentView.h` stays in five files that read the document's frame view for its layout state (`needsLayout`, `layoutContext`); they leave with the frame-view interface (LFV). `TextCheckingHelper.h` stays in `AccessibilityObject.cpp` for `checkTextOfParagraph`, which belongs to the editing model. `AccessibilityRootAtspi.cpp` and `AXObjectCacheAtspi.cpp` keep the page's AT-SPI root, which goes with the host adapter. `AccessibilityNodeObject.cpp` keeps `LocalDOMWindow.h` to name the window of a simulated keyboard event.
- AXF (a cache that needs no `LocalFrame`, `rootObjectForDocument`, `frameIdentifier` on the host), `AXDetachedRuntimeHost` and `Document::setAXSink`: the calls that were in the way (the page, focus, selection and frame view uses) are now host operations, so what is left of AXF is the cache's frame parameters listed above, which are part of the sink's interface and so change `dom/AXNotificationSink.h` and its pagerun callers; without a frameless cache the detached host would have nothing to run.
- `TextDecorationStyles` and `RenderTreeMutationScope` sit in `webkit/rendering/` because `rendertree` holds only a stub; they move with that directory. The `docs/cut` manifests do not list them or `AXTreeDump.*` yet.
- `AccessibilityObject.cpp` still includes `RenderTheme.h` (`theme().inflateRectForControlRenderer`, a metric of the control, no painting) and `ImageBuffer.h` (the image data attribute): both go when `cssstyle` and `gfxtypes` exist.
- AT-SPI: `Page` keeps the AT-SPI root only as an opaque pointer (#91); the bridge itself (`accessibility/atspi/**`) is still compiled with the tree and becomes a host adapter in its own package.
- Crate work: native code, tests, `src/lib.rs` and the C ABI shim wait for the crates listed under "Waits for".
- Stale manifest lines (`docs/cut/G7-axtree-sources.txt` still lists `isolatedtree/**`, `AXGeometryManager.cpp`, `AXTreeStore.cpp`, `AXCrossProcessSearch.cpp`, `AXLocalFrame.cpp`, `AXRemoteFrame.cpp` and `playstation/**`) are outside this package's paths.

## Purpose

Accessibility for a laid-out document: AXObjectCache, the AccessibilityObject class family (node, render, SVG, table, list, form-control, MathML objects), text markers, live regions, search, the AX tree dump, and optionally the AT-SPI bridge. It sits beside pagerun, not inside it (G7 decision L2). It reaches the runtime only through dom/AccessibilityLayer.h's AccessibilityRuntimeHost, and the runtime reaches it only through AXNotificationSink. The isolated tree is NOT really part of this crate on GTK: ENABLE_ACCESSIBILITY_ISOLATED_TREE is OFF, so those files compile to nothing.

## Depends on

- margen-wtf
- cssparse
- domtree
- svgdom (AccessibilitySVGObject, SVG title/desc/use/a elements)
- cssstyle (G4, not created yet: StyleChange.h in AXObjectCache.h; StyleResolver/ElementRuleCollector/RuleFeature/PseudoClassChangeInvalidation in AccessibilityNodeObject.cpp)
- rendertree (G5 N1, not created yet: RenderObject/RenderElement/RenderBox/RenderText/RenderTable*/RenderListBox/RenderImage/RenderLayer/RenderView/HitTestResult, ~59 rendering headers)
- boxlayout (G5 N2, not created yet: LayoutIntegrationLineLayout, LegacyLineLayout, InlineIterator*)
- the owner of rendering/editing (G3 O3 layout-dependent editing model: VisiblePosition, VisibleUnits, TextIterator, used in 17 and 12 AX files; G5-ownership.tsv assigns it to G3, but no crate exists for it)
- gfxtypes/textshape/imgcodec (G6, not created yet: platform/graphics headers, CachedImage/ImageBuffer facts)
- resload (G2, no crate exists yet: CachedImage)
- markdom (dev-dependency only, so tests can parse HTML)
- stylecompose (dev-dependency only, so tests can resolve style and build renderers for a document without pagerun)

## Where its code comes from

- webkit/Source/WebCore/accessibility/*.{h,cpp} (102 files, 2.6 MB). Compiled on GTK: 55 .cpp files, ~37.8k lines, after removing the always-empty units listed below
- webkit/Source/WebCore/accessibility/atspi/** (17 .cpp files plus xml/ for the generated AccessibilityAtspiInterfaces.h). Behind a cargo feature `atspi` (= USE_ATSPI, needs gio-2.0)
- new: webkit/Source/WebCore/accessibility/AXTreeDump.{h,cpp} (dumpAccessibility, moved out of webkit/Source/Margen/Engine.cpp:383-425)
- new: webkit/Source/WebCore/accessibility/AXDetachedRuntimeHost.{h,cpp} (the null host for use without pagerun)
- EXCLUDE from the manifest (compiled empty on GTK, or another port): accessibility/isolatedtree/** and AXGeometryManager.cpp and AXTreeStore.cpp (#if ENABLE(ACCESSIBILITY_ISOLATED_TREE), OFF for GTK); AXCrossProcessSearch.cpp (#if PLATFORM(COCOA)); AXLocalFrame.cpp and AXRemoteFrame.cpp (ENABLE_ACCESSIBILITY_LOCAL_FRAME 0 in wtf/PlatformEnable.h:120); accessibility/playstation/**. docs/cut/G7-axtree-sources.txt still lists all of these.

## Status before this plan

G7 owns this crate. Only package P0A is merged; every other package that touches axtree is still open.

Done:
- G7 P0 (#24, 858a93db): gate tooling, manifest docs/cut/G7-axtree-sources.txt (draft), and the 4-line stub crate crates/axtree.
- G7 P0A (#28, e45798ea): dom/AccessibilityLayer.{h,cpp} with AccessibilityRuntimeHost (~35 operations) and AccessibilityPageFreeOperations; page/AccessibilityRuntimeHostImpl.{h,cpp}; accessibility/AXAccessibilityLayer.{h,cpp} (axtreeLayer(), which calls AXObjectCache::create(document, host)); dom/ARIARoles.{h,cpp}; dom/AXTextChange.h; dom/AccessibilityRole.h (8f7167ea); the new AXNotificationSink operations with their AXObjectCache overrides.

Not done (checked against the tree at d03ba494):
- AXN1. page/PageRuntimeServicesProvider.cpp:97-101 still does makeUnique<AXObjectCache>(*document.frame(), &document) and never calls accessibilityLayer(). AXObjectCache.h:500 still has runtimeHostIsAlwaysSet = false.
- AXR1/AXR2. Page-runtime headers are still included across accessibility/: Editor.h 3 files, FrameSelection.h 4, Page.h 8, LocalFrameView.h 11, LocalFrame.h 7, Chrome/ChromeClient.h 7, FocusController.h 3, EventHandler.h 2, FrameLoader.h 4, plus EditorClient.h in AccessibilityRenderObject.cpp:56. No AX file calls runtimeHost() yet.
- AXN2. editing/{Editor,CompositeEditCommand,TypingCommand,FrameSelection,EditCommand,ReplaceSelectionCommand,AppendNodeCommand,TextCheckingHelper}.cpp and editing/atspi/FrameSelectionAtspi.cpp still include AXObjectCache.h.
- AXD. AXObjectTypes.h and AXTextStateChangeIntent.h are still in accessibility/.
- LFV. page/LocalFrameView.cpp has 14 AXObjectCache uses.
- SK, X-AX and accessibility/AXTreeDump.* do not exist.

Baselines (G7-design.md, "PR #24 corrections"): axtree own link seams 71, transitive 172 (full) / 165 (core); include scan 2,346 violations in 53 of 59 TUs, 2,401 of them into pagerun.

Lower prerequisites named by X-AX in G7-packages.md:
- G3 Z2: crates exist, but domtree/markdom/svgdom do not link (Settings::create(Page*) and others).
- G4 P12: cssstyle crate absent.
- G5 N1/N2: rendertree and boxlayout crates absent.
- G6 Z: gfxtypes, textshape and imgcodec absent.
- resload: no crate exists.

## Dependencies to cut

### axtree -> pagerun link symbol: Document's AX accessors are defined in a page-runtime file

**Evidence.** page/DocumentPageRuntime.cpp:483-491 defines Document::existingAXObjectCache() and Document::axObjectCache() as static_casts of axSink()/ensureAXSink(). accessibility/ calls them 168 times (grep -rE '(axObjectCache|existingAXObjectCache)\(\)' accessibility). DocumentPageRuntime.cpp is in G7-pagerun-sources.txt:52. accessibility/AXObjectCacheDocument.h is an empty transitional header ('P1 moves their definitions here'). No G7 package owns this.

**Cut.** Remove the two members from dom/Document.h:798-799. Add free inline functions `AXObjectCache* existingAXObjectCache(const Document&)` and `axObjectCache(const Document&)` (static_cast of axSink()/ensureAXSink()) in accessibility/AXObjectCacheDocument.h, and rewrite the 168 AX call sites mechanically. pagerun callers (Page.cpp 17, DocumentPageRuntime.cpp 7, PrintContext.cpp) use document.axSink() plus sink operations (AXN1). Defining Document members inside axtree is not an option: the G3 gate counts a member defined above dom as a seam.

### AXObjectCache requires a LocalFrame, so axtree cannot run on a document without pagerun

**Evidence.** AXObjectCache.h:299 `explicit AXObjectCache(LocalFrame&, Document*)`. AXObjectCache.cpp:7026-7033 `create(Document&, host)` returns nullptr when !document.frame(). The root comes from rootObjectForFrame(LocalFrame&) (AXObjectCache.cpp:1287-1309), i.e. getOrCreate(frame.view()), an AccessibilityScrollView over LocalFrameView. rootWebArea() (6214) needs m_document->view(). m_frameID comes from localFrame.frameID(). The design's claim that 'axtree can be used on a document without an interaction runtime' (D1) does not hold in the code today.

**Cut.** New package AXF (axtree-owned, after AXN1). The constructor becomes AXObjectCache(Document&) with an optional FrameIdentifier supplied by the host (`std::optional<FrameIdentifier> frameIdentifier(const Document&)` on AccessibilityRuntimeHost; the detached host returns nullopt). Add `AXCoreObject* rootObjectForDocument(Document&)`: with a view, the scroll-view root as today; without one, the web-area object of document.renderView(). rootObjectForFrame becomes a forwarder on the caller's side (the page runtime or a host adapter; not in axtree). AXObjectCache::create drops the frame() test.

### No sink for a frameless document; AccessibilityLayer::createSink requires a host

**Evidence.** dom/DocumentServicesProvider.cpp:175 the null provider's createAXSink returns nullptr. dom/Document.cpp:2625 ensureAXSink goes through DocumentServicesProvider::current(). AccessibilityLayer::createSink(Document&, AccessibilityRuntimeHost&) takes a non-null reference (AccessibilityLayer.h:183).

**Cut.** Add AXDetachedRuntimeHost in axtree (every operation returns today's detached-document answer: no focus, empty selection, actions fail, loadingProgress 0). The C ABI's axtree_attach(document) installs it with a domtree-level `Document::setAXSink(std::unique_ptr<AXNotificationSink>)` (a P0b addition to domtree, used only when no provider sink exists). With that, the sink a program installs and a test's sink take the same code path.

### axtree -> pagerun runtime calls (S3, 71 own seams)

**Evidence.** AccessibilityObject.cpp includes Editor/EventHandler/FocusController/FrameLoader/FrameSelection/LocalFrame/Page/Chrome/ChromeClient/RemoteFrame. AccessibilityRenderObject.cpp includes Editor/EditorClient/FrameSelection/FrameLoader/Page/Chrome. AccessibilityNodeObject.cpp includes EventHandler/FrameLoader/FrameSelection/LocalFrameView. AXObjectCache.cpp includes Chrome/Editor/FocusController/FrameLoader/Page/RemoteFrame(View)/Settings. atspi/AccessibilityRootAtspi.cpp includes FocusController/Page/LocalFrameView. AXSearchManager.cpp, AXLogger.cpp, AXCoreObject.cpp and AccessibilityScrollbar.cpp include LocalFrameView.h. AccessibilityScrollView.h:31 includes ScrollView.h.

**Cut.** AXR1 (AccessibilityObject.*) and AXR2 (everything else) as specified in G7-packages.md, through runtimeHost(); after AXN1. Gaps the brief does not cover: (a) AccessibilityRenderObject.cpp:1786/2033 read `editor().client()`, and the host currently returns EditorClient* (page/EditorClient.h, a pagerun header). Replace that with the specific boolean facts read there. (b) AccessibilityRenderObject.cpp:2597 calls `page->chrome().client().requestTextRecognition`. Add a host operation or drop it, since it is Cocoa image-overlay only. (c) AXCoreObject.cpp, AXLogger.cpp and AXSearchManager.cpp read LocalFrameView for geometry. Route them through FrameViewHost (G1) or the host.

### pagerun -> axtree notification calls (S1/S2/S4)

**Evidence.** AXObjectCache.h is included by page/{ChromeClient,EventHandler,FocusController,InteractionRegion,LocalFrameView,PageRuntimeServicesProvider,RemoteFrame,RemoteFrameView}.cpp and loader/FrameLoader.cpp. page/Page.cpp, page/DocumentPageRuntime.cpp and page/PrintContext.cpp include AXIsolatedTree.h and AXObjectCacheInlines.h. The editing files are listed in gate_status. PrintContext.cpp and DocumentPageRuntime.cpp are in neither AXN1's nor AXN2's ownership list.

**Cut.** AXN1 and AXN2 as specified, plus assign page/PrintContext.cpp and page/DocumentPageRuntime.cpp (AX lines) to AXN1. AXIsolatedTree is compiled out on GTK, so those includes can simply go behind ENABLE(ACCESSIBILITY_ISOLATED_TREE) or be removed.

### axtree -> paint and compose internals (smallest size: no paint code in axtree)

**Evidence.** AXCoreObject.cpp:48,2243 call TextDecorationPainter::stylesForRenderer (G6-owned painter, G5-ownership.tsv:548). AXUtilities.cpp:42,82 call RenderTreeBuilder::current() (renderer construction). AccessibilityObject.cpp:114 and AccessibilityRenderObject.cpp:127 include RenderTheme.h (G4 P7). AccessibilityObject.cpp:88 includes ImageBuffer.h. AccessibilityRenderObject.cpp:133 includes SVGImage.h.

**Cut.** (1) Move the style-only part of TextDecorationPainter::stylesForRenderer (style reads, no drawing) into a render-level helper (rendering/TextDecorationStyles.{h,cpp}, rendertree) that the painter and AX both call. (2) Replace RenderTreeBuilder::current() with a rendertree-level flag `RenderTreeMutationScope::isActive()` (or have RenderTreeBuilder publish to a render-level atomic) so AX never links the updater. (3) Use RenderTheme only for its metric/style facts from cssstyle/rendertree, never its paint half. (4) Reach SVGImage's root through the Image virtuals from G1 Z-C (AXR2 already says so) and keep ImageBuffer out by using NativeImage/Image metadata.

### Lower and sibling layers include AX headers (upward includes)

**Evidence.** dom/Quirks.cpp:81 includes AccessibilityObject.h and calls AccessibilityObject::ariaRoleToWebCoreRole at :2029, under PLATFORM(IOS_FAMILY)||ENABLE(TOUCH_EVENTS)||ENABLE(TOUCH_EVENT_REGIONS); off on this build but vendored into crates/domtree/native. paint/g5/a1/RenderObjectPaint.cpp:33 includes accessibility/AXUtilities.h (paintcompose sits below axtree). rendering/AccessibilityRegionContext.{h,cpp} is AX logic inside render and paint (PaintInfo.h, RenderLayer.cpp, ScrollView.cpp, FrameViewPaint.cpp), and G1 kept its 9 edges as an explicit exception.

**Cut.** Quirks.cpp: switch to ARIARoles::ariaRoleToWebCoreRole (dom/ARIARoles.h, already exists), owned by domtree. RenderObjectPaint.cpp: drop the include, or use the render-level isRenderHidden helper moved from AXUtilities (isRenderHidden/isVisibilityHidden are pure style reads that belong in cssstyle/rendertree). AccessibilityRegionContext: the owner forbids exceptions, so it should only record region data (rects per renderer) and post them through AXNotificationSink::onPaint... Confirm it includes no accessibility/ header; today it includes only AXNotificationSink.h, which is legal. Then record it as resolved rather than excepted.

### Data headers that pagerun still includes from accessibility/

**Evidence.** editing/EditCommand.h, editing/FrameSelection.h, WebCorePrefix.h -> AXTextStateChangeIntent.h; editing/CompositeEditCommand.h, page/RemoteFrame.h, page/RemoteFrameClient.h -> AXObjectTypes.h.

**Cut.** AXD: git mv both to dom/ (same basename). Remove AXTextStateChangeIntent.h from WebCorePrefix.h.

## Ready to start

Yes.

### Waits for

- Engine-side source cuts can start today in this order: AXN1, then (AXR1 | AXR2 | AXF | accessor relocation) in parallel, plus AXN2 and AXD. Their verification needs the integrated CMake build, which exists only on the old build container (g7-gate.sh, check-quick/full, margen_drive dumps).
- Building the crate (vendoring native/ and linking tests) waits for: domtree/svgdom/markdom linking on their own (the other team's Settings::create(Page*), URLKeepingBlobAlive, ThreadableBlobRegistry, FormData, cryptographicDigestForBytes fix); cssstyle (G4 P12); rendertree and boxlayout (G5 N1/N2), which also host the rendering/editing model; G6 Z leaves (gfxtypes, textshape, imgcodec); a resload crate (none exists)
- stylecompose's X-SC crate, as a dev-dependency, so tests can build renderers without pagerun
- scripts/vendor-crates.sh / extract-native.py on the configured whole-engine build dir, for vendoring and generated headers (Settings.h, AccessibilityAtspiInterfaces.h, HTMLNames, ...)

## First task

Package AXN1+ : route AX sink creation through the accessibility layer and make every AXObjectCache carry a runtime host. This is the merge-order gate for all later axtree work (G7-packages.md, decision F1).

Goal: no file in pagerun constructs AXObjectCache. Every cache gets the process-lifetime AccessibilityRuntimeHostImpl. The debug ASSERT in AXObjectCache::runtimeHost() is on. pagerun's AX notifications go through AXNotificationSink.

Files (engine tree webkit/Source/WebCore; work on a branch, the repo is not read-only for the implementer):
1. page/PageRuntimeServicesProvider.{h,cpp}. createAXSink (cpp:97-101) becomes `if (!AXNotificationSink::accessibilityEnabled() || !document.frame()) return nullptr; auto* layer = accessibilityLayer(); return layer ? layer->createSink(document, runtimeHost()) : nullptr;` where runtimeHost() returns a NeverDestroyed<AccessibilityRuntimeHostImpl>. Remove `#include "AXObjectCache.h"`.
2. accessibility/AXObjectCache.h:500: runtimeHostIsAlwaysSet = true.
3. Source/Margen/MargenComposition.cpp: confirm registerAccessibilityLayer(axtreeLayer()) and registerAccessibilityPageFreeOperations run before the first Page (P0A added them, d381235a). g1_plumbing.cpp:4853-4855 must still hold.
4. AX call sites, each replaced by document.axSink() plus the existing P0A sink operation, under the same null checks:
   - page/{ChromeClient,EventHandler,FocusController,InteractionRegion,RemoteFrame,RemoteFrameView}.cpp
   - page/Page.{h,cpp}: progress, onAccessibilityPaintStarted, axObjectCache()
   - loader/FrameLoader.cpp
   - page/PrintContext.cpp and page/DocumentPageRuntime.cpp: AX lines only. These two are unowned in the docs; take them here. The AXIsolatedTree/AXObjectCacheInlines includes compile out on GTK, so guard them with ENABLE(ACCESSIBILITY_ISOLATED_TREE) or remove them.
   - A missing operation goes in a separate 'P0b: <what>' commit touching only dom/AXNotificationSink.h and the AXObjectCache overrides.
5. Do NOT touch accessibility/AccessibilityObject.* (AXR1), the other AX files (AXR2), editing/* (AXN2) or page/LocalFrameView.* (LFV).

Steps:
1. Run scripts/g7-gate.sh --report-only and python3 scripts/g7-includes.py --report-only on the listed files; record the before numbers.
2. Edit.
3. Build the six Margen targets (margen_render margen_reftest margen_features margen_snapshot margen_drive margen_smoke) plus margen_g1_plumbing.
4. Run scripts/check-quick.sh (ratchet GREEN, F01-F29 pass, including F23 accessibility) and check-full.sh.
5. Capture margen_drive accessibility dumps for tests/samples/*.html before and after; they must be byte-identical.
6. Re-run both g7 reports: no pagerun->axtree seam may have its source in these files, and no count may grow. The G1/G2 gates must not grow either.

Done criteria:
- the pagerun->axtree seams from page/ and loader/ are 0;
- runtimeHostIsAlwaysSet is true and no debug-build ASSERT fires in the full tier;
- the dumps are identical; the quick and full tiers are GREEN with 0 lost and golden lists unchanged;
- no test is weakened.

`margen-build axtree` is NOT a criterion for this task. The crate has no native code until X-AX, so say so in the PR rather than adding a trivial test.

Parallel follow-up that can be briefed now (separate agent): SK for axtree. Write crates/axtree/shim/axtree_ffi.{h,cpp} (axtree_enable, axtree_attach(document), axtree_dump(document) -> owned UTF-8, role/name/value by node handle, drop functions) and src/lib.rs safe wrappers. Use `#[ignore]` tests until X-AX, with build.rs gated on native/ existing, so that `margen-build axtree` passes honestly.

## Tests to add

- crates/axtree/tests/dump.rs: parse each tests/samples/*.html with markdom, resolve style and build renderers through the stylecompose dev-dependency, lay out with boxlayout, call axtree::attach + axtree::dump. Compare byte for byte with goldens produced once by the integrated engine (margen_drive's accessibilityTree, which runs through the same AXTreeDump), checked into crates/axtree/tests/golden/
- crates/axtree/tests/f23.rs: port of Margen/features.cpp testF23. Heading "Title", Link "link", Button "Go", Checkbox "Agree" (aria-label), List/ListItem "one", Image "Picture" (alt), Table "Cap" with Row/Cell; the dump is deterministic; a new document gives a new tree
- crates/axtree/tests/detached.rs: with AXDetachedRuntimeHost, focusedUIElement is null, the selected text range is empty, press() returns false, loadingProgress is 0, and nothing crashes on a document that has no view
- crates/axtree/tests/roles.rs: role, name and value queries by node handle for ARIA roles (role=button/list/listitem/presentation/none), aria-label, aria-labelledby, aria-describedby, alt, title, <label for>, <input type=range> value, <progress>/<meter> value
- crates/axtree/tests/notifications.rs: change the DOM after attach (setAttribute aria-hidden, remove a node, insert a child) and check that the dump updates (children-changed handling with no page)
- crates/axtree/tests/svg.rs: an inline <svg> with <title>/<desc>/<a> gives AccessibilitySVGObject roles and names
- crates/axtree/tests/mathml.rs: <math> roles, if MathML is enabled in the profile
- feature `atspi`: crates/axtree/tests/atspi_registry.rs builds AccessibilityObjectAtspi wrappers without a D-Bus connection and checks the interface lists per role (no bus needed)
- isolation test (scripts/check-isolation.sh axtree plus the design 5.3 regex): no symbol matching the pagerun set (Page|LocalFrame|LocalFrameView|FrameLoader|EventHandler|Editor|FrameSelection|FocusController|Chrome), Margen::, Sk[A-Z] outside textshape, or GPU in the linked test binary; nm proves the tests exercise axtree_dump

## Files outside the crate that change

- webkit/Source/WebCore/page/PageRuntimeServicesProvider.{h,cpp} (AXN1: createAXSink -> accessibilityLayer()->createSink with the process-lifetime AccessibilityRuntimeHostImpl)
- webkit/Source/WebCore/accessibility/AXObjectCache.h (runtimeHostIsAlwaysSet = true; frameless constructor; rootObjectForDocument)
- webkit/Source/WebCore/page/{ChromeClient,EventHandler,FocusController,InteractionRegion,RemoteFrame,RemoteFrameView,Page,DocumentPageRuntime,PrintContext}.cpp, page/Page.h, loader/FrameLoader.cpp (AXN1: sink operations instead of AXObjectCache)
- webkit/Source/WebCore/page/LocalFrameView.{h,cpp}, platform/ScrollView.cpp (LFV)
- webkit/Source/WebCore/editing/{Editor,CompositeEditCommand,TypingCommand,FrameSelection,EditCommand,ReplaceSelectionCommand,AppendNodeCommand,TextCheckingHelper,TextManipulationController}.{h,cpp}, editing/atspi/FrameSelectionAtspi.cpp (AXN2)
- webkit/Source/WebCore/dom/Document.h (remove existingAXObjectCache/axObjectCache members; add setAXSink), dom/Document.cpp, dom/DocumentServicesProvider.cpp
- webkit/Source/WebCore/dom/AccessibilityLayer.h + page/AccessibilityRuntimeHostImpl.{h,cpp} (P0b-only additions: frameIdentifier, replacements for editorClient facts, requestTextRecognition)
- webkit/Source/WebCore/dom/Quirks.cpp (ARIARoles), then scripts/vendor-crates.sh domtree
- webkit/Source/WebCore/paint/g5/a1/RenderObjectPaint.cpp (drop the AXUtilities.h include)
- webkit/Source/WebCore/rendering/TextDecorationPainter.{h,cpp} + new rendering/TextDecorationStyles.{h,cpp}; rendering/updating/RenderTreeBuilder.{h,cpp} (mutation-scope flag)
- git mv accessibility/AXObjectTypes.h and accessibility/AXTextStateChangeIntent.h -> dom/ (AXD); WebCorePrefix.h; Headers.cmake
- webkit/Source/Margen/Engine.cpp (accessibilityTree calls AXTreeDump), Source/Margen/MargenComposition.cpp
- webkit/Source/WebCore/Sources.txt, SourcesGTK.txt (new AXTreeDump.cpp, AXDetachedRuntimeHost.cpp, TextDecorationStyles.cpp)
- docs/cut/G7-axtree-sources.txt (drop isolatedtree/**, AXGeometryManager, AXTreeStore, AXCrossProcessSearch, AXLocalFrame, AXRemoteFrame, playstation/**; tag atspi/** with feature `atspi`)
- scripts/native/axtree.{flags,sources} (new); scripts/vendor-crates.sh (add axtree with --skip-vendored for every lower crate)
- Cargo.toml is not touched (axtree is already a member)

## Risks

- The documented premise is false in code. D1 and X-AX assume axtree works on a document without pagerun, but AXObjectCache needs LocalFrame& (AXObjectCache.h:299; create() returns nullptr without document.frame()) and the AX root is an AccessibilityScrollView over LocalFrameView. Without the AXF cut and AXDetachedRuntimeHost, the X-AX tests cannot be written.
- 168 AX call sites use Document::axObjectCache()/existingAXObjectCache(), which pagerun defines (DocumentPageRuntime.cpp:483-491). No G7 package owns this cut, so even after AXR1/AXR2 the axtree archive would keep an undefined pagerun symbol.
- Overlap with paintcompose/rendertree: rendering/AccessibilityRegionContext.* is AX-region logic inside render and paint under a G1 exception, and paint/g5/a1/RenderObjectPaint.cpp includes AXUtilities.h. AXUtilities' isRenderHidden/isVisibilityHidden/safeStyleFrom are style helpers that cssstyle or rendertree should own. Ownership has to be decided, or the same helper ends up in two crates.
- Overlap with the rendering/editing owner: VisiblePosition (257 uses in 17 AX files), TextIterator and VisibleUnits are the G3 O3 layout-dependent editing model. G5-ownership.tsv assigns them to G3, but no crate is named for them. If they end up in pagerun, axtree depends upward again.
- Overlap with pagerun on text-change capture (S4/AXN2): AccessibilityReplacedText moves into axtree while editing captures plainText. A mismatch with stringForVisiblePositionRange silently changes AT-SPI text events, and only the full tier plus AT-SPI event logs would catch it.
- The crate description over-claims. 'Isolated tree' and cross-process/local-frame code are compiled out on GTK (ENABLE_ACCESSIBILITY_ISOLATED_TREE OFF, ACCESSIBILITY_LOCAL_FRAME 0, AXCrossProcessSearch PLATFORM(COCOA)), yet G7-axtree-sources.txt lists them. If they are vendored they bloat the crate and drag in their includes (AXIsolatedTree.cpp includes Chrome/FrameSelection/LocalFrameView/Settings) for nothing.
- AT-SPI pulls in gio-2.0 and D-Bus at runtime, and AccessibilityRuntimeHost::accessibilityRootObject returns AccessibilityRootAtspi*. Without a cargo feature `atspi`, every axtree build needs GLib/GIO, and the host interface carries a platform type.
- Settings coupling: AX reads document->settings() (AXObjectCache.cpp:458/6397/6772, AccessibilityObject.cpp:3979/4258/4266, AccessibilityMathMLElement.cpp:76, AXCrossProcessSearch.cpp). Settings::create(Page*) is one of the symbols domtree currently fails to link on. AccessibilityObject.cpp:4258-4266 also writes frame->settings() (preventKeyboardDOMEventDispatch), which is runtime state and must become a host operation.
- Vendoring needs the configured whole-engine build dir (generated Settings.h, HTMLNames, AccessibilityAtspiInterfaces.h, compile flags in scripts/native/axtree.flags), which exists only on the old build container. The engine-side cuts also need that container's integrated build for parity checks; margen-build cannot verify them.
- The dependency chain is long: rendertree, boxlayout, cssstyle, gfxtypes, textshape, imgcodec and resload crates do not exist yet. axtree is near the top of the stack, so crate extraction is days or weeks away even if every axtree-side cut lands now.
- AXN1 must merge before AXR1/AXR2 (decision F1). Running AXR packages in parallel before AXN1 would quietly turn live-page answers into detached ones without any test failing.

## Size

About 58 hours; about 55 C++ files.
