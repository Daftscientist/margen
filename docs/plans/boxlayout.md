# Plan: `boxlayout`

> Written on 2026-12-16 from the state of the tree at that time; line numbers refer to that tree. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence. In particular: there is no `margen` facade, `hostbridge`, `pageview` or `margen-tools` crate (where this plan gives them files or work, that goes to the crate that uses it, and each crate defines its own small host interface); `platsupport` content goes into `margen-wtf`; and the branch `rust-workspace` is now `main`. Effort estimates are rough working hours.

## Purpose

Owns every layout algorithm: the modern LFC (Layout:: formatting contexts, layout tree, floats, inline display geometry), the render-to-layout integration (LayoutIntegration::*, InlineIterator), and the legacy Render* layout bodies (block/inline/flex/grid/table/multicol/positioned/SVG). It also owns layout scheduling within one tree and publishing results through the P0 C ABI (margen_box_layout_attach/run/read_result/read_fragments/detach). It sits on top of rendertree, one way only, and needs no Page, painter or compositor.

## Depends on

- margen-wtf
- cssparse
- domtree
- svgdom (only for RenderSVG* layout; see risks: split to svglayout)
- resload (not yet a crate; CachedImage handles in LayoutElementBox)
- cssstyle (not yet a crate; G4 P12)
- gfxtypes (not yet a crate; G6 Z3)
- textshape (not yet a crate; G6 Z4)
- imgcodec (not yet a crate; G6 Z4; intrinsic image size per lead decision)
- rendertree (not yet a crate; G5 N1)
- dev: markdom, htmlparse (fixtures)

## Where its code comes from

