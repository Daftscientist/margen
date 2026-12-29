# Plan: `rendertree`

> Written on 2026-12-16 from the state of the tree at that time; line numbers refer to that tree. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence. In particular: there is no `margen` facade, `hostbridge`, `pageview` or `margen-tools` crate (where this plan gives them files or work, that goes to the crate that uses it, and each crate defines its own small host interface); `platsupport` content goes into `margen-wtf`; and the branch `rust-workspace` is now `main`. Effort estimates are rough working hours.

## Purpose

The G5 lower stage owns renderer identity and lifetime, parent/child topology, the DOM node to renderer association (the domtree RendererHandle/DOMRenderLayer seams), renderer kinds, applied computed style and style difference, invalidation flags, published geometry, and tree/hit-test queries over published geometry. It also owns the typed stage-service contracts (rendering/stage/**) through which boxlayout, paint and compose attach. Creating, editing, traversing and destroying a tree must work with no layout engine, no painter and no Page.

## Depends on

- margen-wtf
- cssparse
- domtree
- svgdom
- cssstyle (G4 P12, not yet created)
- gfxtypes (G6 Z3, not yet created)
- textshape (G6 Z4, not yet created)
- imgcodec (G6 Z4, not yet created)
- resload (G2, not yet a crate; CachedImage/CachedImageClient)

## Where its code comes from

- webkit/Source/WebCore/rendering/stage/{RenderStageServices.{h,cpp},LayoutAttachment.h,Render{Layout,Paint,Compositing,Invalidation}Client.h,RenderControlMetrics.h,RenderTreeNativeAPI.h} (P0, classified 'rendertree' in docs/cut/g5/p0-stages.tsv)
- webkit/Source/WebCore/rendering/stage/{a1,a2,b1,b2,v}/*.h and future rendering/stage/<pkg>/** family headers
- webkit/Source/WebCore/rendering/*.cpp|h: the tree/state halves of Render* classes (RenderObject, RenderElement, RenderLayerModelObject, RenderBox, RenderBoxModelObject, BorderEdge/BorderShape geometry, RenderView, FrameView, LocalFrameViewBase, LocalFrameViewLayoutContext, LayoutRepainter, ScrollAnchoringController, ScrollbarUpdateScope, SubtreeScrollbarChangesState: already 'rendertree' in a1/a2/b1/b2/v-stages.tsv)
- webkit/Source/WebCore/rendering/{RenderBlock*,RenderInline,RenderText*,RenderLayer*,RenderTable*,RenderFlexibleBox,RenderGrid,RenderImage,RenderReplaced,RenderListItem,RenderTheme(metrics only),...}: tree/geometry halves once B3/B4/I1/I2/F/G/T/M/C1/C2/E/H/Q/D split them (currently 'mixed')
- webkit/Source/WebCore/rendering/svg/** and rendering/svg/legacy/**: renderer classes only (S1A/S1B/S1C/S2A/S2B split them)
- webkit/Source/WebCore/rendering/updating/RenderTreeBuilder*.{h,cpp}, RenderTreePosition*, ElementRendererFactory*.cpp (G5 U; NOT RenderTreeUpdater*, which is stylecompose)
- webkit/Source/WebCore/rendering/RenderDOMServices.{h,cpp}, NodeRendererInlines.h (implements domtree's DOMRenderLayer/RendererHandle)
- Full candidate list: docs/cut/G5-native-rendertree.sources (519 paths, 212 .cpp, about 104k lines of .cpp today; final list is set by G5 R)

## Status before this plan

G5 (docs/cut/G5-design.md, G5-packages.md) covers this crate. N1 is the package that creates crates/rendertree. Merged: P0 (contracts, C ABI v1 in rendering/stage/RenderTreeNativeAPI.h, gate tooling scripts/g5-gate.sh, g5-native-includes.py, g5-audit-isolation.py, candidate manifests, PR #22); A1 RenderObject (#49); V FrameView/RenderView (#57, merge 5425cab8); A2 RenderElement/RenderLayerModelObject (#53); B1 RenderBox (#60); B2 RenderBoxModelObject/BorderShape (#65, HEAD d03ba494). Their files are classified 'rendertree' in docs/cut/g5/{a1,a2,b1,b2,v}-stages.tsv: 64 rendertree rows, with moved bodies in layout/algorithms/g5/<pkg>/ and paint/g5/<pkg>/ (docs/cut/g5/owned/*.txt). Not started: 23 source packages (B3, B4, I1, I2, F, G, T, M, C1, C2, E, S1A, S1B, S1C, S2A, S2B, L1, L2, L3, H, Q, D, U), then R (final manifests), N1 (this crate), N2 and Z. p0-stages.tsv started with 514 'mixed' files, and most of them are still mixed. The crate does not exist: crates/rendertree is absent and Cargo.toml workspace members do not list it. Per the lead decisions in G5-design section 7, N1 depends on G6 Z (gfxtypes/textshape/imgcodec), and of G6 only P0 (#25) has merged. G4 P1-P11 have merged, but P12 (crates/cssstyle) has not, so no computed-style crate exists. The strict G5 gate is RED by design until Z.

**Status, 2026-12-18 (package g5-b3).** B3 split RenderBlock like B1 and B2: rendering/RenderBlock.cpp keeps the tree, stored geometry, hit testing and selection-gap geometry, and its layout and paint members are forwarders to the typed families in rendering/stage/b3/RenderBlockStageClients.h; the bodies are in layout/algorithms/g5/b3/RenderBlockLayout.cpp and paint/g5/b3/RenderBlockPaint.cpp, moved unchanged. FloatingObjects keeps the float records and set (rendertree) and its offset queries moved to layout/algorithms/g5/b3/FloatingObjectsLayout.cpp; PositionedLayoutConstraints is classified boxlayout as a whole file (docs/cut/g5/b3-stages.tsv). The tree half no longer references either half at link time (docs/cut/g5/b3-results.md). The G5 gate tools run again (clang and Rust toolchain lookup, the crates' native directories, `--configured` per-TU scan on Depot); the link gate still needs a full engine build. Next: B4 (RenderBlockFlow).

**Status, 2026-12-18 (package g5-b4).** B4 split RenderBlockFlow the same way: rendering/RenderBlockFlow.cpp keeps the tree, the float list, stored margins, widow and column state, dirtiness, line queries, baselines, hit testing, positions and selection-gap geometry, and its layout and paint members are forwarders to the typed families in rendering/stage/b4/RenderBlockFlowStageClients.h (20 layout and 7 paint operations); the bodies are in layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp and paint/g5/b4/RenderBlockFlowPaint.cpp, moved unchanged. B4's helpers BaselineAlignment, BlockStepSizing and RenderLayoutState are classified boxlayout as whole files (docs/cut/g5/b4-stages.tsv). The tree half references neither half at link time, nor B3's float queries (docs/cut/g5/b4-results.md). It still owns its inline layout object, so it includes the inline layout headers (STUBS.md "G5 B4"). Next: the other source packages; RenderView now inherits a split RenderBlockFlow.

**Status, 2026-12-18 (package g5-h).** H split RenderLayer the same way, with a third half: rendering/RenderLayer.cpp keeps the layer tree, z-order lists, stacking contexts, dirty bits, transforms, clip rects, bounding boxes, repaint rects, hit testing, reflections and the filter and scrollable-area objects, and its layout, paint and compositing members are forwarders to the typed families in rendering/stage/h/RenderLayerStageClients.h (4 layout, 6 paint and 13 compositing operations); the bodies are in layout/algorithms/g5/h/RenderLayerLayout.cpp and paint/g5/h/ (RenderLayerPaint.cpp, RenderLayerSVGAdditionsPaint.cpp, RenderLayerCompositing.cpp), moved unchanged. Compositing is its own stage with no crate owner yet (DECISIONS.md, "compositing is a stage of its own, below no crate yet"); LayerOverlapMap is classified with it. The tree half references none of the halves at link time (docs/cut/g5/h-results.md), but still owns the layer's backing and filter objects and notifies the compositor directly (STUBS.md "G5 H").

**Status, 2026-12-18 (package g5-i1).** RenderText, RenderInline, RenderCombineText and the line lists keep text, style, links and published geometry. The original entry points forward to the shared inline renderer families in `rendering/stage/i1/` for measurement, line construction and painting. Text can be attached and edited in a tree that has never had a layout service: RenderText then keeps one bit for the glyph measurement its first style owes, RenderCombineText keeps its font-update bit, and neither measures. With a layout service present from the start nothing is owed and both ask at once, as before. Text of a tree without layout does not join a block's existing lines; the block rebuilds them. RenderText.cpp no longer names the line layout: finding the block and updating or invalidating its lines after a text change are layout client operations. Inline geometry checks use the stored box pointer directly. The tree still reads the line models for hit testing and selection. See [I1 results](../cut/g5/i1-results.md) and [G5 I1](../STUBS.md#g5-i1-2026-12-18).

**Status, 2026-12-19 (package g5-g).** G split RenderGrid the same way: rendering/RenderGrid.cpp keeps the box tree, style changes and what they dirty, the subgrid and masonry relations, the stored placement (which item is in which cell, the spans of the items, the number of tracks), the published track list, the allowed overflow and hit testing, and its eight virtual layout and paint members are forwarders to the typed families in rendering/stage/g/RenderGridStageClients.h (7 layout operations and 1 paint operation); the bodies are in layout/algorithms/g5/g/RenderGridLayout.cpp and paint/g5/g/RenderGridPaint.cpp, moved unchanged. Grid (the stored placement), AncestorSubgridIterator and the six direction relations left in GridLayoutFunctions.cpp are rendertree; GridTrackSizingAlgorithm, GridMasonryLayout, GridBaselineAlignment, RenderGridLayoutState and the rest of GridLayoutFunctions are boxlayout (docs/cut/g5/g-stages.tsv). A grid in a context that never had a layout service has no baseline. The tree half references neither half at link time (docs/cut/g5/g-results.md), but still holds the track sizing algorithm and the masonry layout by value, so it links the algorithm's constructor and destructor and RenderGrid.h includes their headers (STUBS.md "G5 G").

**Status, 2026-12-21 (package g5-c).** C1 and C2 split the native controls, lists, scrollbar parts and text controls (RenderFileUploadControl, RenderListBox, RenderListItem, RenderListMarker, RenderMenuList, RenderMeter, RenderProgress, RenderScrollbarPart, RenderSlider, RenderButton, RenderTextControl and its multi-line and single-line kinds, RenderSearchField) the same way: the files in rendering/ keep the tree, the stored state, style changes, hit testing and scrolling queries, and their layout and paint members are forwarders to the typed families in rendering/stage/c/ (19 and 5 operations for the native controls, 14 for the text controls); the bodies are in layout/algorithms/g5/c/ and paint/g5/c/, moved unchanged. RenderScrollbar is unchanged: it reaches layout and paint through its parts. The tree half references neither half at link time (docs/cut/g5/c-results.md). The text controls' and menu list's option widths are still measured in the tree half, and the gate tool does not yet know the combined package `c` (STUBS.md "G5 C1+C2").

**Status, 2026-12-21 (package g5-f).** F split RenderFlexibleBox and RenderDeprecatedFlexibleBox the same way: rendering/RenderFlexibleBox.cpp keeps the box tree, style change, hit testing over the stored flex item list, the allowed overflow and the sizes cached per flex item, and its layout and paint members are forwarders to the typed families in rendering/stage/f/RenderFlexibleBoxStageClients.h (17 layout operations and 1 paint operation); rendering/RenderDeprecatedFlexibleBox.cpp keeps construction, the style change and the renderer name, with 4 layout operations. The bodies are in layout/algorithms/g5/f/ and paint/g5/f/RenderFlexibleBoxPaint.cpp, moved unchanged; OrderIterator is rendertree as a whole file (docs/cut/g5/f-stages.tsv). The flex container no longer holds its layout integration object, so creating one needs no layout code, and its header no longer includes the flex formatting context (DECISIONS.md 2026-12-21). A flex container in a context that never had a layout service has no baseline. Neither tree half references a layout or paint half at link time (docs/cut/g5/f-results.md). RenderFlexibleBox.h still includes BaselineAlignment.h for three flex layout files of other packages, and still stores what flex layout produces (STUBS.md "G5 F").

**Status, 2026-12-21 (package g5-t).** T split the table renderers the same way: rendering/RenderTable.cpp, RenderTableSection.cpp, RenderTableRow.cpp and RenderTableCell.cpp keep the sections, columns and captions of a table, the cell grid of a section, spans and indexes, collapsed border values and their per-section cache, padding, baselines, repaint rects and hit testing, and their 25 virtual layout and paint members are forwarders to the typed families in rendering/stage/t/RenderTableStageClients.h (15 layout operations, 11 paint operations; one family serves the four renderers); the bodies are in layout/algorithms/g5/t/ and paint/g5/t/, moved unchanged. RenderTableCol and RenderTableCaption are rendertree as whole files; TableLayout, AutoTableLayout and FixedTableLayout are boxlayout (docs/cut/g5/t-stages.tsv). The table no longer builds its sizing strategy: a table without a layout service has none and is still a complete tree node. The tree half references none of the other halves at link time (docs/cut/g5/t-results.md); it still owns the strategy through `std::unique_ptr<TableLayout>`, so RenderTable.cpp includes TableLayout.h (STUBS.md "G5 T").

## Dependencies to cut

### No computed-style crate

**Evidence.** rendering/RenderElement.h:29 #include <WebCore/StyleComputedStyle.h>; RenderView.cpp:72 RenderView(Document&, Style::ComputedStyle&&). Every renderer constructor takes a ComputedStyle whose implementation lives in style/ (docs/cut/G4-cssstyle-sources.txt), and crates/cssstyle does not exist (G4 P12 is unmerged).

**Cut.** rendertree takes a Cargo dependency on cssstyle (links metadata, no vendored style/ TUs). Until P12 lands, only the stage-contract slice can be built. Move style/values/motion/TransformOperationData.h out of G5-native-rendertree.sources, because it is also listed in G4-cssstyle-sources.txt.

### RenderView needs a frame view from the document

**Evidence.** RenderView.cpp:74 m_frameView(*document.frameView()); dom/Document.h:1025 frameView() returns m_frameBinding->frameView(); DocumentHost.h:107 virtual LocalFrameViewBase* frameView() const = 0; LocalFrameViewBase.h:381 has a protected constructor

**Cut.** The crate shim provides a native DocumentHost and a NativeFrameView that subclasses LocalFrameViewBase, bound with Document::bindToHost (dom/Document.h:1989). It must not create a LocalFrame or Page. It carries viewport size and zoom only, and boxlayout/paint attach through installLayout/installPaint.

### Scroll infrastructure has no owner in any crate manifest

**Evidence.** rendering/FrameView.h:39 class FrameView : public ScrollView. ScrollView, ScrollableArea, Scrollbar, ScrollbarTheme and ScrollAnimator (platform/) appear in no docs/cut/*-sources.txt except G7-axtree. platform/ScrollbarTheme.h:28 includes GraphicsContext.h; RenderLayerScrollableArea.cpp:84-85 includes ScrollAnimator.h and ScrollbarTheme.h. B2 results record the transitive chain LocalFrameViewBase -> FrameView -> ScrollableArea -> ScrollbarTheme -> GraphicsContext.

**Cut.** The lead assigns ownership. Scroll geometry and state (ScrollableArea, ScrollView geometry, ScrollTypes, snap offsets) go low, into rendertree or a scroll-geometry leaf. ScrollbarTheme drawing and ScrollAnimator timing move behind RenderControlMetrics plus a paint/pagerun adapter (V/Q with G6). No GraphicsContext header may stay in the rendertree closure.

### svgdom calls into renderer code (cycle)

**Evidence.** crates/svgdom/native/Source/WebCore/svg/SVGSVGElement.cpp:243-244 call RenderSVGModelObject::checkIntersection and LegacyRenderSVGModelObject::checkIntersection; :636 and :712 call LegacyRenderSVGResource::markForLayoutAndParentResourceInvalidation. These are defined in rendering/svg/RenderSVGModelObject.cpp:292 and legacy/LegacyRenderSVGModelObject.cpp:220. svgdom's MANIFEST.tsv vendors 102 rendering/ headers.

**Cut.** Route these calls through DOMSVGRenderLayer, which is already used at SVGSVGElement.cpp:164 for svgRootUpdate, and add checkIntersection/checkEnclosure/invalidateResources operations implemented in rendertree (owner G3 Z2/SV2). Then re-vendor svgdom so that it vendors no rendering/ header.

### Page Settings read throughout rendering

**Evidence.** 59 rendering files contain #include "Settings.h" (generated page Settings), for example RenderObject.cpp:71 and RenderView.cpp. settings() is used in 62 rendering/layout files; ElementRendererFactory+SVG.cpp alone has 23 uses. domtree's current link failure is WebCore::Settings::create(Page*).

**Cut.** Reuse whatever page-free settings-value object the domtree fix produces. Renderers read flags only through document().settings() values, never through Page. rendertree must not vendor generated Settings again (skip-vendored domtree).

### Layer to compositor backing

**Evidence.** RenderLayer.cpp:71 includes GraphicsLayer.h, :99 RenderLayerBacking.h, :100 RenderLayerCompositor.h, :144 StyleResolver.h; RenderLayer.h:897 isComposited() reads m_backing

**Cut.** G5 H: m_backing becomes the opaque RenderCompositingAttachment that rendering/stage/RenderCompositingClient.h already declares, and callers use RenderCompositingClient facts. The StyleResolver call moves to the compose adapter (H with G4).

### Theme drawing in the RenderTheme header

**Evidence.** rendering/RenderTheme.h:26 includes GraphicsContext.h and :27 includes PaintInfo.h

**Cut.** C1 together with G4 P7 (already merged, renderer-free StyleTheme) and G6: rendertree sees only RenderControlMetrics (rendering/stage/RenderControlMetrics.h). Drawing moves to paint/g5/c1.

### Line layout and the page editor inside text/block renderers

**Evidence.** RenderText.cpp:44 and RenderBlockFlow.cpp:43 include LayoutIntegrationLineLayout.h; RenderText.cpp:80 includes EditorClient.h; RenderText.cpp:34 includes FontCascadeFonts.h. G5-couplings.tsv records 42 S3 edges owned by i1, 42 by b4 and 24 by l3.

**Cut.** I1/I2/B4/L3 move the algorithms into boxlayout behind typed families. EditorClient use goes through the existing DocumentEditing contract. Text metrics come from the textshape crate, and the display-list cache is split out by the G6 font bridge (S7).

### RenderView inherits block-flow

**Evidence.** rendering/RenderView.h:49 class RenderView final : public RenderBlockFlow

**Cut.** The tree core cannot be vendored until B3/B4 leave only lower state and forwarding members in RenderBlock/RenderBlockFlow. Schedule B3/B4/H/I1/L3 first among the remaining packages.

### Duplicate native owners across manifests

**Evidence.** dom/HitTestRequest.h, dom/HitTestSource.h, dom/RenderPtr.h and dom/ScrollRectToVisibleOptions.h appear in both G5-native-rendertree.sources and G3-domtree-sources.txt. cssparse compiles gfxtypes TUs (crates/cssparse/native/sources.txt: platform/graphics/FloatPoint.cpp, transforms/AffineTransform.cpp), which G6 Z3 will also own.

**Cut.** R removes the dom/ rows, which come from the domtree root via skip-vendored. G2/G6 switch cssparse to depend on gfxtypes before rendertree links both. Verify that no symbol is defined in two archives.

### Image resources

**Evidence.** rendering/RenderObject.h:28 includes CachedImageClient.h (loader/cache). Image renderers use CachedImage. G5-couplings S8 has 13 edges owned by G6. No resload crate exists.

**Cut.** G2 resload crate plus the G6 imgcodec metadata bridge. rendertree reads intrinsic size and metadata only (lead decision: imgcodec header parsing, never the raster backend).

## Ready to start

Yes.

### Waits for

- Only the full renderer crate waits; the v0 stage-contract slice can start today
- G5 source packages B3, B4, I1, I2, F, G, T, M, C1, C2, E, S1A, S1B, S1C, S2A, S2B, L1, L2, L3, H, Q, D, U (B3/B4/H/I1/L3/U first: RenderView inherits RenderBlockFlow, and RenderLayerModelObject creates RenderLayer)
- G5 R (final rendertree/boxlayout manifests, no mixed TUs)
- G4 P12: crates/cssstyle
- G6 Z1, Z3 (gfxtypes) and Z4 (textshape, imgcodec); lead decision says N1 depends on G6 Z
- G2 resload crate (CachedImage/CachedImageClient) and the G6 imgcodec metadata bridge
- domtree and svgdom test-link fixes (Settings::create(Page*), blob/FormData symbols), in progress by another team
- G3 Z2/SV2: remove svgdom's direct calls into rendering/svg (SVGSVGElement.cpp:243-244, 636, 712)
- Lead assignment of platform/ScrollView, ScrollableArea, Scrollbar*, ScrollbarTheme* and ScrollAnimator* ownership

## First task

Goal: create crates/rendertree v0, a real, independently buildable and testable crate containing the rendertree-stage contract slice that is already fully split and classified 'rendertree' in docs/cut/g5/p0-stages.tsv. The slice is webkit/Source/WebCore/rendering/stage/RenderStageServices.cpp plus its headers RenderStageServices.h, LayoutAttachment.h, RenderLayoutClient.h, RenderPaintClient.h, RenderCompositingClient.h, RenderInvalidationClient.h, RenderControlMetrics.h and RenderTreeNativeAPI.h. These include only WTF and platform/LayoutUnit.h; Document and RenderObject are used only as forward-declared address keys. This is the base every later rendertree slice links against, and it proves the crate pipeline without the build container.

Steps:
1. crates/rendertree/Cargo.toml: name "rendertree", links "margen_rendertree", workspace package fields, description "Render tree stage contracts and (later) renderer tree, no layout/paint/page". dependencies: margen-wtf and cssparse (path). cssparse already vendors Source/WebCore/config.h, platform/LayoutUnit.h, PlatformExportMacros.h and pal/ExportMacros.h. build-dependencies: margen-build and cc. Ask the lead to add "crates/rendertree" to the workspace members in Cargo.toml (shared file).
2. Vendor without the whole-engine build dir. Write scripts/native/rendertree.flags by copying the -D macros of scripts/native/cssparse.flags but with no @REPO@/build/... include. Use -I @REPO@/scripts/native/config, -I @REPO@/webkit/Source/WebCore, -I @REPO@/webkit/Source/WebCore/platform, -I @REPO@/webkit/Source/WebCore/rendering/stage, -I @REPO@/webkit/Source/WebCore/PAL and -I @REPO@/webkit/Source/WTF. Write scripts/native/rendertree.sources containing the single line Source/WebCore/rendering/stage/RenderStageServices.cpp. Run python3 scripts/extract-native.py --repo . --build <an empty scratch dir> --flags <expanded flags> --dest crates/rendertree --skip-vendored crates/internal/margen-wtf --skip-vendored crates/cssparse --exclude '(/Source/(WTF|bmalloc)/|cmakeconfig)' --extra Source/WebCore/rendering/stage/RenderTreeNativeAPI.h @scripts/native/rendertree.sources. It must report no PROBLEM lines (a missing generated header would show as 'missing'). Check that MANIFEST.tsv lists only rendering/stage/* files. Add a rendertree case to scripts/vendor-crates.sh that does the same (lead-owned shared file; submit the exact lines).
3. build.rs, modelled on crates/domtree/build.rs: margen_build::Native::new().root(native).dep("margen_cssparse").dep("margen_wtf").configure(&mut build); define BUILDING_WebCore; compile the sources from native/sources.txt plus shim/rendertree_ffi.cpp; emit cargo:root.
4. shim/rendertree_ffi.cpp: an extern "C" API over RenderStageServices. It provides create/release; install_layout, install_paint, install_compositing, install_invalidation and install_control_metrics with C-callback-backed probe clients; detach_service, require, was_detached; family install and lookup for a test probe family (optionally capability-gated); begin/end execution; attach_layout with a probe LayoutAttachment that counts willDetach calls; detach_layout, detach_renderer and shutdown; and register/clear of the integrated installer. Renderer and document identities are opaque tokens: the shim keeps alignas storage per token and passes it as RenderObject&/Document&. This is valid because RenderStageServices.cpp only stores their addresses (RenderStageServices.cpp:20-31, 81-82); state that invariant in a comment.
5. src/lib.rs: a safe Rust API with a StageServices handle (Drop calls release), a #[repr(u8)] Status enum that mirrors RenderStageStatus exactly, and a StageKind enum. Add `extern crate margen_wtf; extern crate cssparse;` so their archives link.
6. tests/stage.rs: port the bare, document-free assertions of webkit/Source/Margen/g5_plumbing.cpp main() (lines ~826-900): Missing* statuses; Busy on reinstall after use; late slot fill; capability revocation on detach; Busy detach while executing; nested-execution Busy; attachment willDetach exactly once with the weak pointer cleared; shutdown idempotent; scope and binding lookup removal; a lifecycle family notified when its base kind was never installed. Do not weaken or drop any of those checks; each becomes its own #[test].
7. Run scripts/check-isolation.sh rendertree with forbidden regex 'Layout::|LayoutIntegration::|GraphicsContext|ImageBuffer|GraphicsLayer|RenderLayerBacking|RenderLayerCompositor|WebCore::(Page|LocalFrame)\b|Sk[A-Z]' and deps margen-wtf cssparse, using a private target dir. Record the output and the archive and test-binary sizes in docs/cut/g5/n1-results.md (section 'v0 stage slice').
Done when: `margen-build rendertree` passes, meaning cargo build -p rendertree and cargo test -p rendertree run green with at least 10 tests that call the real native RenderStageServices code; `margen-build margen-wtf cssparse` still pass; isolation prints ISOLATION OK; no file under webkit/ is modified; no existing test, golden list or check script is weakened. Work on branch g5-n1-v0 and open a PR to main following [CONTRIBUTING.md](../../CONTRIBUTING.md#branches-and-pull-requests), listing the shared-file lines (Cargo.toml member, vendor-crates.sh case) as P0b requests.

## Tests to add

- v0 stage contracts: a bare RenderStageServices reports MissingLayout, MissingPaint, MissingCompositing, MissingInvalidation and MissingControlMetrics from require()
- v0: installFamily on an already-used family returns Busy; a cached handle for a family installed later becomes usable (late-capability slot fill)
- v0: a capability-gated family handle is revoked on detachService and a used service cannot be replaced after detach (Busy); an unused service can be detached and reinstalled
- v0: detachService during a RenderStageExecutionScope returns Busy; a nested execution scope returns Busy; isExecuting() is false after the scope ends
- v0: LayoutAttachment.willDetach is called exactly once and its WeakPtr clears on detachLayout, detachRenderer and shutdown; shutdown is idempotent
- v0: RenderTreeStageScope/RenderStageRendererBinding add and remove document/renderer lookups, and renderStageServices() is null after scope exit; rebinding the same identity works
- v0: with no registered installer, attachIntegratedRenderStageServices is a no-op (nm audit: no G5IntegratedStageRegistration or paint/g5 symbol in the test binary)
- isolation: scripts/check-isolation.sh rendertree with forbidden 'Layout::|LayoutIntegration::|InlineDisplay::|GraphicsContext|ImageBuffer|NativeImage|GraphicsLayer|RenderLayerBacking|RenderLayerCompositor|WebCore::(Page|LocalFrame|LocalFrameView)\b|Style::Resolver|RenderTreeUpdater|Sk[A-Z]' and deps margen-wtf cssparse (later domtree, svgdom, cssstyle, gfxtypes, textshape, imgcodec)
- v1 tree: build a domtree Document, bind a native frame view host, create a RenderView from a cssstyle root style, and append block, inline, text, replaced, list-item, flex, grid, table, form-control and SVG root/shape renderers; ElementRendererKind maps to the expected renderer class
- v1: renderer topology (parent, first_child, next_sibling) matches the DOM after insert_before, remove and reparent; Node::renderer() round-trips through RendererHandle
- v1: RenderTreeBuilder normalisation creates an anonymous block wrapper for mixed inline and block children, and a table without explicit parts gets anonymous section/row/cell
- v1: update_style returns the right StyleDifference and sets needs-layout or needs-repaint flags; read_geometry returns NEEDS_LAYOUT and margen_render_tree_layout returns MISSING_LAYOUT without boxlayout
- v1: teardown destroys every renderer (live counter back to 0), renderer IDs are never reused within a tree, there are no use-after-free errors under ASan, and two documents in one process do not share service state
- v1: both SVG engines (legacy and layer-based, chosen by the settings flag) construct and destroy without boxlayout or paint

## Files outside the crate that change

- Cargo.toml (add "crates/rendertree" to workspace members; lead-owned)
- scripts/vendor-crates.sh (add a rendertree case with --skip-vendored crates/internal/margen-wtf crates/cssparse, later domtree svgdom cssstyle gfxtypes textshape imgcodec)
- scripts/native/rendertree.flags and scripts/native/rendertree.sources (new; N1-owned per G5-packages.md)
- docs/cut/G5-native-rendertree.sources (R: drop dom/HitTestRequest.h, dom/HitTestSource.h, dom/RenderPtr.h, dom/ScrollRectToVisibleOptions.h and style/values/motion/TransformOperationData.h, which other crates own)
- docs/cut/g5/n1-results.md and docs/cut/g5/n1-wiring.txt (new)
- webkit/Source/WebCore/svg/SVGSVGElement.cpp and dom/DOMRenderLayer.h (DOMSVGRenderLayer operations for checkIntersection/checkEnclosure/resource invalidation: G3 owner request, then svgdom re-vendor)
- webkit/Source/WebCore/rendering/FrameView.h, LocalFrameViewBase.{h,cpp} and platform/{ScrollView,ScrollableArea,Scrollbar,ScrollbarTheme,ScrollAnimator}.{h,cpp} (scroll geometry vs drawing split: V/Q plus G6 after the lead assigns platform ownership)
- webkit/Source/WebCore/rendering/RenderLayer.{h,cpp} (H), RenderTheme.h (C1/G6), RenderText.cpp (I1), RenderBlockFlow.cpp (B4): changes made by their G5 source packages, not by the crate agent
- crates/cssparse/native (G2/G6: stop compiling the gfxtypes TUs once the gfxtypes crate exists, to avoid duplicate definitions)

## Risks

- Overlap with boxlayout: the same Render* classes are split by method, not by file, and today 'mixed' TUs could end up vendored into both crates and give duplicate definitions. Only R's final per-TU stage map may drive vendoring, and the N1/N2 isolation audit must check for duplicate symbols.
- Overlap with paintcompose: the paint/g5/** adapters and PaintInfo belong to paintcompose (docs/cut/G7-paintcompose-sources.txt lists paint/g5/* and rendering/PaintInfo.h). rendertree may only forward-declare PaintInfo, and the integration registrar paint/g5/p0/G5IntegratedStageRegistration.cpp must never be vendored into rendertree.
- Overlap with stylecompose: RenderTreeUpdater* is G4 P11/stylecompose while RenderTreeBuilder*, RenderTreePosition* and ElementRendererFactory* are G5 U/rendertree. Generated content (RenderTreeUpdaterGeneratedContent) sits on the stylecompose side, so rendertree tests cannot rely on ::before/::after without stylecompose.
- Overlap with svgdom: svgdom vendors 102 rendering/ headers and references renderer statics, so rendertree -> svgdom becomes a cycle unless G3 cuts those calls first.
- Overlap with docshot and axtree: RenderTreeAsText is owned by G5 D while docshot also dumps the tree. Decide one owner so the dump code is not vendored twice.
- Manifest overlaps exist today: dom/HitTestRequest.h, dom/HitTestSource.h, dom/RenderPtr.h and dom/ScrollRectToVisibleOptions.h are in both the rendertree and domtree manifests; style/values/motion/TransformOperationData.h is in both rendertree and cssstyle.
- cssparse compiles the gfxtypes TUs FloatPoint.cpp and AffineTransform.cpp. Once a gfxtypes crate exists, linking cssparse and gfxtypes into rendertree will produce duplicate definitions unless cssparse is re-vendored.
- Re-vendoring the full crate with extract-native.py needs the configured whole-engine build dir, which exists only on the old build container. The v0 trick (an empty --build dir with all includes resolving into webkit/ and lower crates' skip-vendored files) only works while every generated header is already vendored by a lower crate. cssstyle-generated style headers may break this.
- Size: the candidate manifest is about 104k lines of .cpp in 212 TUs, before cssstyle, textshape and imgcodec. Shipping both SVG engines (legacy and layer-based, chosen by settings) roughly doubles the SVG renderer code. Dropping one engine would shrink the crate, but that is a scope and parity decision for the owner.
- RenderStageServices.cpp keeps process-global NeverDestroyed registries keyed by Document* and RenderObject* (lines 20-31). Multi-document tests need care, and this is not thread-safe.
- The schedule depends on 23 unstarted G5 source packages, each nominally half a day, with B3/B4/I1/I2/L1-L3 much larger, plus G6 Z (only G6 P0 has merged). Without the v0 slice, rendertree would stay empty for weeks.
- Pre-existing slow layouts (docs/cut/evidence/g3z-fuzz-slow-layout.html, about 16 s release) are assigned to G5. They mostly affect boxlayout, but rendertree's tree-building tests must not reuse those inputs as fast tests.

## Size

About 32 hours; about 215 C++ files.

**Status, 2026-12-21 (package g5-ud).** U and D were almost entirely tree code. The builder (rendering/updating/RenderTreeBuilder*, RenderTreePosition), hit testing, selection and caret geometry, the event regions and the render tree dump stay in rendertree; three pieces went to other stages: the builder's update of a block's inline layout after an insertion or removal (a layout family, 1 operation, none asked when a tree never had a layout service), the dump's compositor line (a paint family, 1 operation) and `EventRegionContext` (paint, defined in paint/g5/ud/). The tree objects reference no layout or paint symbol of those pieces (docs/cut/g5/ud-results.md); the 65 inventory rows are classified in docs/cut/g5/ud-stages.tsv. Left for later: the builder still reads the frame view's layout context, and the tree files still include the block headers that name the line layout (STUBS.md "G5 U and D").


**Status, 2026-12-22 (package g5-eqm).** E, M and Q split the replaced-content renderers (RenderReplaced, RenderImage, RenderWidget, RenderReplica), the fragmented flow and multi-column renderers (RenderFragmentedFlow, RenderFragmentContainer, RenderFragmentContainerSet, RenderMultiColumnFlow, RenderMultiColumnSet) and the scrollable area of a layer (RenderLayerScrollableArea) the same way: the files in rendering/ keep the tree, the stored state (intrinsic size, image resource, widget, fragment lists and ranges, column geometry, scroll offsets, scrollbars), style changes, hit testing and the queries, and their layout and paint members are forwarders to the typed families in rendering/stage/{e,m,q}/ (E 17 layout and 7 paint operations, M 18 and 1, Q 5 and 3); the bodies are in layout/algorithms/g5/{e,m,q}/ and paint/g5/{e,m,q}/, moved unchanged. Four scrollable-area operations that a style change reaches do nothing when the tree has no layout service. The tree objects reference no symbol of a half, and the engine job (build, 15 of 15 plumbing programs, web-platform-tests and LayoutTests with no regression) passes (docs/cut/g5/eqm-results.md). RenderVTTCue is configured out and stays whole (STUBS.md "G5 E, M and Q"). All of this still compiles into the engine, not into this crate.
**Status, 2026-12-22 (package g5-svg-res).** The SVG resource renderers (the modern RenderSVGResource* and the legacy LegacyRenderSVGResource*, SVGResources) and RenderSVGText keep their trees: ids and registration, the client lists and invalidation, gradient and pattern attributes, geometry, bounding boxes, hit testing, the caches, and for text the layout attributes, positions, local transform and the dump. Their 35 virtual or externally called layout and paint members are forwarders to the typed families in rendering/stage/svg-res/ (13 layout operations, 22 paint operations); the bodies are in layout/algorithms/g5/svg-res/ and paint/g5/svg-res/, moved unchanged. The text tree files (boxes, metrics, fragments, queries), the filter renderers and the resource caches are rendertree as whole files; the SVG text layout helpers are boxlayout as whole files (docs/cut/g5/svg-res-stages.tsv). The tree objects reference no symbol of the layout or paint halves (docs/cut/g5/svg-res-results.md); RenderSVGText still owns its layout attribute builder by value, so RenderSVGText.h includes two boxlayout headers (STUBS.md "G5 S1B, S2B and S1C").


**Status, 2026-12-22 (package g5-svg-geo).** S1A and S2A split the modern and legacy SVG geometry and container renderers (RenderSVGContainer, ForeignObject, HiddenContainer, Image, Root, Shape, Ellipse, Rect, Path, ViewportContainer and the LegacyRenderSVG* set) the same way: the files in rendering/svg/ keep the tree, the shape and transform state, bounding box, path and hit test queries, coordinate mapping and repaint rectangles, and their layout and paint members are forwarders to two typed families shared by both engines (rendering/stage/svg-geo/: 26 layout and 29 paint operations); the bodies are in layout/algorithms/g5/svg-geo/ (SVGContainerLayout moved whole) and paint/g5/svg-geo/, moved unchanged. The tree objects reference no symbol of a half, the whole-engine syntax check shows only the baseline failures, and the engine job (build, 15 of 15 plumbing programs, web-platform-tests and LayoutTests with no regression) passes (docs/cut/g5/svg-geo-results.md). The resource and text renderers (S1B, S2B, S1C) still call the painter helpers of SVGRenderingContext (STUBS.md "G5 S1A and S2A"). All of this still compiles into the engine, not into this crate.

**Status, 2026-12-22 (package g5-modern).** The line layout families (L1, L2, L3, I2) are split. rendertree keeps what a tree reads from a block's lines: the half of `LayoutIntegration::LineLayout` that finds the lines of a renderer and answers line counts, heights, baselines, inline box rectangles and hit tests, the inline iterators, the display boxes and lines, and the legacy inline boxes of SVG text. The five layout operations tree code calls on the lines are forwarders to a typed family; with no layout service ever installed they answer "none", so a tree with lines can be styled, edited and destroyed with no layout engine. The tree objects reference no symbol of the three layout halves or of the paint file; what they still reference is two accessors of `Layout::Box` and, from RenderBlockFlow, the `LineLayout` destructor (docs/cut/g5/modern-results.md, STUBS.md "G5 modern"). RenderBox.h and RenderBlock.h no longer include the shape and line breaking headers.

**Status, 2026-12-22 (package rendertree-v1).** The crate owns the tree half: the 416 files the G5 tables classify as tree code, 18 more that only the tree uses (the renderer factory, generated content and teardown of the tree builder, `RenderDOMServices`, four small headers) and the engine test moved from `webkit/` to `crates/rendertree/native` (444 C++ files; 200 translation units). The engine job builds them with the whole engine; `margen_g5_plumbing` compares the renderer tree of 93 LayoutTests pages with WebKitGTK's expected dumps (93 match) and checks that a DOM edit rebuilds the tree with layout still pending. `tests/boundary.rs` guards the records and the boundary. The crate's own build still compiles the stage contract only: the tree files include 46 headers still in `webkit/` and 23 of `boxlayout` and `paintlist` (`unclaimed-headers.tsv`, `upper-headers.tsv`). From the v1 tests listed above, renderer creation per family, anonymous wrappers and table parts, tree edits and style attachment are checked on the whole engine through the dumps and the edit check; the Rust-side tests (topology through `RendererHandle`, `update_style` results, renderer counters under ASan, both SVG engines without `boxlayout`) wait for the crate's own build. What is left is in [STUBS.md](../STUBS.md), "rendertree v1", and [DECISIONS.md](../DECISIONS.md), 2026-12-22.

**Status, 2026-12-22 (package rendertree-v2).** The crate builds, links and runs the render tree on its own. `cargo build -p rendertree` compiles all 253 translation units of `native/sources.txt`, and its tests link them with the crates below it and nothing else. `unclaimed-headers.tsv` (46 rows) and `upper-headers.tsv` (23) are empty: the scroll model of `platform/`, the adapters between style and renderers, layout state, anchor geometry, the view transition renderers and intersection observation are in the crate; painting, compositing, theme drawing, the layout algorithms and editing are reached through the typed stage families; state of a stage that a renderer keeps is held by `StageOwnedPtr`, which the stage fills.

The Rust API (`crates/rendertree/src/tree.rs`) builds the tree of a `domtree` document from `cssstyle` styles, walks it and brings it up to date after the document changed. It is driven by the crate's own updater (`shim/standalone_render_tree.cpp`) over the engine's renderer factory and `RenderTreeBuilder`; `RenderTreeUpdater`, which works on the changes a style recalculation reports, stays in `stylecompose`. The stage contract's API is the module `rendertree::stage`.

From the "Tests to add" above, `tests/tree.rs` covers renderer creation for each family, anonymous wrappers and table parts, generated content, tree edits, restyling, teardown and a second tree on the same document. The renderer trees of 93 LayoutTests pages are compared with WebKitGTK's dumps in the engine job.

**Order from here.** (1) `stylecompose`'s own build: done on 2026-12-22 (package stylecompose-2, [plans/stylecompose.md](stylecompose.md)). (2) The renderers' layout code goes to `boxlayout`, so that a tree can be laid out from the crates: done on 2026-12-24 (package boxlayout-3, [plans/boxlayout.md](boxlayout.md)). (3) A tree from a `Window`: an output function next to `boxlayout`'s `boxes(window)` ([BINDINGS.md](../BINDINGS.md#the-public-api-decided-2026-12-21)), once a window has the `Layout` engine.

**Status, 2026-12-29 (package rendertree-complete).** Point 3 is decided the other way: a `Window` gives `boxes(window)`, and the tree without its geometry stays a Rust API of this crate. Every limit that was left is repaired or decided in [rendertree-complete.md](rendertree-complete.md).
