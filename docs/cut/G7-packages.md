# G7 implementation packages

G7 composes the crates that G1–G6 separate, cuts the couplings between the upper components (pagerun, axtree, docshot, the facade, pageview, hostbridge), and proves that the Phase 1 suites pass through the crate pipeline with the same pass lists (`docs/cut/G7-design.md`). The integrated renderer stays the parity oracle. Each numbered section is a brief that can be handed to its package agent together with this introduction.

Read `CLAUDE.md`, `docs/CUT-PLAN.md` (including its Scope rule), `docs/cut/G7-design.md` sections 0–6 and its "P0 deviations", and `docs/cut/G1-design.md` D8–D11 (the interface rules G7 follows). Preserve call order, guards, default arguments, lazy evaluation and object lifetimes. Old entry points coexist with the new interfaces only where G7-design D8 names them. Closing step Z removes them. Files named here are relative to `webkit/Source/WebCore/` unless they start with `Source/Margen/` (= `webkit/Source/Margen/`), `crates/`, `scripts/`, `docs/` or `tests/`.

**Start column.** *now* means the package can start as soon as G7 P0 has merged, before G1 Z-D, before G2 closes and before G3–G6 close: none of its files is owned by an open package of another gate (checked against the G3–G6 package lists and Z-D's exclusive list on 2026-12-01). *after X* means that merge must happen first.

| Package | Content | Start | Depends on | Size |
|---|---|---|---|---|
| P0 | gate tooling, manifests, composition root, `Engine.cpp` split, `host.h`/`EmbeddingHost.h` split, workspace stubs | **immediately** | — | ½ day |
| P0A | accessibility interfaces (`AccessibilityLayer`, `AccessibilityRuntimeHost` + pagerun implementation, new `AXNotificationSink` operations + `AXObjectCache` overrides, `ARIARoles`, `AXTextChange.h`) | **immediately** (parallel to P0) | — | ½ day |
| AXR1 | axtree → runtime: `AccessibilityObject.cpp` | now (after AXN1) | P0, P0A, AXN1 | ½ day |
| AXR2 | axtree → runtime: the other AX files, `AXObjectCache.cpp`, SVG image root | now (after AXN1) | P0, P0A, AXN1 | ½ day |
| AXN1 | pagerun → axtree notifications: page/ and loader/ callers, sink factory | now | P0, P0A | ½ day |
| AXN2 | pagerun → axtree notifications: the editing runtime, text-change data | now | P0, P0A | ½ day |
| LFV | `LocalFrameView`: AX notifications and the paint driver split into `paint/compose/` | now | P0, P0A | ½ day |
| DS | docshot: capture from a `Document`, crate scaffolding | now | P0 | ¼–½ day |
| HB | hostbridge crate | now | P0 | ¼ day |
| EMB1 | pagerun embedding: page lifecycle, load, layout, viewport, scrolling, settings, strategies | now | P0 | ½ day |
| EMB2 | pagerun embedding: input, IME, focus, editing commands, clipboard, pickers, clients | now | P0 | ½ day |
| SK | C ABI and Rust bindings for pagerun, axtree, stylecompose, paintcompose | now | P0 | ½ day |
| PH | parity harness scripts and the drive corpus, proven integrated-vs-integrated | now | P0 | ½ day |
| MF | `margen` facade crate (Rust API, C ABI, `integrated-link` mode) and `margen-tools` | now (after HB) | P0, HB | ½ day |
| PV | `pageview` crate | now (after MF) | MF | ¼ day |
| OVL | pagerun → GPU/Skia: page-overlay layers, memory release, coordinated scrolling | after G6 P0 | P0, G6 P0 | ½ day |
| AXD | relocation of AX data headers used by pagerun into `dom/` | after G1 Z-D | AXN1, AXN2 | ¼ day |
| R7 | relocation of the embedding files into `page/embedding/`, docshot classification | after G1 Z-D | EMB1, EMB2, DS | ¼ day |
| AN | accelerated-animation factory (G5 decision 5) | after G3's animation package and G5's `KeyframeEffect` hand-off | P0 | ¼ day |
| X-DT | `domtree`, `markdom` and `svgdom` crate extraction (handed over by G3 Z, 2026-12-08: G3-design.md "Z: results", items Z50 and Z51) | after G2 Z (`webnames`, `cssmodel`/`resload` crates), G6 Z3-Z5 (`gfxtypes`, `textshape`, `paintlist`) and G3 Z; svgdom also after its 18 seams close (G2 Z, G6 P3, G6 P9) | SK | ½ day |
| X-SC | `stylecompose` crate extraction | after G4 R + P12, G3 Z, G5 N1/N2 | SK | ½ day |
| X-PC | `paintcompose` crate extraction | after G5 N1/N2, G6 Z | SK, LFV, OVL, AN | ½ day |
| X-AX | `axtree` and `docshot` crate extraction | after G3 Z, G4 P12, G5 N1/N2 | AXR*, AXN*, AXD, DS, SK | ½ day |
| X-PR | `pagerun` crate extraction | after G2 Z and every X above | EMB*, OVL, LFV, R7 | ½ day |
| X-M | composition: `margen` on crates, partition, isolation, examples | after X-PR, G6 Z | MF, PH, PV | ½ day |
| Z | strict gate and full parity | after G1–G6 close and all G7 packages | everything | ½ day + run time |

**Merge order (PR #28 decision F1).** AXN1 merges before AXR1 and AXR2. Until AXN1 switches `PageRuntimeServicesProvider::createAXSink` to `accessibilityLayer()`, every `AXObjectCache` is built directly and `runtimeHost()` is null, so an AXR package that merged first would turn live-page answers (`insertText`, `setFocused`, `loadingProgress`, focus and selection queries, `press`'s form-protection reset, `document()`) into detached-document answers without any test noticing. The host is process-lifetime: AXN1 creates one `NeverDestroyed<AccessibilityRuntimeHostImpl>` and passes it to every `createSink`. When AXN1 lands it also sets `AXObjectCache::runtimeHostIsAlwaysSet` to `true`, which enables the debug ASSERT in `runtimeHost()`. Two operations are never reached through the host: `selectionExtendedToLineBoundary` and `scrollRectToVisible` need no page and work on detached documents today, so AXR1/AXR2 call `accessibilityPageFreeOperations()` (never null after `composeEngine()`) for them and never return empty or false because a host is null.

**P0A operations that no caller uses yet (PR #28 finding 3, owners).** Declared by P0A in `P0b:` commits; the owner switches the callers and removes the `AXObjectCache.h` include.

| Operation | Caller today | Owner |
|---|---|---|
| `AXNotificationSink::onTopDocumentLoaded(RenderView&)`, `onNonTopDocumentLoaded(RenderView&)` | `page/DocumentPageRuntime.cpp` (`Document::implicitClose`, `PLATFORM(COCOA/WIN/GTK)`, active in this build); no package lists this file, so AXN1 takes its AX lines (as for `prepareForDocumentDestruction`) | AXN1 |
| `AXNotificationSink::accessibilityEnhancedUserInterfaceEnabled()` | `page/EventHandler.cpp` (two reads) | AXN1 |
| `AXNotificationSink::isIsolatedTreeEnabled()` | `page/Page.cpp` (`doAfterUpdateRendering`), `page/LocalFrameView.cpp` | AXN1 (Page.cpp), LFV (LocalFrameView.cpp) |
| `AXNotificationSink::shouldSpellCheck()` | `editing/TextCheckingHelper.cpp` | AXN2 |
| `AXTextReplacement::replacedRange` (a `VisiblePositionIndexRange`, moved to `dom/AXTextChange.h`) | `Editor.cpp`, `TypingCommand.cpp` (`setRangeDeletedByUnapply`) | AXN2 |

P0 and P0A start immediately and in parallel. Then the twelve packages AXR1, AXR2, AXN1, AXN2, LFV (after P0 and P0A), DS, HB, EMB1, EMB2, SK, PH (after P0) and MF (after HB) run in parallel, each on disjoint files (lists below, checked for duplicates). They depend on each other only through P0's and P0A's interfaces.

**Shared-file rule.** Interface headers and their implementations belong to P0 and P0A. A package that needs a missing operation adds it in a separate `P0b: <what>` commit that touches only the interface header and its implementations (`dom/AccessibilityLayer.h` + `page/AccessibilityRuntimeHostImpl.cpp`; `dom/AXNotificationSink.h` + `accessibility/AXObjectCache.{h,cpp}` overrides; `page/embedding/EmbeddingHost.h` + its facade implementation). Check sibling G7 branches read-only before adding one and declare it identically. SHARED BUILD FILES (lead standing rule, 2026-12-01): make the `Sources.txt`, `Headers.cmake` and CMake insertions your package needs yourself. Additions only, in alphabetical position inside the right blocks, never the `Sources.txt` end block, no edits to others' lines. Use one separate "P0b: <pkg> wiring" commit and list it in the PR. Never wait for the lead to apply them. G7 P0 adds every G7 crate to the workspace `Cargo.toml` once; no other G7 package edits `members`. Never downcast to `LocalFrameView`, never route through `DocumentHost::localFrame()`, and never add a page-runtime or accessibility include to a lower file.

**Measurement for every package.** `scripts/g7-gate.sh --report-only` (from P0) before and after: own and transitive seams per component and the seams whose source is in the package's files; `python3 scripts/g7-includes.py --report-only <your files>` before and after. Both must go down and never up. Also confirm `scripts/g1-gate.sh --report-only` and `scripts/g2-gate.sh --report-only` did not grow. Build the changed TUs, then the six Margen targets (`margen_render margen_reftest margen_features margen_snapshot margen_drive margen_smoke`), then `check-quick.sh` (ratchet GREEN, F01–F29 passing). Golden lists stay unchanged. Packages that touch painting, editing or accessibility also run the full tier (LFV, OVL, AXN2, AXR1, AXR2, EMB2, Z). Packages that touch `Source/Margen` also run `scripts/check-viewer.sh` (EMB1, EMB2, MF, PV) and `scripts/check-profiles.sh` (EMB1, EMB2, OVL, MF).

## P0 — Gate tooling, manifests, composition root, facade scaffolding

**Own:** new `scripts/g7-gate.sh`, `scripts/g7-closure.py`, `scripts/g7-includes.py`, `scripts/g7-partition.py`; new `docs/cut/G7-design.md`, `docs/cut/G7-packages.md` (from `~/briefs/g7-design.md` and `~/briefs/g7-packages.md`, plus "P0 deviations"), `docs/cut/G7-{pagerun,axtree,docshot,paintcompose,stylecompose,margen,pageview}-sources.txt`, `docs/cut/G7-unlinked.txt`; new `Source/Margen/MargenComposition.{h,cpp}`, new `Source/Margen/EngineInteraction.cpp` and `Source/Margen/EngineImpl.h` (mechanical split), `Source/Margen/Engine.cpp` (the split and the `composeEngine()` call only), `Source/Margen/include/margen/margen.h` and new `include/margen/host.h` (the D5 split, no other change), new `page/embedding/EmbeddingHost.h` (today's `Margen::ClientHost` from `MargenClients.h`, renamed into namespace `WebCore`; `Margen::ClientHost` becomes a `using` alias so `MargenClients` compiles unchanged) and the matching lines of `Source/Margen/MargenClients.h`, `Source/Margen/CMakeLists.txt` (new Margen sources), `Sources.txt`/`Headers.cmake` additions, workspace `Cargo.toml` (`members` += `crates/{hostbridge,docshot,axtree,pagerun,stylecompose,paintcompose,margen,margen-tools,pageview}`) and a stub `Cargo.toml` + `src/lib.rs` (doc comment only, no dependencies) for each.

**Implement:**

1. Gate (design 5). `g7-closure.py` imports `symbol-closure.py`'s graph functions (do not edit `symbol-closure.py`; G2/G3/G6 own its options) and implements the design's two modes: `own` (lower-crate directories are dead ends, reached but not expanded and never seams) and `transitive`. The graph includes the Margen tool objects (`Source/Margen/CMakeFiles/margen_drive.dir/**/*.o` of the selected build), cached privately in `build/closure/g7-graph.pkl`. Copy roots and regexes from `~/briefs/g7-files/run.sh`/`run2.sh`/`g7measure.py`; the paintcompose roots are `Margen::Page::paint` until LFV lands, then the `paint/compose` entry points. `g7-gate.sh [--report-only]` runs link, include and partition (5.1, 5.2, 5.4) and writes `build/closure/g7/g7-counts.json`; parity (5.5) is PH's script and is invoked only by Z. Fail on missing inputs even in report-only mode. `g7-includes.py` is the per-TU scan of `extract-native.py` over the manifests (modelled on `g2-model-includes.py`), with the rules of design 5.2. `g7-partition.py` implements 5.4; until crates exist it reports the integrated link inputs mapped to the draft manifests (unmapped TUs listed).
2. Manifests: classify by directory and by the design's section 0. Every TU of `Source/Margen` is classified (pagerun embedding, docshot, margen, pageview, tools). The `stylecompose` and `paintcompose` manifests list the directories G4 (`compose/**`) and G5/G6 (`paint/g5/**`, `paint/compose/**`, painters) will fill, as patterns.
3. Composition root (S13): `Margen::composeEngine()` called once at the start of `Engine::create`, before the first page. It starts empty except for a comment block that lists the installer slots for G3 (`registerEngineDOMLayers`), G4 (compose bootstrap), G5 (stage attach), G6 (`installSkiaPaintBackend`, GPU module), P0A (`registerAccessibilityLayer`), OVL/AN (paintcompose factories). Installers are added by their owners as one line each. **G3 Z21 (recorded 2026-12-08):** `registerAnimationLayer()` (`animation/DocumentAnimationExtension.cpp`) has one caller, `registerEngineDOMLayers()` in `page/EngineDOMLayers.cpp`, which `Page::Page` and `PageRuntimeServicesProvider::registerOnce()` call; the G3 slot of `composeEngine()` is that function, so no separate animation line is needed. The registration installs the production element resolver (`ElementAnimationExtension::setResolver`), so a document created before any `Page` sees real animation data once `composeEngine()` has run; the two page-side calls become redundant but harmless (the installers are idempotent), and X-margen removes them.
4. `Engine.cpp` split: move the `#if MARGEN_INTERACTION` operations (mouse/wheel/key/IME/focus/selection/clipboard/pickers and their helpers `toPlatformModifiers`, `keyInfoFor`, `runEditorCommand`) unchanged into `EngineInteraction.cpp`; `Page::Impl` moves into `EngineImpl.h` so both TUs see it. No behaviour change.
5. `host.h` split (D5) and `EmbeddingHost.h`.
6. Record baselines in "P0 deviations": `g7-gate.sh --report-only` own/transitive seams per component (expected near 94/71/0/10 own and 231/196/134/231 transitive, less what Z-C removed), the per-TU include baseline, the partition report.

**Verify:** syntax-check every new header on its own and every changed `.cpp`; build the six targets and `margen_g1_plumbing`; quick tier; `check-viewer.sh` and `check-profiles.sh` (the Engine split touches the viewer's engine and the core profile). `g1-gate.sh`/`g2-gate.sh --report-only` unchanged.

**Do not touch:** `scripts/symbol-closure.py`, `scripts/check-*.sh`, any lower-gate interface (`DocumentHost.h`, `DocumentServicesProvider.*`, `PaintBackend.h`, `DOMLayerRegistry.h`), accessibility and AX interface files (P0A), `page/LocalFrameView.*` (LFV), `page/PageRuntimeServicesProvider.cpp` (AXN1), editing files (AXN2), golden lists.

## P0A — Accessibility interfaces and their implementations

**Own:** new `dom/AccessibilityLayer.{h,cpp}`, new `page/AccessibilityRuntimeHostImpl.{h,cpp}`, new `accessibility/AXAccessibilityLayer.{h,cpp}`, new `dom/ARIARoles.{h,cpp}`, new `dom/AXTextChange.h`; additions to `dom/AXNotificationSink.h` (one block at the end) and the matching overrides in `accessibility/AXObjectCache.{h,cpp}` (additions only); the one-line forwarder in `accessibility/AccessibilityObject.cpp` (`ariaRoleToWebCoreRole` → `dom/ARIARoles`); one installer line in `Source/Margen/MargenComposition.cpp` (in your wiring commit; if P0 has not merged when you finish, rebase onto it).

**Implement:** design 3.1 and S1–S5 interfaces.

1. `AccessibilityRuntimeHost`: mine every runtime call from the 71 axtree seams (`~/briefs/g7-files/axtree-own.txt`, "seams:" list, and `grep` of `accessibility/**` for `Editor`, `FrameSelection`, `Page`, `LocalFrameView`, `FocusController`, `EventHandler`, `FrameLoader`, `localMainFrame`) and copy each signature; implement each operation in `page/AccessibilityRuntimeHostImpl.cpp` with the body the AX call site runs today (move the code, do not rewrite it). One host per `Page`, owned by the page's services provider (G1), passed to `createSink`.
2. `AccessibilityLayer` + registry (`registerAccessibilityLayer`, `accessibilityLayer()`); `AXAccessibilityLayer::createSink` constructs `AXObjectCache` exactly as `PageRuntimeServicesProvider::createAXSink` does today, and stores the host in the cache (a `CheckedPtr<AccessibilityRuntimeHost>` member, accessor `runtimeHost()` for AX objects).
3. New `AXNotificationSink` operations: mine them from the 23 pagerun files that include AX headers (`grep -rln 'AXObjectCache\|AccessibilityObject' page editing loader history`) plus `postTextReplacement`/`postTextStateChange` (S4) with the data header `dom/AXTextChange.h` (`AXTextReplacement`, edit type). Each `AXObjectCache` override forwards to the existing method with the same arguments.
4. `dom/ARIARoles.{h,cpp}`: the ARIA role string table moved from `AccessibilityObject::ariaRoleToWebCoreRole` (the AX function forwards).
5. Old call paths stay; AXN1/AXN2/LFV/AXR1/AXR2 switch callers. `PageRuntimeServicesProvider::createAXSink` keeps constructing the cache directly until AXN1 switches it to the layer.

**Verify:** syntax-check every new header on its own; build the six targets; quick tier; `accessibilityTree()` outputs on `tests/samples/*.html` unchanged; record the operation inventory (one line per operation with its source call site) in the PR.

**Do not touch:** the callers (other packages), `Source/Margen/**` except the one installer line, gate scripts.

## AXR1 — axtree → runtime: `AccessibilityObject.cpp`

**Own:** `accessibility/AccessibilityObject.{h,cpp}`, `accessibility/AccessibilityObjectInlines.h`.

**Implement:** S3. Replace every runtime call of the 41 seams whose source is `AccessibilityObject` (`replaceTextInRange`, `performTextOperation`, `misspellingRange`/`misspellingRanges`, `textInputMarkedTextMarkerRange`, `rangeOfStringClosestToRangeInDirection`, `setFocused`, `press`, `scrollToMakeVisible`, `visiblePositionForPoint`, `localMainFrame`, `focusedUIElementInAnyLocalFrame`, `loadingProgress`, `isWithinHiddenWebArea`, `isEditableWebArea`) with the `AccessibilityRuntimeHost` operation P0A created (obtained from the object's `AXObjectCache`, which receives the host at creation through `AccessibilityLayer::createSink`). A null host gives the detached-document answer the code returns today when `frame()`/`page()` is null. Remove the page-runtime includes (`Editor.h`, `FrameSelection.h`, `LocalFrameView.h`, `FocusController.h`, `EventHandler.h`, `FrameLoader.h`, `Page.h`).

```cpp
// Before
RefPtr frame = this->frame(); if (!frame) return false;
frame->editor().replaceSelectionWithText(string, Editor::SelectReplacement::Yes, Editor::SmartReplace::No);
// After
CheckedPtr host = runtimeHost(); if (!host) return false;   // same early return as the null frame
host->replaceSelectionWithText(*document(), string, true, false);
```

**Verify:** `g7-gate.sh --report-only`: no axtree seam whose source is `AccessibilityObject`; `accessibilityTree()` outputs and AX-related F-tests identical; full tier.

**Do not touch:** `AXObjectCache.*` and the other AX files (AXR2), `dom/AccessibilityLayer.h` except by `P0b:`.

## AXR2 — axtree → runtime: the other AX files

**Own:** `accessibility/AccessibilityRenderObject.{h,cpp}`, `AccessibilityNodeObject.{h,cpp}`, `AccessibilityScrollView.{h,cpp}`, `AccessibilityMenuListPopup.{h,cpp}`, `atspi/AccessibilityObjectAtspi.cpp`, `atspi/AccessibilityRootAtspi.cpp`, `AXObjectCache.cpp` (except P0A's additions, which it keeps), `AXObjectCache.h` (after P0A merges), every other existing `accessibility/**` file not owned by AXR1 or P0A (new files created by P0A and EMB1, such as `AXAccessibilityLayer.*` and `AXTreeDump.*`, are not yours).

**Implement:** S3 for the remaining 30 seams: `setValue`, `setSelectedTextRange`, `setSelectedVisiblePositionRange` (through the host), `visiblePositionRangeForLine` (the layout-dependent editing model, G3 O3: downward, keep), `AccessibilityScrollView` (its `LocalFrameView`/`ScrollView` uses: the scroll view is reached through `FrameViewHost` (G1) for geometry and through the host for scrolling), `AXObjectCache`'s seven (`Page` focus/settings reads → host), AT-SPI `scrollToMakeVisible` → host. `remoteSVGRootElement` and the two `SVGImage` seams: obtain the SVG document's root through the `Image` virtuals that G1 Z-C added for SVG images, not through `SVGImage::frameView`. Delete `AccessibilityReplacedText`'s use of runtime types if any remain (AXN2 stops calling it). Remove page-runtime includes from every AX file; the include report for `accessibility/**` must show no pagerun header except the loading/value headers Z-D has not moved yet (list them).

**Verify:** axtree own seams 0 in `g7-gate.sh --report-only` (with AXR1 merged or on the merged tree); full tier; AX F-tests; `margen_drive` accessibility dumps on `tests/samples/*.html` identical before/after.

**Do not touch:** `AccessibilityObject.*` (AXR1), pagerun files.

## AXN1 — pagerun → axtree notifications: page and loader

**Own:** `page/ChromeClient.cpp`, `page/FocusController.cpp`, `page/EventHandler.cpp`, `page/PageRuntimeServicesProvider.{h,cpp}`, `page/RemoteFrame.cpp`, `page/RemoteFrameView.cpp`, `page/InteractionRegion.cpp`, `page/Page.{h,cpp}` (AX lines only: progress, `onAccessibilityPaintStarted`, `axObjectCache()`), `loader/FrameLoader.cpp` (AX lines only).

**Implement:** S1 and S2. `createAXSink` asks `accessibilityLayer()` (registered by the composition root) and passes the `AccessibilityRuntimeHostImpl` of the page; it no longer includes `AXObjectCache.h`. Every `existingAXObjectCache()`/`axObjectCache()` use in these files becomes `document.axSink()` plus the P0A sink operation with the same arguments, at the same place, under the same null check. `Page::axObjectCache()`/`existingAXObjectCache()` become sink accessors (keep the names if callers outside G7 use them; list them). Remove every `accessibility/` include from these files except data headers that AXD moves (list them).

**Verify:** no pagerun → axtree seam from these sources; quick tier; F-tests that touch focus and loading; `accessibilityTree()` dumps identical.

**Do not touch:** `LocalFrameView.*` (LFV), editing (AXN2), `PageOverlayController.*` and memory release (OVL).

## AXN2 — pagerun → axtree notifications: the editing runtime

**Own:** `editing/AppendNodeCommand.cpp`, `TextCheckingHelper.cpp`, `FrameSelection.{h,cpp}`, `TextManipulationController.cpp`, `CompositeEditCommand.{h,cpp}`, `atspi/FrameSelectionAtspi.cpp`, `Editor.{h,cpp}`, `ReplaceSelectionCommand.cpp`, `EditCommand.{h,cpp}`, `TypingCommand.{h,cpp}`; `dom/AXTextChange.h` (after P0A creates it: the data fields beyond P0A's).

**Implement:** S4 and S5. `TypingCommand::*AndNotifyAccessibility`, `postTextStateChangeNotificationForDeletion`, `EditCommand::postTextStateChangeNotification`, `ReplaceSelectionCommand::performTrivialReplace/completeHTMLReplacement`, `Editor::replaceSelectionWithFragment`, `FrameSelection` notifications: capture the replaced text and selection as `AXTextReplacement` data with the editing model's `plainText` (the same text `AccessibilityObject::stringForVisiblePositionRange` returns for those ranges; prove equality in the PR with one AX test per edit type), then call P0A's `axSink()->postTextReplacement(...)`/`postTextStateChange(...)`. `AccessibilityUndoReplacedText` in `CompositeEditCommand.h` keeps its role (undo/redo notifications) but holds `AXTextReplacement` data, not AX objects. `gAccessibilityMode` reads become `AXNotificationSink::accessibilityEnabled()`. `TextManipulationController` uses `dom/ARIARoles.h`. Remove every `accessibility/` include from these files.

**Verify:** no pagerun → axtree seam from editing sources (`AccessibilityReplacedText` 10, `AccessibilityUndoReplacedText` 2, `AXObjectCache::gAccessibilityMode`, `stringForVisiblePositionRange`); full tier; editing F-tests; AX text notifications identical (AT-SPI event log through `margen_drive` on an editing script, before/after).

**Do not touch:** the editing model files (`dom/editing/**` after Z-D, `editing/VisiblePosition*`, `VisibleUnits*`, `TextIterator*`: G3 ED), AX files (AXR*).

## LFV — `LocalFrameView`: AX notifications and the paint driver

**Own:** `page/LocalFrameView.{h,cpp}`; new `paint/compose/DocumentPainter.{h,cpp}`; `Source/Margen/Engine.cpp` is **not** yours (EMB1 calls your function).

**Implement:** S2 for `LocalFrameView` (11 AX seams: `willRemoveScrollbar`, `scrollbarFrameRectChanged`, `scrollToAnchor`, `removeFromAXObjectCache` and the paint-path notifications) through P0A's sink operations. S11: move the render-tree half of `LocalFrameView::paintContents` (layer painting, paint-behaviour flags, the in-paint state the render tree reads, `willPaintContents`/`didPaintContents` pieces that touch the render tree) into `paintDocument(RenderView&, GraphicsContext&, const IntRect& dirty, OptionSet<PaintBehavior>, PaintState&)` in `DocumentPainter.cpp`; `LocalFrameView::paintContents` calls it at the same point. Frame-level duties (scrollbars, scroll corner, overlays, paint timing, frame flattening state) stay. No call-syntax change for callers outside `LocalFrameView`.

**Verify:** paint-driver own seams 0; LFV's AX seams gone; full tier pixel-identical (ratchet GREEN, 0 lost); `check-viewer.sh`.

**Do not touch:** renderer paint bodies (`rendering/**`, `paint/g5/**`: G5/G6), `PageOverlayController.*` (OVL).

## DS — docshot: capture from a `Document`

**Own:** `Source/Margen/snapshot/**`; new `Source/Margen/snapshot/SnapshotCaptureFrame.cpp` (transitional); `crates/docshot/**` (fill P0's stub).

**Implement:** S10. `Snapshot::capture(Document&, const SnapshotViewport&, unsigned sections)` with `SnapshotViewport { float width, height, dpr; double scrollX, scrollY; }`. The capture reads the document's render tree through `Document::renderView()` and everything else from the viewport struct; `SnapshotCapture.cpp` includes no `page/` or `accessibility/` header. The old `capture(LocalFrame&, …)` stays as a forwarder in `SnapshotCaptureFrame.cpp` (classified facade; EMB1 or X-M switches the caller and Z deletes it). Crate: `Cargo.toml` (deps declared as comments until the lower crates exist), `build.rs` using `margen-build`, a C ABI (`docshot_capture(document handle, viewport, sections) -> bytes`, `docshot_to_json`), Rust API (`Snapshot`, `SnapshotOptions`, `to_json`), tests that are `#[ignore]` until X-AX.

**Verify:** snapshot bytes identical for `tests/samples/*.html` with `--sections all` (FlatBuffers and JSON) before/after; F24–F28; `scripts/gen-snapshot-schema.sh --check` and `check-snapshot-doc.py`; docshot include violations 0 for `SnapshotCapture.cpp`.

**Do not touch:** `Engine.cpp`, the schema (`snapshot.fbs`, `SNAPSHOT-SCHEMA.md`).

## HB — hostbridge crate

**Own:** `crates/hostbridge/**` (fill P0's stub), `Source/Margen/include/margen/host.h` (after P0's split: comments and C-compatible annotations only).

**Implement:** D5. Pure Rust crate, no `build.rs` native code: `#[repr(C)]` mirrors of every `host.h` type, traits `ResourceProvider` and `HostClient` with the callback set of `HostClient`, conversions, a C header `crates/hostbridge/include/hostbridge.h` declaring the C ABI (function-pointer table + user data, mirroring `HostClient`), and layout tests (`size_of`/`align_of` against values printed by a tiny C++ test compiled with the `cc` dev-dependency from `host.h`). Document every callback's threading and reentrancy rule as today's `HostCallbackScope` comments state them.

**Verify:** `cargo test -p hostbridge`; `scripts/check-isolation.sh hostbridge 'WebCore::|WTF::|bmalloc'` OK with no deps; the six targets still build (the header is unchanged in content).

## EMB1 — pagerun embedding: lifecycle, load, layout, settings, strategies

**Own:** `Source/Margen/Engine.cpp`, `Source/Margen/EngineImpl.h`, `Source/Margen/MargenLoaderStrategy.{h,cpp}`, `MargenPlatformStrategies.{h,cpp}`, `WebKitDefaults.{h,cpp}`, `Internal.h`; new `page/embedding/PageEmbedding.{h,cpp}`.

**Implement:** S8/S9 for everything outside `MARGEN_INTERACTION`: `createWebCorePage`, `settleAndLayout`, `loadHTML`, `setViewport`, `setMediaFeatures`/`applyMediaFeatures`, `setOverlayScrollbarsHidden`, `setForceStandardsMode`, `layout`, `paint` (calls LFV's `LocalFrameView::paint` path; the `ImageBuffer` target is created by the facade through `ImageBuffer::create`, unchanged), `dumpLayout`, scrolling (`scrollTo`, `scrollPosition`, `scrollElementTo`, `elementScrollPosition`, `scrollToFragment`), `visitedLinksChanged`, `seekAnimations`, `elementById`, host-callback deferral (`flushHostCallbacks`). Bodies move unchanged into `PageEmbedding`. `Margen::Page::Impl` owns a `PageEmbedding` and keeps only `margen.h` type translation, docshot (`capture(document, viewport)` once DS merged; otherwise the frame forwarder) and the accessibility dump (calls axtree through `AXObjectCache::enableAccessibility` + dump: move that dump into `accessibility/AXTreeDump.{h,cpp}` (new, axtree) so the facade includes no AX internals). The strategies and WebKit defaults depend on `EmbeddingHost` and `host.h`, not on `Engine.cpp` internals. After EMB1, `Engine.cpp` includes no `WebCore/` header except `PageEmbedding.h`, `ImageBuffer.h`/`GraphicsContext.h` for the paint target, the docshot and axtree API headers.

**Verify:** quick and full tier, F01–F29, `check-viewer.sh`, `check-profiles.sh` (core builds without interaction); facade include count from `g7-includes.py` for `Engine.cpp` (record before/after).

**Do not touch:** `EngineInteraction.cpp`, `MargenClients.*`, `MargenEditing.*`, `MargenPasteboardStrategy.cpp` (EMB2), snapshot sources (DS).

## EMB2 — pagerun embedding: input, focus, editing, clipboard, pickers, clients

**Own:** `Source/Margen/EngineInteraction.cpp`, `Source/Margen/MargenClients.{h,cpp}`, `MargenEditing.{h,cpp}`, `MargenPasteboardStrategy.cpp`, `MargenClipboard.h`, `popups.h` (engine-side declarations only, if any); new `page/embedding/PageInteraction.{h,cpp}`.

**Implement:** S8/S9 for the interaction half: `mouseEvent`, `wheelEvent`, `keyEvent` (+ `keyInfoFor`, `toPlatformModifiers`), `insertText`, `setComposition`, `commitComposition`, `cancelComposition`, `setFocused`, `focusElement`, `focusedElementId`, `selectedText`, `selectAll`/`copy`/`cut`/`paste` (`runEditorCommand`), `completePicker`, `cancelPicker`, `showPicker`, `openPicker`/`closePicker`. Bodies move unchanged into `PageInteraction` (operating on a `PageEmbedding&`, declared in P0's/EMB1's header by forward declaration only). The clients (`MargenChromeClient`, `MargenFrameLoaderClient`, `MargenVisitedLinkStore`, editor client, pasteboard strategy, clipboard bridge) depend on `EmbeddingHost` and `host.h` only. `EngineInteraction.cpp` keeps only `margen.h` translation.

**Verify:** full tier, F01–F29 (the interaction features), `check-viewer.sh` (scripted sessions, pickers), `margen_drive` scripts of PH identical before/after, `check-profiles.sh`.

**Do not touch:** `Engine.cpp`, `EngineImpl.h` (EMB1; ask for a `P0b:` if `Page::Impl` needs a member), `view.cpp`/`popup_*.cpp` (pageview).

## SK — C ABI and Rust bindings for pagerun, axtree, stylecompose, paintcompose

**Own:** `crates/{pagerun,axtree,stylecompose,paintcompose}/**` (fill P0's stubs).

**Implement:** for each crate a `shim/` C ABI header and C++ implementation, Rust `extern "C"` declarations and a safe API, written against the engine headers that exist today and syntax-checked with the engine's flags (`scripts/syntax-check.sh`), but not linked until its X package. pagerun: `pagerun_page_create(host vtable, w, h, dpr)`, load, layout, paint into a caller-supplied `paintlist` context handle, document handle, the interaction operations under `interaction`. axtree: `axtree_enable`, `axtree_dump(document)`, role/name/value queries by node handle. stylecompose: `stylecompose_update_rendering(document)` through G3 D8's `DocumentUpdateDriver`. paintcompose: `paintcompose_paint_document(render view handle, context handle, rect, flags)`. Handles are opaque; every owned handle has a drop function; no WebKit type crosses into Rust. `build.rs` files use `margen-build`, with native vendoring left to the X packages (a `TODO(X-*)` in each, listed in the PR).

**Verify:** `cargo check` of each crate (no link), `scripts/syntax-check.sh` of every shim `.cpp` against the configured engine build.

## PH — parity harness

**Own:** new `scripts/g7-parity.sh`, `scripts/g7-parity-compare.py`, `tests/parity/drive/*.drive`, `tests/parity/README.md`.

**Implement:** design 6.2 items 3–4. `g7-parity.sh --integrated BUILD_A --pipeline BUILD_B [--tier quick|full] [--profile full|core]` runs every suite on both build directories (reftests through `run-reftests.sh` with `BUILD_DIR`, features through `run-features.sh` with `BUILD_DIR`, `margen_snapshot --sections all` over `tests/samples/*.html` and the quick reftest inputs, `margen_render` over `tests/samples/*.html`, `margen_drive` over `tests/parity/drive/*.drive`, `check-viewer.sh` with the two `margen-view` binaries) and `g7-parity-compare.py` compares: pass lists equal in both directions, ratchet GREEN against the golden, `results.tsv` equal, snapshot/render/drive outputs byte-identical. The drive corpus covers every `drive.cpp` command over the samples (load/dump/click/down/up/move/key/type/wheel/focus/showpicker/scrollto/sel/copy/cut/paste/selectall/comp/commit/cancelcomp/focused/media/pixel/setfocus/seek/fragment/pickers/complete/cancelpicker/clipboard). Prove the harness: integrated vs the same integrated build must be identical; integrated vs a deliberately broken copy (one test's binary output altered in a scratch directory) must fail with a precise diff.

**Verify:** both proofs above on the `g1-zb` build (read-only) or your own build; run time of the full tier recorded.

**Do not touch:** `run-reftests.*`, `run-features.sh`, `check-*.sh`, golden lists, tolerances.

## MF — `margen` facade crate and `margen-tools`

**Own:** `crates/margen/**`, `crates/margen-tools/**` (fill P0's stubs).

**Implement:** design 6.1/6.2 items 1–2. `margen`: Rust API mirroring `margen.h` (types from `hostbridge`), C ABI `include/margen_c.h` + `shim/margen_c.cpp` over the C++ API, features `interaction`, `gpu`, `tools`, and the transitional `integrated-link` feature whose `build.rs` compiles the facade sources (`Engine.cpp`, `EngineInteraction.cpp`, `MargenComposition.cpp`, the Margen clients/strategies until R7 moves them) and links the CMake archives of `$MARGEN_INTEGRATED_BUILD` (`libWebCore.a`, `libWTFGTK.a`, `libPAL.a`, `libbmalloc.a`, `libSkia.a`, `libxdgmime.a` and the system libraries the CMake link line uses; take them from `build.ninja`). `margen-tools`: compiles the unchanged tool sources with `-Dmain=margen_<tool>_main` and exposes `[[bin]]` targets `margen_reftest`, `margen_features`, `margen_snapshot`, `margen_drive`, `margen_render`, `margen_smoke`; a script `crates/margen-tools/install.sh BUILD_DIR` copies them to `BUILD_DIR/bin`. Rust tests: create an engine, load `tests/samples/hello.html`, paint, snapshot, accessibility tree; interaction tests under the feature.

**Verify:** `cargo test -p margen --features integrated-link,interaction,gpu`; `PH`'s harness with `--integrated build/g1 --pipeline build/pipeline` (tools from `margen-tools` in integrated-link mode) on the quick tier and features: identical.

## PV — `pageview` crate

**Own:** `crates/pageview/**` (fill P0's stub); `Source/Margen/view.cpp`, `view_support.{h,cpp}`, `popups.cpp`, `popup_color.cpp`, `popup_datetime.cpp`, `popup_file.cpp` (build-related edits only, if any).

**Implement:** `build.rs` compiles the view sources (SDL via `pkg-config`) against `margen`'s headers, `[[bin]] margen-view` with the same `-Dmain` technique; a small Rust module exposing the SDL host as a `hostbridge::HostClient` implementation for Rust users. `nm -u` of the pageview objects shows no `WebCore::`/`WTF::` reference (add the check as a test).

**Verify:** `scripts/check-viewer.sh` with `BIN` pointing at the pageview binary in integrated-link mode: all steps pass; screenshots identical to the CMake `margen-view`.

## OVL — pagerun → GPU/Skia

**Own:** `page/PageOverlayController.{h,cpp}`, `page/PageOverlay.{h,cpp}` (if touched), new `page/PageOverlayLayers.h`, new `paint/compose/PageOverlayCompositing.{h,cpp}`, `page/MemoryRelease.cpp`, `page/skia/MemoryReleaseSkia.cpp`, `page/scrolling/coordinated/ScrollerCoordinated.cpp`, `page/DebugPageOverlays.cpp`; `P0b:` additions to G6's `platform/graphics/PaintBackend.h` and `skia/SkiaPaintBackend.cpp` (after G6 P0 merges).

**Implement:** S7. `PageOverlayController` stops deriving from `GraphicsLayerClient` and holding `GraphicsLayer`s; it owns a `std::unique_ptr<PageOverlayLayers>` created by a factory the composition root installs (`installPageOverlayLayersFactory`), whose paintcompose implementation contains today's layer code unchanged (root layers, install/uninstall, traverse, the `GraphicsLayerClient` overrides). Without a factory (core, or a pagerun-only user) overlays paint through the controller's existing software path; check that Margen's current output uses the same path in the core profile. Memory release: `paintBackend().releaseMemory(critical, synchronous)` with the `MemoryReleaseSkia.cpp` body moved into `SkiaPaintBackend`. Coordinated scrolling: registration through the GPU module (G6 P8's bridge pattern) so pagerun does not name coordinated types. Remove `SkiaGPUTypes.h`/`texmap/**` includes from pagerun TUs where they are direct; report the transitive ones with their G6 owner.

**Verify:** pagerun own seams to the GPU set 0 (today 32); full tier; `check-profiles.sh`; `check-viewer.sh`.

## AXD — relocation of AX data headers (after G1 Z-D)

**Own:** `accessibility/AXObjectTypes.h`, `AXTextStateChangeIntent.h`, the data part of `AccessibilityRole.h` (split into `dom/AccessibilityRole.h` if the header contains code), plus any other pure-data AX header that AXN1/AXN2 listed as still included by pagerun; their `Headers.cmake` lines.

**Implement:** `git mv` to `dom/` with the same basename, one commit per group, fresh configure after each (re-bundling). No content edits unless a split is needed.

**Verify:** the include report changes only by entries the move made legal; quick tier.

## R7 — relocation of the embedding layer (after G1 Z-D)

**Own:** `Source/Margen/{MargenClients,MargenEditing,MargenLoaderStrategy,MargenPlatformStrategies,MargenPasteboardStrategy,WebKitDefaults}.*`, `MargenClipboard.h` (moves), `Source/Margen/CMakeLists.txt` and `Sources.txt` lines of the moved files, `docs/cut/G7-*-sources.txt` (path updates).

**Implement:** `git mv` the pagerun-classified Margen files into `page/embedding/` (rename `Margen*` → `Embedding*` only where the class names already change in EMB1/EMB2; otherwise keep basenames), compile them as WebCore sources, update `docs/layers.txt` additions for `page/embedding` and `paint/compose` (additions only, after Z-D's sync). Fresh configure.

**Verify:** link and include reports unchanged apart from paths; quick tier; viewer.

## AN — accelerated-animation factory

**Own:** new `paint/compose/AcceleratedAnimationFactory.{h,cpp}`; the caller patch for `animation/KeyframeEffect.cpp` is supplied to G3's animation package owner (G3 commits it).

**Implement:** S12. The two `GraphicsLayerAnimation` constructions reachable from `KeyframeEffect` move behind a registered factory (`installAcceleratedAnimationFactory`, composition root); without one, `KeyframeEffect` takes today's "cannot accelerate" branch.

**Verify:** the two seams gone; animation reftests and F-tests (`seekAnimations`) identical; full tier.

## X-SC — `stylecompose` crate extraction

**Own:** `crates/stylecompose/**`, `scripts/native/stylecompose.{flags,sources}`, `docs/cut/G7-stylecompose-sources.txt`.

**Implement:** vendor G4's final `compose/**` TUs (and G3 D8's update-driver implementation) with `extract-native.py`, using `cssstyle`, `rendertree`, `boxlayout`, `domtree` and their lower crates through `links` metadata (no duplicate copy of any of their TUs: run `g7-partition.py`). Link SK's shim; tests: build a document with `markdom`, run `stylecompose_update_rendering`, check a render-tree dump against the integrated one for `tests/samples/*.html`.

**Verify:** `check-isolation.sh stylecompose <design 5.3 regex> <deps>` OK; partition 0 duplicates for this crate.

## X-PC — `paintcompose` crate extraction

**Own:** `crates/paintcompose/**`, `scripts/native/paintcompose.{flags,sources}`, `docs/cut/G7-paintcompose-sources.txt`.

**Implement:** vendor `paint/compose/**`, G5's `paint/g5/**`, the painters/`PaintInfo` (per L1), and the compositing attachments under the `compositing` feature. Test: lay out a sample through the lower crates, paint into a `paintlist` recorder, replay into `pixpaint`, compare PNG with the integrated engine's.

**Verify:** isolation OK with and without `compositing` (GPU symbols only with it); partition clean.

## X-AX — `axtree` and `docshot` crate extraction

**Own:** `crates/axtree/**`, `crates/docshot/**`, their `scripts/native/*` files and manifests.

**Implement:** vendor `accessibility/**` (+ `AXTreeDump`) and `Source/Margen/snapshot/**`; tests: dump the AX tree and capture a snapshot of `tests/samples/*.html` built through the lower crates without `pagerun`; outputs equal the integrated engine's (accessibility dump with no runtime host gives the detached-document answers; the facade's dump with a host must equal today's).

**Verify:** isolation OK for both with the design 5.3 regexes; partition clean.

## X-PR — `pagerun` crate extraction

**Own:** `crates/pagerun/**`, `scripts/native/pagerun.{flags,sources}`, `docs/cut/G7-pagerun-sources.txt`.

**Implement:** vendor the pagerun manifest (page runtime, loader runtime, editing runtime, history, embedding) using every lower crate plus `stylecompose`, `paintcompose`, `resload` through `links` metadata. Tests: create a page through the C ABI with a test host, load, layout, paint into a recorder, run an interaction script; no axtree, docshot or pixpaint linked.

**Verify:** isolation OK (no AX set, no Skia outside textshape, no GPU); partition clean.

## X-M — composition: `margen` on crates

**Own:** `crates/margen/**`, `crates/margen-tools/**`, `crates/pageview/**` (build files), `Source/Margen/MargenComposition.cpp` (final order), `Source/Margen/snapshot/SnapshotCaptureFrame.cpp` (delete), `docs/cut/G7-unlinked.txt`.

**Implement:** switch `margen` from `integrated-link` to the crates and delete that feature; final installer order in `composeEngine()` and removal of duplicate registrations elsewhere (patches to their owners if outside G7); `g7-partition.py` 0/0; the examples `render-png`, `inspect-layout`, `interactive-view` in `crates/margen/examples/`; build `build/pipeline/bin/*` from `margen-tools` and `pageview`.

**Verify:** `g7-parity.sh --integrated build/g1 --pipeline build/pipeline --tier quick` identical; isolation of `margen` default (no GPU) and `--features gpu`.

## Z — strict gate and full parity

**Own:** `docs/CUT-PLAN.md` G7 result row, `docs/PHASE1-PROGRESS.md` G7 entry, `docs/cut/G7-design.md` results, `scripts/check-quick.sh` and `scripts/check-full.sh` G7 steps (lead serializes these edits).

**Implement:** merge current `rust-workspace`, fresh configure and build; `scripts/g7-gate.sh` (not report-only) exits 0: own and transitive seams 0, includes 0, partition 0/0, isolation OK for every G7 crate; `g7-parity.sh --tier full --profile full` and `--profile core`: identical pass lists, ratchet GREEN, byte-identical snapshot/render/drive, viewer GREEN, phase-1 D2/D3 criteria on pipeline binaries; two pipeline full runs identical (determinism). Delete every transitional path (D8). Record before/after numbers and isolation output. Wire `g7-gate.sh` into `check-quick.sh` and the full parity into `check-full.sh`.

**Verify:** all of the above; `check-phase1.sh` on both the integrated and pipeline builds.

## Cross-gate collision risks

| Files / area | Other owners | Rule |
|---|---|---|
| `Source/Margen/Engine.cpp`, `MargenClients.*`, `Source/Margen/CMakeLists.txt` | G4 ("G7 owns the Engine bootstrap"), G5 (`Margen/g5_plumbing.cpp`, integration registrar compiled into tool sources by a CMake line), G6 (backend install at process init), G3 O6 (registration) | G7 owns `Engine.cpp` (EMB1) and `EngineInteraction.cpp` (EMB2). Lower gates put installer calls in `MargenComposition.cpp` (one line each, additions only) and their own new Margen files in CMake (additions only). Lead decision L4 |
| `page/LocalFrameView.{h,cpp}` | G5 (render callers, layout context), G6 (paint), G3 D8 (document update driver may call view layout), G4 (viewport inputs for style) | LFV owns it (from its start); other gates send exact patches to LFV (or to the lead after LFV merges). G5's packages note "no page/ edits in parallel source packages" |
| `page/Page.{h,cpp}` | G3 O6 (`registerEngineDOMLayers()` call in `Page::Page`), G6 (memory/Skia purge noted as downward) | AXN1 owns the AX lines; G3's one-line addition merges cleanly (different region); OVL changes `MemoryRelease*` only |
| `page/PageRuntimeServicesProvider.cpp` | G3 P0 (registration line after Z-C) | AXN1 edits only `createAXSink`; G3's addition is elsewhere in the file |
| `editing/*.cpp` runtime (`Editor`, `FrameSelection`, `TypingCommand`, `CompositeEditCommand`, `ReplaceSelectionCommand`, `EditCommand`) | G3 ED (editing model split, O3: callers may need include changes for `rendering/editing`), G1 Z-D (moves the model files) | AXN2 owns these files; G3 ED sends include patches for them to AXN2 or applies them after AXN2 merges. Merge order: Z-D, then AXN2 rebases (renames only) |
| `accessibility/**` | G5 (`AccessibilityRegionContext` is a render class, Z-A), G3 (none; G3 forbids AX in dom) | AXR1/AXR2 own; P0A's additions to `AXObjectCache.{h,cpp}` merge first |
| `dom/AXNotificationSink.h` | G3 (dom callers), G5 (render callers via the sink) | additions only; P0A adds G7's operations in one block at the end; others add theirs in their own blocks |
| `platform/graphics/PaintBackend.h`, `skia/SkiaPaintBackend.cpp` | G6 P0 (owner) | OVL adds `releaseMemory` as a `P0b:` after G6 P0 merges |
| `paint/compose/**` (new) | G5/G6 (paint/g5 bodies, painters) | new files only; G7 owns `paint/compose/`, G5 owns `paint/g5/**` |
| `animation/KeyframeEffect.cpp` | G3 (animation files), G5 (caller removal) | AN supplies the patch; G3 commits it |
| `Source/Margen/snapshot/**` | G5 (render geometry API changes may change `InlineIterator`/`RenderLayer` call sites in `SnapshotCapture.cpp`) | DS owns; G5 sends exact patches (or applies them after DS merges) |
| `Cargo.toml` workspace, `Cargo.lock` | every gate's crate packages | G7 P0 adds all G7 members once; lockfile conflicts are regenerated by the lead at merge |
| `scripts/check-quick.sh`, `check-full.sh` | G1 Z-D, G2–G6 Z | G7 Z adds its steps last |
| `docs/layers.txt` | G1 Z-D (sync), G2 R, G4 R | R7 adds `page/embedding` and `paint/compose` after Z-D |
| `scripts/symbol-closure.py` | G2 P0, G3 P0, G6 P0 | G7 does not edit it (`g7-closure.py` imports it) |

## Lead decisions

L1–L9 in `G7-design.md` section 8. The packages above assume the recommended answers. If L2 is rejected (axtree above pagerun), AXR1/AXR2 disappear and AXN1/AXN2 remain. If L1 is rejected, X-PC becomes part of G6's paintlist work, which then cannot stay a leaf (G6 O1 would have to be reopened).

LEAD DECISIONS ON THE G7 DESIGN (2026-12-01; binding; no reply needed): all recommendations in g7-design.md §8 are approved.
- L1: create the paintcompose crate for the paint step above render.
- L2: pagerun and axtree are siblings. Update CUT-PLAN's layer order to match.
- L3: the embedding code becomes pagerun's.
- L4: one composition root, MargenComposition.cpp.
- L5: parity means exact equality with the integrated run on the same commit.
- L6: a temporary integrated-link mode in the margen crate.
- L7: the profile and feature mapping as proposed.
- L8: G7 owns the accelerated-animation factory.
- L9: shared-file ownership as proposed.