- webkit/Source/WebCore/layout/** (91 .cpp/128 .h, ~56k lines) except layout/integration/inline/LayoutIntegrationInlineContentPainter.{h,cpp} (reserved to G6)
- webkit/Source/WebCore/layout/algorithms/g5/** (existing: a1/RenderObjectLayout.cpp, a2/RenderElementLayout.cpp, b1/RenderBoxLayout.cpp 3015 lines, b2/RenderBoxModelLayout.cpp, v/FrameViewLayout.cpp; future: one dir per remaining family package)
- webkit/Source/WebCore/rendering/shapes/** (L1)
- webkit/Source/WebCore/rendering/{LayoutScope,RelayoutScopeForScrollbarChange}.{h,cpp}
- webkit/Source/WebCore/rendering/stage/BoxLayoutNativeAPI.h (ABI header, P0)
- Whole files that hold only algorithms (body refs to paint/page: 0) but are labelled 'mixed' in docs/cut/g5/p0-stages.tsv: rendering/{AutoTableLayout,FixedTableLayout,TableLayout,GridTrackSizingAlgorithm,GridMasonryLayout,GridBaselineAlignment,Grid,GridLayoutFunctions,PositionedLayoutConstraints,BaselineAlignment,BlockStepSizing,OrderIterator}.{h,cpp}, rendering/svg/{SVGTextLayoutEngine,SVGTextMetricsBuilder}.cpp
- The boxlayout halves of mixed renderer files, moved into layout/algorithms/g5/<pkg>/ by their family packages: RenderBlockFlow.cpp (layoutBlock*, 5431 lines), RenderBlock.cpp, FloatingObjects.cpp, LegacyLineLayout.cpp, RenderFlexibleBox.cpp, RenderDeprecatedFlexibleBox.cpp, RenderGrid.cpp, RenderTable*.cpp, RenderMultiColumn*.cpp, RenderFragmentedFlow.cpp, RenderLayoutState.cpp, LocalFrameViewLayoutContext.cpp, rendering/svg/RenderSVG*::layout

## Status before this plan

G5 covers this crate (docs/cut/G5-design.md, G5-packages.md, package N2). crates/boxlayout does not exist, and Cargo.toml workspace members do not list it. rendertree (N1), its required lower crate, does not exist either.

Merged so far:
- G5 P0 (#22, 8b42fd14): typed stage contracts in rendering/stage/, the ABI header BoxLayoutNativeAPI.h, gate tooling (scripts/g5-gate.sh, g5-native-includes.py, g5-audit-isolation.py) and the candidate manifest docs/cut/G5-native-boxlayout.sources. The manifest has 87 .cpp, all from layout/ plus LayoutScope and RelayoutScopeForScrollbarChange, and is headed "NOT extraction-ready while stages contain mixed".
- Source packages A1 (#49), V (#57), A2 (#53), B1 (#60) and B2 (#65). They moved about 4.5k lines into layout/algorithms/g5/{a1,a2,b1,b2,v}.
- B3 is done on agent/g5-b3 (see the status at the end of this file). B4 has only its wiring commit (origin/g5-b4). (2026-12-18: B3 merged as #118; B4 is done on agent/g5-b4, see the status at the end of this file.)

Not started: I1, I2, F, G, T, M, C1, C2, E, L1, L2, L3, H, Q, D, U, then R, N1, N2 and Z. p0-stages.tsv still has 514 files marked mixed.

Latest gate numbers (docs/cut/g5/b2-results.md): boxlayout stage at 6,453,526 plain bytes with 78 init-aware seams (B 69, compose 8, P 1). The rendertree stage is at 12,655,793 bytes with 979 seams.

The integrated registrar paint/g5/p0/G5IntegratedStageRegistration.cpp:19 still runs layout as renderer.layout() through the rendertree vtable.

Binding lead decision (G5-design.md section 7): N2 waits for G6 Z (gfxtypes, textshape, imgcodec), and only G6 P0 has merged. G4's cssstyle crate (P12) is not merged; origin/g4-r is in flight. The domtree link is blocked (203 undefined symbols).

## Dependencies to cut

### RenderBlockFlow owns layout state by value/unique_ptr (rendertree -> boxlayout RAII edge)

**Evidence.** rendering/RenderBlockFlow.h:560 std::unique_ptr<FloatingObjects>, :566 std::unique_ptr<Layout::InlineContentCache>, :569-570 variant<unique_ptr<LayoutIntegration::LineLayout>, unique_ptr<LegacyLineLayout>>; G5-couplings.tsv: 6x LineLayout::~LineLayout, 14x LineLayout::containing

**Cut.** Move all three into a RenderBlockFlow LayoutAttachment subclass created by RenderLayoutClient::createAttachment (P0 contract, rendering/stage/LayoutAttachment.h). rendertree keeps only RefPtr<LayoutAttachment> in RenderObjectStageState, and lookups go through boxlayout. Owner: B4 for the header, L3 for LineLayout.

### RenderFlexibleBox/RenderGrid/RenderTable hold algorithm objects by value

**Evidence.** rendering/RenderFlexibleBox.h:205 LayoutIntegration::FlexLayout m_flexLayout { *this }; rendering/RenderGrid.h:294 Grid m_layoutGrid, :303 GridTrackSizingAlgorithm m_trackSizingAlgorithm; rendering/RenderTable.h:280 std::unique_ptr<TableLayout> m_tableLayout

**Cut.** Per-family LayoutAttachment that owns FlexLayout, Grid+GridTrackSizingAlgorithm and TableLayout. Renderer headers forward-declare only and stop including GridTrackSizingAlgorithm.h or GridMasonryLayout.h (RenderGrid.h:30-31). Owners: F, G, T.

### LFC core reaches back into renderers

**Evidence.** layout/LayoutState.cpp:134 downcast<RenderBlockFlow>(*formattingContextRoot.rendererForIntegration())->ensureInlineContentCache(); layout/layouttree/LayoutBox.h:29,207-264 CheckedPtr<RenderObject> m_renderer; includes of RenderBlockFlow.h (FormattingContext.cpp:41, LayoutState.cpp:37), RenderBox.h (TextUtil.cpp:39), RenderView.h (LayoutContext.cpp:38), RenderElement.h (LayoutElementBox.cpp:29), RenderObjectDocument.h (InlineFormattingUtils.cpp:39)

**Cut.** LayoutState owns the InlineContentCache map, keyed by the ElementBox. Layout::Box stores an opaque integration handle; only layout/integration/** downcasts it. Remove the stray Render* includes. After this the core (formattingContexts minus flex, floats, layouttree minus LayoutTreeBuilder) has no rendertree edges and can be tested on its own.

### Page Settings read during layout (generated Settings.h; same Settings::create(Page*) leftover that breaks the domtree link)

**Evidence.** layout/LayoutState.cpp:39,50 document.settings().textShapingAcrossInlineBoxes(); layout/integration/LayoutIntegrationCoverage.cpp:40,50 useIFCForSVGText; layout/integration/grid/LayoutIntegrationGridCoverage.cpp:36,303 gridFormattingContextIntegrationEnabled; layout/integration/inline/LayoutIntegrationLineLayout.cpp:68,306; layout/algorithms/g5/v/FrameViewLayout.cpp:64,378 (text autosizing settings). Settings.h is generated from page/Settings.yaml by Scripts/GenerateSettings.rb

**Cut.** A BoxLayoutSettings POD with about 13 fields, captured once per attach. Add it to MargenBoxLayoutInputs as a versioned struct_size extension and let the integrated registrar fill it from Settings. boxlayout never includes Settings.h.

### Paint reached from layout destructors and members

**Evidence.** layout/formattingContexts/inline/display/InlineDisplayBox.h:28,221,311-314: ~Box -> removeBoxFromGlyphDisplayListCache -> GlyphDisplayListCache::singleton().remove (rendering/GlyphDisplayListCacheRemoval.cpp), a process-global paint cache; LayoutIntegrationLineLayout.cpp:53,1218 LineLayout::paint(PaintInfo&); LayoutIntegrationInlineContent.cpp:33 #include TextPainter.h

**Cut.** Replace the destructor call with a per-tree cache-invalidation observer injected through RenderInvalidationClient, using stable keys (design S7). Move LineLayout::paint into paint/g5/l3/ behind RenderPaintClient. Drop the TextPainter/PaintInfo includes. G6 keeps InlineContentPainter.

### Upward call into stylecompose for used image sizing

**Evidence.** layout/algorithms/g5/b2/RenderBoxModelLayout.cpp:36,272 StyleCompose::StyleImageRenderer(*image).computeIntrinsicDimensions(...) (stylecompose sits above boxlayout per G7-design.md:188)

**Cut.** Lower the renderer-dependent used-sizing body into boxlayout, taking intrinsic size and metadata from imgcodec header parsing (lead decision). The G5-design B2 deviations list this as outstanding for G4 P8 / G5 R.

### Control theme queried during layout

**Evidence.** layout/integration/LayoutIntegrationBoxGeometryUpdater.cpp:66 #include RenderTheme.h; :410 theme().attachmentBaseline, :483-484 isControlContainer/baselinePosition, :593

**Cut.** Use the P0 RenderControlMetrics contract (rendering/stage/RenderControlMetrics.h) filled from G4 P7's renderer-free StyleTheme. Do not include RenderTheme.h.

### Published line geometry vs. consumers in rendertree

**Evidence.** p0-stages.tsv puts InlineIterator*.cpp, InlineDisplayContent and LayoutIntegrationInlineContent in boxlayout (l3/l2). Rendertree-side users include rendering/editing/{VisibleUnits,VisiblePosition,PositionLayout}.cpp, RenderText.cpp, RenderInline.cpp, RenderLineBreak.cpp, CaretRectComputation.cpp, RenderTreeAsText.cpp and 14 rendering/svg files. G5-couplings.tsv: 16x InlineDisplay::Box::writingMode, 12x InlineContent::formattingContextRoot

**Cut.** Make InlineDisplay::{Box,Line,Content} plus read-only InlineIterator the rendertree-owned published geometry (G5-design D2: published line/fragment geometry is low). boxlayout only writes it, and InlineIterator's legacy path is dropped once I2 lands. Otherwise every caret, selection and hit-test query in rendertree needs a layout-client hop.

### Text measurement class also draws

**Evidence.** platform/graphics/FontCascade.h:119-210 drawText/drawGlyphs/displayListForTextRun live in the same class as width measurement; layout includes FontCascade.h 10x, FontCascadeFonts.h 2x

**Cut.** G6 P7/Z4 split: textshape keeps shaping and metrics, and drawing plus the display-list cache move above. boxlayout links only textshape.

### Frame/document runtime in the layout driver

**Evidence.** layout/algorithms/g5/v/FrameViewLayout.cpp:37-54 includes Document.h, DocumentHost.h, DocumentQuirks.h, FrameViewHost.h, Quirks.h, Settings.h, LocalFrameViewLayoutContext.h

**Cut.** The driver gets quirks, settings and scheduling facts from FrameViewHost/DocumentHost abstract contracts (G1) and the settings POD. Its concrete callers stay in pagerun/stylecompose.

### Image resource handle in layout tree

**Evidence.** layout/layouttree/LayoutElementBox.h:28,59,123 WeakPtr<CachedImage>

**Cut.** Replace with an image-metadata handle (natural size, orientation, aspect ratio) from resload/imgcodec, so no CachedImage or loader dependency comes along.

### Misc wrong-direction includes in LFC

**Evidence.** layout/formattingContexts/inline/text/TextBreakingPositionCache.h:28 Document.h (0 uses in .cpp); InlineItemsBuilder.cpp:36 StyleResolver.h; InlineDisplayContentBuilder.cpp:32 rendering/line/G4InlineTextBoxStyle.h (G4-owned)

**Cut.** Delete the unused includes. Pass the text-box style facts in as data; G4 already owns that adapter.

### Legacy algorithms still dispatched via rendertree vtables

**Evidence.** paint/g5/p0/G5IntegratedStageRegistration.cpp:19 IntegratedLegacyLayout::layout calls renderer.layout() (virtual); 514 files still 'mixed' in docs/cut/g5/p0-stages.tsv

**Cut.** Every remaining family package applies the B1 pattern: lower forwarder plus a typed family client in rendering/stage/<pkg>/, and the ...Implementation body moves to layout/algorithms/g5/<pkg>/. Z removes the IntegratedLegacyLayout fallback.

### boxlayout headers vendored into svgdom (header ownership inverted)

**Evidence.** crates/svgdom/native/Source/WebCore/layout/layouttree/LayoutBox.h, layout/formattingContexts/inline/display/InlineDisplayBox.h, layout/integration/inline/InlineIterator*.h, rendering/RenderBlockFlow.h, rendering/PaintInfo.h; docs/cut/G3-svgdom-upper-headers.tsv lists 125 upper headers (cut owner G3 SV)

**Cut.** G3 SV cuts the transitive include path from svg/ DOM into renderer and layout headers. Until it does, any edit to a boxlayout header means re-vendoring svgdom, and the copies will collide once boxlayout vendors the same files.

## Ready to start

No.

### Waits for

- rendertree crate (G5 N1). It needs R plus the remaining rendertree/boxlayout family splits (B3 in flight, B4 started, 21 not started).
- cssstyle crate (G4 P12; origin/g4-r in flight)
- gfxtypes, textshape, imgcodec crates (G6 Z3/Z4; only G6 P0 merged). This is a binding lead dependency of N2.
- resload as a crate (G2; CachedImage handles)
- domtree link fix (Settings::create(Page*), URLKeepingBlobAlive, ThreadableBlobRegistry::getCachedOrigin, FormData::~FormData, cryptographicDigestForBytes); another team is on it
- G3 SV cut of the svgdom -> layout/render header leak (docs/cut/G3-svgdom-upper-headers.tsv)
- Access to the configured whole-engine build dir (build/htmlcss or build/g1, old build container) for extract-native.py, the G5 per-TU scans and parity comparison

## First task

Task BL-1: detach the modern layout core (LFC) from renderers, page Settings and paint. No crate is needed for this, so it can start today. It takes the LFC-core slice of G5 packages L1, L2 and L3. Do not edit files owned by B3, B4, F, G or T. Their header changes go into handoff notes.

Goal: layout/{LayoutState,LayoutContext,FormattingState,LayoutUnits}.*, layout/floats/**, layout/layouttree/** except LayoutTreeBuilder.*, and layout/formattingContexts/** except flex/ include no rendering/Render*.h, Settings.h, Document.h, PaintInfo.h, TextPainter.h, StyleResolver.h, RenderTheme.h or GlyphDisplayListCache*.h. They must also reach none of those through their own bodies. The integration layer (layout/integration/**) stays the only place that touches renderers.

Steps (paths under webkit/Source/WebCore):
1. layout/LayoutState.cpp:134. Stop calling downcast<RenderBlockFlow>(...)->ensureInlineContentCache(). LayoutState owns a HashMap<const ElementBox*, std::unique_ptr<InlineContentCache>>, released when the box is destroyed. Leave RenderBlockFlow.h:566 in place and record its removal as a B4 handoff.
2. Settings. Add struct BoxLayoutSettings { textShapingAcrossInlineBoxes, useIFCForSVGText, gridFormattingContextIntegrationEnabled, anonymousBlockGenerationDisabled, legacyLineLayoutVisualCoverageEnabled, the text-autosizing fields used in FrameViewLayout.cpp:378... } in a new rendering/stage/l1/ header. LayoutState takes it in its constructor, replacing LayoutState.cpp:50. Integration reads it through the layout client. The integrated registrar paint/g5/p0/G5IntegratedStageRegistration.cpp fills it from Document::settings(). Extend MargenBoxLayoutInputs (BoxLayoutNativeAPI.h) with a struct_size-versioned settings block as a P0b change.
3. Glyph cache. InlineDisplay::Box (InlineDisplayBox.h:221,311-314) no longer calls removeBoxFromGlyphDisplayListCache. It notifies an injected per-tree observer (a new RenderInvalidationClient family operation, P0b) with a stable key. The paint side registers the observer that calls GlyphDisplayListCache. Coordinate the GlyphDisplayListCacheRemoval.* row with G6.
4. Layout::Box::m_renderer (LayoutBox.h:207-264). Change it to an opaque forward-declared integration handle that keeps CheckedPtr semantics. Only layout/integration/** converts it back to RenderObject.
5. Remove unused or wrong-direction includes: TextBreakingPositionCache.h:28 (Document.h), InlineItemsBuilder.cpp:36 (StyleResolver.h), TextUtil.cpp:39 (RenderBox.h), FormattingContext.cpp:41 (RenderBlockFlow.h), LayoutContext.cpp:38 (RenderView.h), InlineFormattingUtils.cpp:39 (RenderObjectDocument.h). Move anything really used behind the integration layer.
6. Move LineLayout::paint (LayoutIntegrationLineLayout.cpp:1218) and the PaintInfo/TextPainter includes (LayoutIntegrationLineLayout.cpp:53, LayoutIntegrationInlineContent.cpp:33) into paint/g5/l3/ behind a RenderPaintClient family operation, following the B1 pattern in rendering/stage/b1/RenderBoxStageClients.h.
7. Write docs/cut/g5/l1-stages.tsv (whole-file boxlayout rows) and owned/l1.txt. Reclassify the pure-algorithm files that have 0 paint/page body references (AutoTableLayout, FixedTableLayout, GridTrackSizingAlgorithm, GridMasonryLayout, PositionedLayoutConstraints, BaselineAlignment, GridBaselineAlignment, Grid, GridLayoutFunctions, OrderIterator, BlockStepSizing, svg/SVGTextLayoutEngine, svg/SVGTextMetricsBuilder) as boxlayout. Do this only after their owners (T/G/B3/B4/F/S1C) agree; otherwise list them as handoffs. Add a P0b wiring commit for the new TUs.

Done when:
(a) The monolithic comparison build gives the six Margen targets plus margen_g5_plumbing, with quick and full GREEN, 0 lost, F01-F28 passing and goldens unchanged.
(b) python3 scripts/g5-native-includes.py --package l1 (and l2, l3) reports 0 forbidden pairs (P, B, compose, Render*) for the LFC-core file set. scripts/g5-gate.sh --report-only shows boxlayout seams at or below 78 and the removed edges listed.
(c) The plumbing test covers the settings POD fill, observer invocation on display-box destruction and LayoutState-owned cache teardown.
(d) svgdom, which vendors LayoutBox.h and InlineDisplayBox.h, is re-vendored with scripts/vendor-crates.sh svgdom, and `margen-build margen-wtf cssparse htmlparse svgdom` passes with the same test counts as before (cssparse 18, htmlparse 8, svgdom unchanged).
(e) No test, golden or tolerance is weakened. Handoff notes go to B4 (RenderBlockFlow.h:566), G6 (glyph cache) and G3 SV (svgdom header leak).

## Tests to add

- abi.rs: MargenBoxLayoutInputs/Result/Fragment sizes and struct_size match Rust #[repr(C)]; attach with abi_version != 1 -> UNSUPPORTED_ABI; a second attach on the same tree -> BUSY; run inside a callback -> BUSY
- lifecycle.rs: NEEDS_LAYOUT before the first run; geometry_version increases monotonically; read_fragments with a short capacity -> BUFFER_TOO_SMALL with 'required' set and no partial write; a stale version -> NEEDS_LAYOUT; detach destroys attachments while renderers are alive, then releases the tree (run under the debug/ASan profile)
- missing_capability.rs: margen_render_tree_layout without boxlayout attached -> MISSING_LAYOUT; after detach, family handles are revoked and topology inspection still works
- block.rs: nested blocks, margin collapsing, percentage/auto heights, min/max, aspect-ratio; raw LayoutUnit border boxes equal goldens recorded from the monolithic engine
- inline.rs: line breaking, baselines, bidi, white-space, ellipsis, ruby (needs textshape)
- floats_positioned.rs: floats and clearance, shape-outside, absolute/fixed/relative/sticky offsets
- flex.rs, grid.rs (auto-fill, fit-content, subgrid, masonry), table.rs (auto and fixed layout, collapsed borders geometry), multicol.rs (fragmentation, spanners)
- svg.rs: RenderSVG* container/shape/text geometry (only if SVG layout stays in this crate)
- relayout.rs: update_style through rendertree, remove a renderer, subtree relayout; only dirty subtrees change version
- isolation.rs: nm on the test binary finds 0 symbols matching the P∪B∪compose regex (Page, LocalFrame, GraphicsContext, ImageBuffer, RenderLayerBacking, RenderLayerCompositor, StyleCompose::, Sk[A-Z]); the rendertree archive defines no boxlayout-stage symbol (one-way dependency)
- regression fixture: docs/cut/evidence/g3z-fuzz-slow-layout.html under a time bound (G5 owns the 16 s layout slowness)

## Files outside the crate that change

- webkit/Source/WebCore/layout/LayoutState.{h,cpp}, LayoutContext.cpp, formattingContexts/FormattingContext.cpp, formattingContexts/inline/{InlineItemsBuilder.cpp,InlineFormattingUtils.cpp,text/TextUtil.cpp,text/TextBreakingPositionCache.h,display/InlineDisplayBox.h,display/InlineDisplayContentBuilder.cpp}, layouttree/{LayoutBox.h,LayoutBox.cpp,LayoutElementBox.h,LayoutElementBox.cpp}
- webkit/Source/WebCore/layout/integration/{LayoutIntegrationBoxGeometryUpdater.cpp,LayoutIntegrationCoverage.cpp,grid/LayoutIntegrationGridCoverage.cpp,inline/LayoutIntegrationLineLayout.{h,cpp},inline/LayoutIntegrationInlineContent.cpp}
- webkit/Source/WebCore/layout/algorithms/g5/{b2/RenderBoxModelLayout.cpp,v/FrameViewLayout.cpp} plus a new layout/algorithms/g5/<pkg>/ per family
- webkit/Source/WebCore/rendering/{RenderBlockFlow.h,RenderFlexibleBox.h,RenderGrid.h,RenderTable.h} (attachment conversion, coordinated with B4/F/G/T)
- webkit/Source/WebCore/rendering/GlyphDisplayListCacheRemoval.{h,cpp} (G6-reserved row: observer handoff)
- webkit/Source/WebCore/rendering/stage/BoxLayoutNativeAPI.h (settings POD extension), rendering/stage/RenderInvalidationClient.h (glyph-cache observer op, P0b)
- webkit/Source/WebCore/paint/g5/l3/** (LineLayout::paint adapter), paint/g5/p0/G5IntegratedStageRegistration.cpp (fill settings POD, install observer)
- webkit/Source/Margen/g5_plumbing.cpp
- webkit/Source/WebCore/Sources.txt, Headers.cmake (P0b wiring commit)
- Cargo.toml (workspace members += crates/boxlayout)
- scripts/vendor-crates.sh (boxlayout case with --skip-vendored for margen-wtf, cssparse, domtree, svgdom, cssstyle, gfxtypes, textshape, imgcodec, rendertree); scripts/native/boxlayout.{sources,flags}
- docs/cut/G5-native-boxlayout.sources, docs/cut/g5/<pkg>-stages.tsv, docs/cut/g5/owned/<pkg>.txt
- crates/svgdom/native/** (re-vendor whenever a vendored boxlayout header changes)

## Risks

- Overlap with rendertree. The two crates are split by stage inside the same files, and the G5 packages are cut per renderer family, not per crate. A boxlayout agent and a rendertree agent would edit the same RenderBlockFlow, RenderGrid and RenderTable files unless the work is scheduled per family. Assign the families, not the crates.
- Published-geometry ownership is unresolved. InlineIterator and InlineDisplay content are classified boxlayout (p0-stages.tsv, l3), but rendertree hit testing, caret and editing (rendering/editing/*.cpp, RenderText.cpp, CaretRectComputation.cpp) consume them. Get a lead decision before L2/L3 start, or rendertree keeps its about 450 L seams.
- Overlap with stylecompose. Used image sizing (RenderBoxModelLayout.cpp:272 calls StyleCompose::StyleImageRenderer) and the style/layout interleaving in RenderTreeUpdater both sit above boxlayout. Moving sizing down must not duplicate StyleImageRenderer.
- Overlap with paintcompose/paintlist. Every family produces paint/g5/<pkg> adapters, and LayoutIntegrationInlineContentPainter and the GlyphDisplayListCache are G6-owned, so paint-side ops cannot be finished from boxlayout alone.
- Overlap with docshot. RenderTreeAsText.cpp and SVGRenderTreeAsText.cpp walk InlineIterator and layout state, so dumps belong in docshot and must only read published geometry.
- svgdom vendors 125 renderer and layout headers (G3-svgdom-upper-headers.tsv). Every boxlayout header edit forces a svgdom re-vendor (B2 needed four regenerations), and the headers collide once boxlayout vendors the same files.
- Size and scope. Keeping RenderSVG* layout here makes boxlayout depend on svgdom, so HTML-only users pay for it. Proposal: a separate svglayout crate above boxlayout and svgdom (S1A, S1C, S2A layout halves). Also consider splitting a renderer-free 'layoutcore' crate (LFC core after BL-1) below boxlayout.
- The LFC block and table formatting contexts are experimental in WebKit 2.54. Production block, table and most flex layout is the legacy Render* code (RenderBlockFlow::layoutBlock at RenderBlockFlow.cpp:538). So renderer-free LFC tests cannot replace parity tests through rendertree. Only IFC (and grid, behind a setting) is on the production path.
- Every vendoring step and every G5 gate or per-TU scan needs the configured whole-engine build dir (extract-native.py -MM scans; Settings.h is generated from page/Settings.yaml), which exists only on the old build container.
- The schedule depends on four other gates (G4 cssstyle, G6 Z3/Z4, the G2 resload crate, G5 N1). The '0.5 day per package' estimates have slipped: B1 and B2 each needed fix rounds and merges.
- The known 16 s layout slowness (docs/cut/evidence/g3z-fuzz-slow-layout.html: columns plus auto-fill grid plus floats) is assigned to G5 and will surface in boxlayout's tests and fuzzing.
- Family-key COMDAT attribution can create false wrong-stage edges (v-results.md and B2 deviations). Each family must explicitly instantiate its keys in its lower TU.

## Size

About 90 hours; about 130 C++ files.

## Status, 2026-12-17 (package boxlayout-prep, task BL-1)

`crates/boxlayout` is not created yet: `cssstyle`, `gfxtypes`, `textshape`, `imgcodec` and `resload` are still not crates, so the layout code cannot be linked on its own yet (the `rendertree` crate exists, but holds only the stage contract). This step does the cuts that need no new crate. Most of the code is still in `webkit/Source/WebCore` (paths below are relative to it); three of the changed headers live in the `svgdom` crate since the source flip (see the last row of the table). The decisions behind the changes are in [DECISIONS.md](../DECISIONS.md), entry "boxlayout preparation (BL-1)".

"Layout core" below means layout/{LayoutState,LayoutContext,FormattingState,LayoutUnits}.*, layout/floats/**, layout/layouttree/** except LayoutTreeBuilder.* and layout/formattingContexts/** except flex/: the part of layout that should not know about renderers.

### Dependencies to cut: where each one stands

| Dependency (section above) | State | What remains, and why |
|---|---|---|
| RenderBlockFlow owns layout state | Partly cut | The inline content caches moved to `LayoutState` (`inlineContentCache(root)` creates one, `destroyInlineContentCache(root)` releases it from `LineLayout`'s destructor); LayoutState.cpp no longer downcasts to RenderBlockFlow. The FloatingObjects and LineLayout members, and removing the now unused `RenderBlockFlow::m_inlineContentCache`, `ensureInlineContentCache` and `resetInlineContentCache`, belong to the block-flow family package (B4): the header is its file, and the first task says not to edit it. |
| RenderFlexibleBox, RenderGrid, RenderTable hold algorithm objects | Not started | Family packages F, G and T own those renderer headers. |
| Layout core reaches back into renderers | Cut | `Layout::Box` holds its renderer as `CheckedPtr<RendererHandle>` (dom/RendererHandle.h, owned by `domtree`); LayoutBox.h no longer includes RenderObject.h. `rendererForIntegration()` is defined in layout/algorithms/g5/a1/RenderObjectLayout.cpp, the attachment that links renderers to boxes, which also installs the function a destroyed box calls to unlink its renderer. `Layout::IntegrationUtils` (called by the inline and grid formatting contexts) no longer touches renderers: grid item block sizing goes through the `LayoutState`'s height function, and the `RenderBlockFlow::MarginInfo` conversions moved to the integration-only layout/integration/LayoutIntegrationMarginInfo.h, so LayoutIntegrationUtils.h no longer includes RenderBlockFlow.h. Stray includes removed: RenderObject.h, RenderBox.h, RenderView.h, RenderBlockFlow.h, RenderElement.h, RenderObjectDocument.h, RenderObjectInlines.h, Document.h and Settings.h from the files the section names, plus the same leftovers in FormattingState.cpp, FloatAvoider.cpp, BlockFormattingState.cpp, TableWrapperBlockFormatting{Context,Quirks}.cpp, InlineItem.cpp, TableFormattingState.cpp, TableGrid.cpp, LayoutInitialContainingBlock.cpp, LayoutInlineTextBox.cpp, and an unused LayoutIntegrationBoxGeometryUpdater.h in FormattingContext.cpp. |
| Page Settings read during layout | Cut | `Layout::BoxLayoutSettings` (layout/LayoutState.h) and `LayoutState::QuirksMode` are constructor arguments, with the security origin, instead of a `Document`. Within layout only `LayoutIntegration::boxLayoutSettings` and `layoutQuirksMode` (layout/integration/LayoutIntegrationCoverage.cpp) read `Settings` and `Document`; the coverage, grid coverage and line layout code read the settings through them. The layout driver (layout/algorithms/g5/v/FrameViewLayout.cpp) includes Settings.h and Quirks.h only for text autosizing, which this port does not build. The C ABI header (rendering/stage/BoxLayoutNativeAPI.h) has the same block, `MargenBoxLayoutSettings`, at the end of `MargenBoxLayoutInputs`, versioned by `struct_size`. |
| Paint reached from layout destructors and members | Cut | `InlineDisplay::Box` calls a removal function the paint side installs (`InlineDisplay::setGlyphDisplayListCacheRemovalFunction`, installed by `installGlyphDisplayListCacheRemovalForInlineDisplayBoxes` in rendering/GlyphDisplayListCacheRemoval.cpp from paint/g5/p0/G5IntegratedStageRegistration.cpp); InlineDisplayBox.h no longer includes GlyphDisplayListCacheRemoval.h. `LineLayout::paint` moved unchanged to paint/g5/modern/LayoutIntegrationLineLayoutPaint.cpp (a new translation unit in Sources.txt; first in paint/g5/l3/, renamed by package g5-modern); LayoutIntegrationLineLayout.cpp and LayoutIntegrationInlineContent.cpp no longer include PaintInfo.h or TextPainter.h. Its callers still call it directly: routing them through `RenderPaintClient` is for the block-flow and inline family packages (B4, I1). |
| Upward call into stylecompose for used image sizing | Needs a lower crate | Intrinsic image sizes must come from `imgcodec`, which is not a crate yet. |
| Control theme queried during layout | Needs a lower crate and a contract change | LayoutIntegrationBoxGeometryUpdater.cpp still includes RenderTheme.h for `attachmentBaseline`, `isControlContainer` and `baselinePosition`. The `RenderControlMetrics` contract (in the `rendertree` crate) has only `baselinePosition`, and nothing renderer-free fills it until the style-level theme exists (`cssstyle`). |
| Published line geometry vs. consumers in rendertree | Needs a decision | Who owns InlineIterator and InlineDisplay content (see Risks). |
| Text measurement class also draws | Needs a lower crate | `textshape`. |
| Frame/document runtime in the layout driver | Not started | Needs the host contracts that the frame view and document will offer; FrameViewLayout.cpp lost only Quirks.h and Settings.h (outside text autosizing). |
| Image resource handle in layout tree | Needs a lower crate | `LayoutElementBox` keeps `WeakPtr<CachedImage>` until `resload` or `imgcodec` can hand out an image metadata handle. |
| Misc wrong-direction includes in LFC | Cut | TextBreakingPositionCache.h no longer includes Document.h, InlineItemsBuilder.cpp no longer includes StyleResolver.h, and InlineDisplayContentBuilder.cpp includes the style-level InlineTextBoxStyle.h instead of rendering/line/G4InlineTextBoxStyle.h. `InlineItemsBuilder::populateBreakingPositionCache` takes a `SecurityOrigin` instead of a `Document`. |
| Legacy algorithms dispatched via rendertree vtables | Not started | One family package per renderer family. The unmerged B3 and B4 work (tags `wip/g5-b3`, `wip/g5-b4`) is such family work on RenderBlock and RenderBlockFlow and was not taken into this step. |
| boxlayout headers in svgdom | Unchanged | Since the source flip, layout/layouttree/LayoutBox.h, layout/formattingContexts/inline/display/InlineDisplayBox.h, rendering/GlyphDisplayListCacheRemoval.h and the other layout and render headers that svg/ DOM code reaches live in `crates/svgdom/native`, so this step edited them there. When `boxlayout` becomes a crate those headers stay in `svgdom` (below it) until the svgdom-to-layout include path is cut (G3 SV); then they move up into `boxlayout`. |

The layout core now includes no rendering/Render*.h (other than the style enum header RenderStyleConstants.h), Settings.h, Document.h, PaintInfo.h, TextPainter.h, StyleResolver.h, RenderTheme.h or GlyphDisplayListCache*.h; the one remaining wrong-direction include is CachedImage.h in LayoutElementBox.h (see the table).

**Tests.** webkit/Source/Margen/g5_plumbing.cpp checks the settings fill, the quirks mode and the `LayoutState`-owned cache lifetime (`checkLayoutCoreInputs`); the existing attachment-teardown checks exercise the new unlink function. The plumbing test belongs to the whole-engine build, which is no longer maintained, so it is syntax-checked, not run.

**Not done from "First task":** docs/cut/g5/l1-stages.tsv and owned/l1.txt (docs/cut is read-only for this package), and the monolithic comparison build and G5 gate numbers (they need the whole-engine build).

### How to check

```
cd webkit/Source/WebCore/layout
files=$( (ls LayoutState.* LayoutContext.* FormattingState.* LayoutUnits.*; find floats formattingContexts layouttree -name '*.h' -o -name '*.cpp'; cd ../../../../crates/svgdom/native/Source/WebCore/layout && find layouttree formattingContexts -name '*.h' -o -name '*.cpp' | sed 's#^#../../../../crates/svgdom/native/Source/WebCore/layout/#') | grep -v 'LayoutTreeBuilder\.\|formattingContexts/flex/')
grep -nE '#include [<"](WebCore/)?(Render[A-Za-z]*|Settings|Document|PaintInfo|TextPainter|StyleResolver|GlyphDisplayListCache[A-Za-z]*|CachedImage)(\.h|Inlines\.h)[>"]' $files
```
It prints only RenderStyleConstants.h (twice; a style enum header), RendererHandle.h (the DOM-facing renderer interface that `domtree` owns) and LayoutElementBox.h's CachedImage.h.

Syntax: `scripts/margen-vendor --syntax-check-built --bundles webkit/Source/WebCore/layout webkit/Source/WebCore/paint webkit/Source/WebCore/rendering webkit/Source/WebCore/svg webkit/Source/Margen` (the Depot syntax stage from branch `agent/vendor-stage`) reports no failure beyond its baseline list.

**Hub note (2026-12-17, at merge).** The glyph-cache removal hook and `Layout::Box`'s renderer-unlink hook are process-wide functions that `RELEASE_ASSERT` when unset, so every binary that lays out and paints must compile `G5IntegratedStageRegistration.cpp`. The new `checkLayoutCoreInputs` in `g5_plumbing.cpp` is syntax-checked but has not run (there is no maintained whole-engine harness), and no check yet marks a display box, destroys it and sees its glyph-cache entry removed. Add that check when boxlayout gets a crate test harness.

## Status, 2026-12-18 (package boxlayout-crate): the crate, first part

`crates/boxlayout` exists and passes its tests on its own (`margen-build boxlayout`: 32 tests). The decisions are in [DECISIONS.md](../DECISIONS.md), "The boxlayout crate lays out without a render tree"; what it does not do yet is in [STUBS.md](../STUBS.md), "boxlayout".

**Part 1 (done): the layout core, laying out documents without a render tree.** The layout formatting contexts (block, inline, floats, table and grid code, the layout box tree, the inline display geometry, `LayoutIntegrationUtils`) moved into the crate with the three files only layout uses. `RendererFreeDocumentLayout` builds layout boxes from the DOM and `cssstyle`'s computed styles and lays them out from the initial containing block; `InlineFormattingContextAdapter` runs inline layout inside block layout. The crate depends on `margen-wtf`, `domtree`, `cssstyle`, `svgdom`, `cssparse`, `resload` and `textshape`, all below it. The layout state's calls up to its creator (laying out floats and atomic inline boxes, intrinsic sizes, blocks in inline content) are answered by the layout core itself; the glyph cache and renderer hooks are installed by the layers above and not needed below them. Tests cover block stacking, margin collapsing, padding, borders, widths and heights, inline layout and line breaking with the Ahem font, inline boxes and inline-blocks, and floats with clearance.

Since `rendertree` has no renderers yet, the dependency cuts of the table above that are about renderers are unchanged, and the files that hold them stay in `webkit/`. The parts that follow, in order:

- **Part 2: layout boxes from the render tree.** Needs `rendertree` v1 (renderers) and `stylecompose` (the render tree builder). (2026-12-18: `stylecompose` is not a crate yet and follows `rendertree` v1; the order of the work before part 2 is in [plans/stylecompose.md](stylecompose.md), status of 2026-12-18.) Move `layout/layouttree/LayoutTreeBuilder.*`, `layout/integration/**` (the box tree updater, the box geometry updater, `LineLayout`, `InlineContent`, the inline iterators, coverage) and `Verification.cpp` into the crate, except `LayoutIntegrationInlineContentPainter` (paint). Inline layout then runs through `LineLayout` with the renderer's floats, and gets incremental layout (damage), right-to-left and vertical lines, blocks inside inline boxes, list markers, generated content and `text-transform`. `RendererFreeDocumentLayout` stays for documents without a render tree; its tests then also run through the render tree, with the same expectations.
- **Part 3: the block and positioned layout of the renderers.** The renderer layout halves already split into `layout/algorithms/g5/{a1,a2,b1,b2,v}`, then the block-flow families (B3, B4: `RenderBlock`, `RenderBlockFlow::layoutBlock`, `FloatingObjects`, `LegacyLineLayout`, `RenderLayoutState`) and the frame view's layout (`LocalFrameViewLayoutContext`, fixed and sticky positioning, root style propagation to the viewport). Block layout then runs as in the engine; the layout core's block formatting context stays for documents without a render tree.
- **Part 4: flex, grid, tables and columns.** The flex formatting context, once its renderer includes are cut (family F); the grid, table and multi-column families (G, T, M) with the algorithm-only files (`AutoTableLayout`, `FixedTableLayout`, `GridTrackSizingAlgorithm`, `GridMasonryLayout`, `GridBaselineAlignment`, `Grid`, `GridLayoutFunctions`, `PositionedLayoutConstraints`, `BaselineAlignment`, `BlockStepSizing`, `OrderIterator`). Tests: flex.rs, grid.rs, table.rs, multicol.rs.
- **Part 5: replaced elements and form controls.** Intrinsic image sizes from `imgcodec` (replacing the upward call into `StyleImageRenderer`), the control metrics from the style-level theme, `rendering/shapes/**` for `shape-outside`.
- **Part 6: SVG layout.** `RenderSVG*::layout`, `SVGTextLayoutEngine`, `SVGTextMetricsBuilder`, here or in a separate `svglayout` crate (see Risks).
- **Part 7: the C ABI and published geometry.** `margen_box_layout_attach/run/read_result/read_fragments/detach` over the render tree, with the tests listed under "Tests to add" (abi.rs, lifecycle.rs, missing_capability.rs, relayout.rs, isolation.rs), after the decision on who owns the inline display content that hit testing and editing read.

The hub note above asked for a check that a painted display box's glyph cache entry is removed when it is destroyed; it needs painting, so it comes with the paint crates, not with this part.

## Status, 2026-12-18 (package g5-b3)

RenderBlock's layout half is in layout/algorithms/g5/b3/RenderBlockLayout.cpp (55 members: block and simplified layout, out-of-flow and percentage-height tracking with their maps, scroll-info transactions, intrinsic widths, fragmentation ranges, definite heights), reached through the typed `RenderBlockLayoutClient` family (51 operations) as B1's RenderBox layout is; FloatingObjects' offset queries are in layout/algorithms/g5/b3/FloatingObjectsLayout.cpp and PositionedLayoutConstraints is classified boxlayout as a whole file (docs/cut/g5/b3-results.md). They still compile into the engine, not into this crate; the float queries have no family until B4 (STUBS.md "G5 B3").

## Status, 2026-12-18 (package g5-b4)

RenderBlockFlow's layout half is in layout/algorithms/g5/b4/RenderBlockFlowLayout.cpp (79 members: block-flow layout, margin collapsing and clearance, float placement and the float offsets for lines, pagination, the selection and execution of inline layout through `LayoutIntegration::LineLayout`, line clamp, columns, overflow and intrinsic widths), reached through the typed `RenderBlockFlowLayoutClient` family (20 operations); B3's float queries are now called only from it. BaselineAlignment, BlockStepSizing and RenderLayoutState are classified boxlayout as whole files (docs/cut/g5/b4-results.md); they are still listed in G5-native-rendertree.sources, a handoff to R. All of this still compiles into the engine, not into this crate.

## Status, 2026-12-18 (package g5-h)

RenderLayer's layout half is in layout/algorithms/g5/h/RenderLayerLayout.cpp: the layer position update that follows layout, style change and scrolling (positions, pagination, the ancestor-dependent flags it propagates), reached through the typed `RenderLayerLayoutClient` family (4 operations) (docs/cut/g5/h-results.md). It still compiles into the engine, not into this crate, and still sets the compositor's dirty flags directly (STUBS.md "G5 H").

## Status, 2026-12-18 (package g5-i1)

The five sources and measurement header in `layout/algorithms/g5/i1/` cover text measurement, intrinsic widths, vertical text combination, legacy line construction and movement, cached offsets and incremental line updates. The engine installs `InlineRendererLayoutClient` with 21 operations. The client finds the block and updates or invalidates its lines after a text change. One operation, `resolvePendingTextLayoutWork`, does the work that text owes when it was attached or edited in a tree with no layout service (the first-style glyph measurement and the fit of combined text); every text operation starts with it, and the box tree updater and RenderBlockFlow's inline layout call it before they copy the text or clear a child's dirty bits. The plumbing test for this has passed the syntax check only and waits for an integrated run. BreakablePositions already lives in this crate. TextBoxTrimmer and the new layout files still compile with the engine. See [I1 results](../cut/g5/i1-results.md).

## Status, 2026-12-21 (package g5-c)

The layout half of the native controls, lists, scrollbar parts and text controls is in layout/algorithms/g5/c/ (16 files, 2074 lines): intrinsic widths and heights of the file upload control, list box, list item, list marker, menu list, meter, progress, slider and the text controls, the layout of the list box, list marker, scrollbar part and single-line control, the marker content and margin updates and the text controls' excluded-children layout. It is reached through the typed `NativeControlLayoutClient` (19 operations) and `TextControlLayoutClient` (14 operations) families. All of this still compiles into the engine, not into this crate, and the 16 files keep the original include lists, so they still reach RenderTheme and the painter headers (STUBS.md "G5 C1+C2").

## Status, 2026-12-19 (package g5-g)

RenderGrid's layout half is in layout/algorithms/g5/g/RenderGridLayout.cpp (77 members: grid and masonry layout, placing the items on the grid, track sizing and the positions of the grid lines, content and self alignment, stretching, baselines, gaps and gutters, intrinsic widths, the grid areas of out-of-flow items, the resolved track list), reached through the typed `RenderGridLayoutClient` family (7 operations); GridLayoutFunctions' 21 layout helpers are in layout/algorithms/g5/g/GridLayoutFunctionsLayout.cpp. GridTrackSizingAlgorithm, GridMasonryLayout, GridBaselineAlignment and RenderGridLayoutState are classified boxlayout as whole files (docs/cut/g5/g-results.md); they are still listed in G5-native-rendertree.sources, a handoff to R. All of this still compiles into the engine, not into this crate, and RenderGrid still holds the track sizing algorithm and the masonry layout as members (STUBS.md "G5 G").

## Status, 2026-12-21 (package g5-f)

Flex layout's renderer side is in layout/algorithms/g5/f/. RenderFlexibleBoxLayout.cpp has 33 members: the layout pass around the flex formatting context, the layout of single flex items the formatting context asks for, overriding-size scopes, baselines, intrinsic widths, stretching and margin trimming, percentage resolution against a flex item and the flex-container queries block layout asks. They are reached through the typed `RenderFlexibleBoxLayoutClient` family (17 operations), and by the flex formatting context and its integration directly. It builds the `LayoutIntegration::FlexLayout` object per request; the renderer no longer holds one. RenderDeprecatedFlexibleBoxLayout.cpp has the whole layout of `display: -webkit-box` (11 members, the ordinal-group iterator, line clamp), reached through `RenderDeprecatedFlexibleBoxLayoutClient` (4 operations) (docs/cut/g5/f-results.md). Both belong in G5-native-boxlayout.sources, a handoff to R. All of this still compiles into the engine, not into this crate, and the flex container still stores the results of its layout as members (STUBS.md "G5 F").

## Status, 2026-12-21 (package g5-t)

The table renderers' layout half is in layout/algorithms/g5/t/ (RenderTableLayout.cpp, RenderTableSectionLayout.cpp, RenderTableRowLayout.cpp and RenderTableCellLayout.cpp: table width and height, caption placement, extra height distribution to rows, row and cell layout, intrinsic widths and their contributions, overflow from cells, the pagination relayout mark, and the factory for the sizing strategy), reached through the typed `RenderTableLayoutClient` family (15 operations) (docs/cut/g5/t-results.md). TableLayout, AutoTableLayout and FixedTableLayout are classified boxlayout as whole files; they are still listed in G5-native-rendertree.sources, a handoff to R. All of this still compiles into the engine, not into this crate, and RenderTable still owns its sizing strategy as a member (STUBS.md "G5 T").

## Status, 2026-12-21 (package g5-ud)

The render tree builder's one layout operation is in layout/algorithms/g5/ud/RenderTreeBuilderLayout.cpp: after a renderer is inserted into or removed from a block's inline content, the block's line layout is kept in step or dropped (`LayoutIntegration::LineLayout::blockContainer`, `shouldInvalidateLineLayoutAfterTreeMutation`, `insertedIntoTree`, `removedFromTree`). The tree half asks only when a layout service was ever installed. Caret rectangles and hit testing (rendertree) still read the inline iterators and line boxes: the published-geometry question above applies to them too (docs/cut/g5/ud-results.md).


## Status, 2026-12-22 (package g5-eqm)

The layout of replaced content, fragmented flows and columns, and the scroll geometry of a layer is in layout/algorithms/g5/e/ (RenderReplacedLayout.cpp, RenderImageLayout.cpp, RenderWidgetLayout.cpp, RenderReplicaLayout.cpp: replaced width and height, aspect ratio, intrinsic widths and their contributions, the shadow content of a media element), layout/algorithms/g5/m/ (RenderFragmentedFlowLayout.cpp, RenderFragmentContainerLayout.cpp, RenderFragmentContainerSetLayout.cpp, RenderMultiColumnFlowLayout.cpp, RenderMultiColumnSetLayout.cpp: the flow's layout and logical sizes, forced fragment breaks, column balancing, page break and shortage bookkeeping, overflow into fragments) and layout/algorithms/g5/q/RenderLayerScrollableAreaLayout.cpp (scroll dimensions and origin, scrollbar presence and steps, positioning the overflow controls), reached through the typed `RenderReplacedLayoutClient` (17 operations), `RenderFragmentLayoutClient` (18) and `RenderLayerScrollableAreaLayoutClient` (5) families (docs/cut/g5/eqm-results.md). RenderVTTCue is classified boxlayout as a whole file because it is configured out (STUBS.md "G5 E, M and Q"). All of this still compiles into the engine, not into this crate.
## Status, 2026-12-22 (package g5-svg-res)

The layout half of the SVG resources and SVG text is in layout/algorithms/g5/svg-res/. RenderSVGTextLayout.cpp has the text layout (collecting and checking the layout attributes, the per-character layout, the character boxes, the child boxes and the root box, the value list reordering, position and overflow, and the upkeep of the attributes when the text subtree changes), reached through `SVGTextLayoutClient` (5 operations). The resource files (RenderSVGResourceContainerLayout.cpp, RenderSVGResourceMarkerLayout.cpp, RenderSVGGradientStopLayout.cpp, the two legacy container and marker files and SVGResourcesLayout.cpp) lay out resource containers, markers and their viewports and the resources of a different SVG root, reached through `SVGResourceLayoutClient` (8 operations) (docs/cut/g5/svg-res-results.md). The SVG text layout helpers (SVGTextMetricsBuilder, SVGTextLayoutAttributesBuilder, SVGTextLayoutEngine with Baseline and Spacing, SVGTextChunk, SVGTextChunkBuilder) are classified boxlayout as whole files; they are still listed in G5-native-rendertree.sources, a handoff to R. All of this still compiles into the engine, not into this crate, and RenderSVGText still owns its layout attribute builder as a member (STUBS.md "G5 S1B, S2B and S1C").


## Status, 2026-12-22 (package g5-svg-geo)

The layout of the modern and legacy SVG geometry and container renderers is in layout/algorithms/g5/svg-geo/ (14 renderer files, `SVGRenderSupport::layoutChildren` and its helpers, the whole of SVGContainerLayout, and the family; 1912 lines): root and viewport sizing, replaced width and height, foreignObject sizing, image viewport, container and child layout. It is reached through the typed `SvgGeometryLayoutClient` family (26 operations, both engines) (docs/cut/g5/svg-geo-results.md). Geometry queries and the bounding box computation stay in rendertree. All of this still compiles into the engine, not into this crate (STUBS.md "G5 S1A and S2A").

## Status, 2026-12-22 (package g5-modern)

Families L1, L2, L3 and I2 are split as one package (docs/cut/g5/modern-results.md). The layout bodies of `LayoutIntegration::LineLayout` (building the layout boxes, layout with the inline formatting context, intrinsic widths, damage after tree, text and style changes, pagination, overflow, teardown) are in layout/algorithms/g5/modern/LineLayoutLayout.cpp; the legacy line builder and the overflow of legacy inline boxes are in LegacyLineLayoutLayout.cpp and LegacyInlineFlowBoxLayout.cpp next to it. Tree code reaches five of them through `LineLayoutLayoutClient`; all others are called by layout code only. The 256 inventory files are classified in docs/cut/g5/modern-stages.tsv: 214 boxlayout (every file of L1 and L2 as a whole), 50 rendertree (the published line model and the inline iterators), 2 paint. Where this plan says `paint/g5/l3/`, the directory is now `paint/g5/modern/`. Part 3 of this plan (the lines a tree reads as a published snapshot, the rest as a layout attachment) is still open: `LineLayout` holds layout state and the block owns it (STUBS.md "G5 modern").

## Status, 2026-12-22 (package boxlayout-2): the crate, second part

**In the whole engine.** Flex, grid, tables, columns, positioned and replaced elements are laid out by the renderer code, whose layout halves are in `layout/algorithms/g5/` (families F, G, T, M, E and the block families). The engine job now runs the WPT area "Flex, grid, tables, columns and positioning" (`css-flexbox`, `css-grid`, `css-tables`, `css-multicol`, `css-position`: 2,317 of 3,190 tests pass in the baseline) and the LayoutTests directories `fast/flexbox`, `fast/css-grid-layout`, `fast/table`, `fast/multicol` and `fast/replaced` (233 of 277 comparisons), with no regression elsewhere.

**Without a render tree** (`margen-build boxlayout`: 68 tests). The box builder now builds tables (the wrapper and table boxes, one column group, the row groups with the header first and the footer last, rows, cells with their spans, the anonymous table boxes, and the missing cells), absolute and fixed positioning, `<canvas>`, `<iframe>` and `<img>` with both sizes given. The layout core's table formatting context needed fixes to run (STUBS.md, "boxlayout, part 2"); absolutely positioned boxes inside absolutely positioned boxes are now laid out, and percentage `top` and `bottom` resolve against the containing block's height. `Layout::client_rects` and `Layout::element_metrics` give the geometry elements report to script, computed as `Element` computes it. Flex, grid, columns, table captions and inline tables are still reported as unsupported. The decisions are in [DECISIONS.md](../DECISIONS.md), "boxlayout part 2".

**Not done by this package, and queued.** The brief asked for this scope to work on the real engine through the `Window`; that is met only in the whole engine's renderer path, not through the crate. Three follow-ups remain:

1. ~~The `Window` drives this crate. `margen::Window` refuses `Engine::Layout` today, and `Element.getBoundingClientRect()`, `offsetTop` and the rest ask the render layer's `DocumentLayoutQueries`, which only the render tree answers. The change is in `crates/margen` (build the layout engine and hand the geometry to the window) and `crates/domtree` (a way for a layout crate to answer those queries for a document without a render tree); then the `cssom_view` glue builds in this crate. `Layout::client_rects` and `Layout::element_metrics` are the answers it would return.~~ Done 2026-12-22: a layout crate registers with `domtree::geometry`, which lays a document out when script asks for geometry and keeps the layout while the tree and the styles stay the same; `crates/margen/src/layout.rs` connects this crate to it, and this crate builds the `cssom_view` group. What the window still refuses is in [STUBS.md](../STUBS.md), "The Layout engine on the Window".
2. Flex, grid and columns in the crate: the layout halves of the F, G, T and M families and the algorithm-only files move into the crate once `rendertree` builds its renderers on its own (part 4 above; the crate holds them since 2026-12-22 but compiles only the stage contract); the flex formatting context moves here once its renderer includes are cut.
3. Table captions, inline tables, images whose size comes from the file, sticky positioning and scrolling, each a row in [STUBS.md](../STUBS.md), "boxlayout, part 2".

## Status, 2026-12-24 (package boxlayout-3): the renderers' layout

Parts 2 to 6 of this plan, as far as they can go without the style composer and a painter. The layout halves of all renderer families, `LayoutIntegration`, the grid and table algorithms, `Verification.cpp`, the layout tree builder, `rendering/shapes/`, the frame view's layout and the SVG text layout are in the crate (172 files moved, unchanged in the move), and the crate's own build compiles all of them. `boxlayout::TreeLayout` builds the render tree of a document and lays it out; `TreeLayout::update` brings both up to date after a change. The decisions are in [DECISIONS.md](../DECISIONS.md), "boxlayout lays out the render tree with the renderers' own layout code".

**What the layout halves needed that was not in `rendertree` or below it**, by cause:

| Cause | Where | What was done |
|---|---|---|
| Files only layout uses, in `rendering/` | The table layouts, grid track sizing and baselines, masonry, line clamp, text box trimming, block step sizing, the layout scope and state, the SVG text layout and container layout | Moved to this crate |
| The painting theme's sizes | Menu lists, buttons, progress bars, meters, check boxes, sliders, file upload controls, attachments, and the shadow trees of controls | `RenderTreeTheme` in `rendertree` has the numbers; `RenderTheme` overrides it in the whole engine |
| The compositor | Layer positions, scrollable areas, the frame view | `LayerTreeCompositor` and `LayerBacking`, interfaces of `rendertree` |
| Pixels of an image | `shape-outside` | An operation of the painting stage. Without a painter such a document is reported as unsupported |
| What a page answers to its view | The size of the document, scrollbar controllers, the end of a layout | `rendertree`'s `StandaloneFrameView` and its host |
| Operations of the painter that a finished layout calls | Repainting, outlines, the drawing overflow of controls, clip rectangles of masks, the outline of SVG strokes | A tree that never had a painter does nothing, or takes an estimate |
| Includes left over from before the families were split | About 40 files | Removed |

**What is tested.** `tests/render_trees.rs` lays out pages of WebKit's `fast/flexbox`, `fast/css-grid-layout`, `fast/table`, `fast/multicol` and `fast/replaced` and compares them with what the whole engine makes of the same pages; it also changes each page five times and compares the updated layout with a new one, or with the whole engine's in the five pages where WebKit's own result depends on the layout before. Every other test of the crate lays out its document with and without a render tree and compares all geometry.

**Next.**

1. ~~The `Window` uses `TreeLayout` for its `Layout` engine.~~ Done 2026-12-24 (below).
2. ~~A tree kept up to date by `stylecompose` instead of `RenderTree::update`, laid out here.~~ Done 2026-12-24 (below).
3. `boxpaint` and the examples read a `TreeLayout`; then `layout()` and `RendererFreeDocumentLayout` can go.
4. The layout and compositing of a page that scrolls: a frame view for the crates with scrollbars and scroll positions.

## Status, 2026-12-24 (package window-treelayout): the style composer, and the Window

`TreeLayout` keeps its tree with `stylecompose::Composer`, so size container queries and anchor positioning work and an update styles only what changed. The `Window` keeps a `TreeLayout` for as long as it is open; `layout()` is not in its path any more. The decisions are in [DECISIONS.md](../DECISIONS.md), "the Window lays out a render tree that stays up to date"; the limits are in [STUBS.md](../STUBS.md), "The Layout engine on the Window" and "boxlayout, part 3".

**What still uses `layout()`:** [`examples/html-to-png`](../../examples/html-to-png/README.md) and the example of [`boxpaint`](../../crates/boxpaint/README.md), which paint from its boxes; two programs of the docs site (`docs/site/programs/rust/src/bin/home-size.rs` and `layout-crate.rs`); and this crate's own tests, which compare it with `TreeLayout`. It goes when the two painting examples read a `TreeLayout` or use `paintcompose`.
