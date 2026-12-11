# G5 B2: box-model, border values and shared geometry

Author: GPT-6.1 Sol (Codex). Branch `g5-b2`, initial base `9add9417`.

## Extraction

The seven owned existing files retain their public signatures. RenderBoxModelObject has six typed layout operations (relative positioning; three percentage-height detection overloads; used image sizing; out-of-flow list maintenance) and six typed paint operations (decode mode, interpolation quality, text-fill mask, fixed-background coordinate choice, accelerated-animation query and paint-cache cleanup). The original member bodies execute in their corresponding stage; lower members forward through revocable P0 handles. No renderer field, size or virtual slot changes.

BorderShape's seven nonvirtual GraphicsContext operations execute in `BorderShapePaint.cpp`. Geometry, snapping, path construction, open-edge radii, corner curvature, containment and inflation remain in the value TU. BorderEdge keeps widths, double-border stripe calculations, colors and obscuration facts; its unnecessary RenderObject include is removed. No body is duplicated. The initial renderer TU went from 969 to 665 lines; 11 member implementations plus the percentage/ratio/assertion helpers moved to the two stage TUs. BorderShape moved 7 drawing members (108 lines).

The lower state audit covers both constructors, the empty destructor, every virtual override, the protected pure geometry virtual, all inline border/padding/margin/writing-mode accessors, first-letter weak storage and the service-handle cache. Constructors only initialize the lower base and flags. The destructor releases no concrete upper state. The first-letter weak map cannot retain a renderer. The stage cache holds weak service references and typed revocable slots, and re-resolves the renderer's context after rebinding. It never owns a renderer. Paint cache removal stays before base destruction and is also applied on explicit service/renderer detach; ImageQualityController::removeObject is idempotent and stops its timer when the map empties.

See `b2-stages.tsv`, `owned/b2.txt`, `b2-wiring.txt` and the B2 deviations section of G5-design.md. The registrar is compiled directly into each integrated tool; neither lower stage references it. Plumbing is a complete separate function compiled only into `margen_g5_plumbing`.

## Shared files and owner handoffs

One mechanical handoff adds the plumbing function declaration/call to `Margen/g5_plumbing.cpp` (P0) and reconciles stale G5 metadata (P0 integrator): the G3 Z2 `HitTestRequestStyle.cpp/.h` rename (D), `RenderViewOf.h` and five editing declaration headers (G3). Existing mixed and upper stage classifications are preserved. No foreign implementation is edited. The separate P0b wiring commit contains only additive Sources.txt, Headers.cmake and Margen CMake entries; it contains no implementation.

All ordinary callers keep their signatures and therefore need no call-site rewrite. BorderShape graphics callers remain paint-owned, including bodies still mixed in other packages' renderers. B1's assertion-only sizing calls now originate in B2 boxlayout, satisfying its explicit B2 handoff.

## Remaining shared include boundaries

The initial per-package scan is **7 files / 60 pairs (B 34, L 26) / 7 mixed**. The first extracted scan is **10 native-stage files / 20 pairs (B 20, L 0, P 0, compose 0) / 0 mixed**. Both family headers, the state header, BorderEdge.h, BorderShape.h and RenderBoxModelObject.h have zero forbidden pairs. No lower B2 file directly includes a forbidden header. All surviving pairs are transitive and remain visible to the strict gate:

| Lower input | Shared path | Owner/handoff |
| --- | --- | --- |
| BorderEdge.cpp, BorderShape.cpp, RenderBoxModelObjectInlines.h | computed-style border/background image wrapper -> Style::Image -> Image -> ImageAdapter -> NativeImage | G4 P8 image contract; G6 image bridge. P8 files untouched. |
| RenderBoxModelObject.cpp, RenderBoxModelLayout.cpp | Document -> DocumentHost -> DragImage/TextIndicator -> ImageAdapter -> NativeImage | G1 interface owner / G6 image bridge |
| RenderBoxModelObject.cpp, RenderBoxModelLayout.cpp | LocalFrameViewBase (also via RenderBoxInlines) -> FrameView -> ScrollableArea -> ScrollbarTheme -> GraphicsContext/state/saver, ImageBufferFormat, Pattern/SkiaGPUTypes; LocalFrameViewBase -> PaintPhase | G5 V/Q shared view contracts; G6 scrollbar/graphics bridge. No B2 drawing body uses these types. |
| RenderBoxModelObject.cpp | RenderLayer -> GraphicsLayerEnums, PaintInfo -> EventRegion -> RegionContext | G5 H layer contract / G6 paint types |

`build/b2-include-chains.txt` records compiler `-H` paths. G4 P10 grid-placement files are untouched; B2 only reads the existing published grid-area sizes through B1's accessors. Shared bridges are required work for their owners, never gate exemptions.

## Verification

Baseline six-target build plus G5 plumbing: exit 0, 5,251 steps, 68 s, at 9add9417. Baseline G5 report (after mechanical inventory reconciliation): exit 0, globally RED because other source packages/native crates remain unfinished. Baseline G1 link/includes: zero violations. Baseline G2: css 0 seams / 4.19 MB, resload 0 seams / 2.68 MB, link GREEN.

| G5 stage | Before plain bytes | Before init-aware seams |
| --- | ---: | --- |
| rendertree | 12,666,990 | 1,027 (L 750, B 217, compose 59, P 1) |
| boxlayout | 6,458,726 | 78 (B 69, compose 8, P 1) |

Baseline all-package includes: 751 files, 5,162 pairs (B 3,377, compose 30, L 1,755), 463 mixed inputs. The original diagnostic roots report P 0 in core/layout; core backend 136 seams, core combined layout cut 284, modern-layout backend 3. Init-aware stage reports include additional ownership/initializer edges; these are distinct metrics.

Final build, parity, mutation, gate and merged-base evidence is recorded in the final merged-base section below. Golden lists, tolerances, harnesses and gate rules are unchanged.
## Complete original out-of-line body ownership

81 original definitions audited; 19 moved bodies match the original byte-for-byte after removing the Implementation suffix. Every remaining original definition stays lower; forwarding bodies and the destruction hook are explicitly changed. Header inline functions retain their original definitions.

| Original definition | Final stage | Body |
| --- | --- | --- |
| `void RenderBoxModelObject::styleWillChange(Style::Difference diff, const Style::ComputedStyle& newStyle)` | rendertree | unchanged body |
| `void RenderBoxModelObject::setSelectionState(HighlightState state)` | rendertree | unchanged body |
| `RenderBoxModelObject::RenderBoxModelObject(Type type, Element& element, Style::ComputedStyle&& style, OptionSet<TypeFlag> baseTypeFlags, TypeSpecificFlags typeSpecificFlags)` | rendertree | unchanged body |
| `RenderBoxModelObject::RenderBoxModelObject(Type type, Document& document, Style::ComputedStyle&& style, OptionSet<TypeFlag> baseTypeFlags, TypeSpecificFlags typeSpecificFlags)` | rendertree | unchanged body |
| `RenderBoxModelObject::~RenderBoxModelObject()` | rendertree | unchanged body |
| `void RenderBoxModelObject::willBeDestroyed()` | rendertree | lower forwarder/lifecycle or cache support |
| `bool RenderBoxModelObject::hasVisibleBoxDecorationStyle() const` | rendertree | unchanged body |
| `void RenderBoxModelObject::updateFromStyle()` | rendertree | unchanged body |
| `RenderBlock* RenderBoxModelObject::containingBlockForAutoHeightDetectionGeneric(const auto& logicalHeight) const` | boxlayout | unchanged body |
| `RenderBlock* RenderBoxModelObject::containingBlockForAutoHeightDetection(const Style::PreferredSize& logicalHeight) const` | boxlayout | unchanged body |
| `RenderBlock* RenderBoxModelObject::containingBlockForAutoHeightDetection(const Style::MinimumSize& logicalHeight) const` | boxlayout | unchanged body |
| `RenderBlock* RenderBoxModelObject::containingBlockForAutoHeightDetection(const Style::MaximumSize& logicalHeight) const` | boxlayout | unchanged body |
| `DecodingMode RenderBoxModelObject::decodingModeForImageDraw(const Image& image, const PaintInfo& paintInfo) const` | paint | unchanged body |
| `LayoutSize RenderBoxModelObject::relativePositionOffset() const` | boxlayout | unchanged body |
| `LayoutPoint RenderBoxModelObject::adjustedPositionRelativeToOffsetParent(const LayoutPoint& startPoint) const` | rendertree | unchanged body |
| `std::pair<const RenderBox&, const RenderLayer*> RenderBoxModelObject::enclosingClippingBoxForStickyPosition() const` | rendertree | unchanged body |
| `void RenderBoxModelObject::computeStickyPositionConstraints(StickyPositionViewportConstraints& constraints, const FloatRect& constrainingRect) const` | rendertree | unchanged body |
| `FloatRect RenderBoxModelObject::constrainingRectForStickyPosition() const` | rendertree | unchanged body |
| `LayoutSize RenderBoxModelObject::stickyPositionOffset() const` | rendertree | unchanged body |
| `LayoutSize RenderBoxModelObject::offsetForInFlowPosition() const` | rendertree | unchanged body |
| `LayoutUnit RenderBoxModelObject::offsetLeft() const` | rendertree | unchanged body |
| `LayoutUnit RenderBoxModelObject::offsetTop() const` | rendertree | unchanged body |
| `InterpolationQuality RenderBoxModelObject::chooseInterpolationQuality(GraphicsContext& context, Image& image, const void* layer, const LayoutSize& size) const` | paint | unchanged body |
| `void RenderBoxModelObject::paintMaskForTextFillBox(GraphicsContext& context, const FloatRect& paintRect, const InlineIterator::InlineBoxIterator& inlineBox, const LayoutRect& scrolledPaintRect)` | paint | unchanged body |
| `LayoutSize RenderBoxModelObject::calculateImageIntrinsicDimensions(Style::Image* image, const LayoutSize& positioningAreaSize, ScaleByUsedZoom scaleByUsedZoom) const` | boxlayout | unchanged body |
| `bool RenderBoxModelObject::fixedBackgroundPaintsInLocalCoordinates() const` | paint | unchanged body |
| `bool RenderBoxModelObject::borderObscuresBackgroundEdge(const FloatSize& contextScale) const` | rendertree | unchanged body |
| `bool RenderBoxModelObject::borderObscuresBackground() const` | rendertree | unchanged body |
| `BorderShape RenderBoxModelObject::borderShapeForContentClipping(const LayoutRect& borderBoxRect, RectEdges<bool> closedEdges) const` | rendertree | unchanged body |
| `LayoutUnit RenderBoxModelObject::containingBlockLogicalWidthForContent() const` | rendertree | unchanged body |
| `RenderTextFragment* RenderBoxModelObject::firstLetterRemainingText() const` | rendertree | unchanged body |
| `void RenderBoxModelObject::setFirstLetterRemainingText(RenderTextFragment& remainingText)` | rendertree | unchanged body |
| `void RenderBoxModelObject::clearFirstLetterRemainingText()` | rendertree | unchanged body |
| `void RenderBoxModelObject::mapAbsoluteToLocalPoint(OptionSet<MapCoordinatesMode> mode, TransformState& transformState) const` | rendertree | unchanged body |
| `bool RenderBoxModelObject::hasRunningAcceleratedAnimations() const` | paint | unchanged body |
| `void RenderBoxModelObject::applyTransform(TransformationMatrix&, const Style::ComputedStyle&, const FloatRect&, OptionSet<Style::TransformResolverOption>) const` | rendertree | unchanged body |
| `bool RenderBoxModelObject::requiresLayer() const` | rendertree | unchanged body |
| `void RenderBoxModelObject::removeOutOfFlowBoxesIfNeededOnStyleChange(RenderBlock& delegateBlock, const Style::ComputedStyle& oldStyle, const Style::ComputedStyle& newStyle)` | boxlayout | unchanged body |
| `BorderShape BorderShape::shapeForBorderRect(const Style::ComputedStyle& style, const LayoutRect& borderRect, RectEdges<bool> closedEdges)` | rendertree | unchanged body |
| `BorderShape BorderShape::shapeForBorderRect(const Style::ComputedStyle& style, const LayoutRect& borderRect, const RectEdges<LayoutUnit>& overrideBorderWidths, RectEdges<bool> closedEdges)` | rendertree | unchanged body |
| `BorderShape BorderShape::shapeForOffsetRect(const Style::ComputedStyle& style, const LayoutRect& borderRect, const LayoutRect& offsetRect, const RectEdges<LayoutUnit>& edgeWidths, RectEdges<bool> closedEdges)` | rendertree | unchanged body |
| `BorderShape::BorderShape(const LayoutRect& borderRect, const RectEdges<LayoutUnit>& borderWidths)` | rendertree | unchanged body |
| `BorderShape::BorderShape(const LayoutRect& borderRect, const RectEdges<LayoutUnit>& borderWidths, const LayoutRoundedRectRadii& radii)` | rendertree | unchanged body |
| `BorderShape::BorderShape(const LayoutRect& borderRect, const RectEdges<LayoutUnit>& borderWidths, const LayoutRoundedRectRadii& radii, const RectCorners<float>& cornerCurvatures)` | rendertree | unchanged body |
| `BorderShape BorderShape::shapeWithBorderWidths(const RectEdges<LayoutUnit>& borderWidths) const` | rendertree | unchanged body |
| `LayoutRoundedRect BorderShape::deprecatedRoundedRect() const` | rendertree | unchanged body |
| `LayoutRoundedRect BorderShape::deprecatedInnerRoundedRect() const` | rendertree | unchanged body |
| `FloatRoundedRect BorderShape::deprecatedPixelSnappedRoundedRect(float deviceScaleFactor) const` | rendertree | unchanged body |
| `FloatRoundedRect BorderShape::deprecatedPixelSnappedInnerRoundedRect(float deviceScaleFactor) const` | rendertree | unchanged body |
| `FloatRect BorderShape::snappedOuterRect(float deviceScaleFactor) const` | rendertree | unchanged body |
| `FloatRect BorderShape::snappedInnerRect(float deviceScaleFactor) const` | rendertree | unchanged body |
| `bool BorderShape::innerShapeContains(const LayoutRect& rect) const` | rendertree | unchanged body |
| `bool BorderShape::outerShapeContains(const LayoutRect& rect) const` | rendertree | unchanged body |
| `bool BorderShape::allCornersClippedOut(const LayoutRect& rect) const` | rendertree | unchanged body |
| `bool BorderShape::outerShapeIsRectangular() const` | rendertree | unchanged body |
| `bool BorderShape::innerShapeIsRectangular() const` | rendertree | unchanged body |
| `void BorderShape::move(LayoutSize offset)` | rendertree | unchanged body |
| `void BorderShape::inflate(LayoutUnit amount)` | rendertree | unchanged body |
| `bool BorderShape::hasNonRoundCornerShape() const` | rendertree | unchanged body |
| `Path BorderShape::pathForOuterRoundedRect(const FloatRoundedRect& outerSnapped) const` | rendertree | unchanged body |
| `Path BorderShape::pathForInnerRoundedRect(const FloatRoundedRect& innerSnapped) const` | rendertree | unchanged body |
| `Path BorderShape::pathForOuterCornerShape(const FloatRoundedRect& outerSnapped) const` | rendertree | unchanged body |
| `Path BorderShape::pathForInnerCornerShape(const FloatRoundedRect& outerSnapped, const FloatRoundedRect& innerSnapped) const` | rendertree | unchanged body |
| `Path BorderShape::pathForOuterShape(float deviceScaleFactor) const` | rendertree | unchanged body |
| `Path BorderShape::pathForInnerShape(float deviceScaleFactor) const` | rendertree | unchanged body |
| `void BorderShape::addOuterShapeToPath(Path& path, float deviceScaleFactor) const` | rendertree | unchanged body |
| `void BorderShape::addInnerShapeToPath(Path& path, float deviceScaleFactor) const` | rendertree | unchanged body |
| `Path BorderShape::pathForBorderArea(float deviceScaleFactor) const` | rendertree | unchanged body |
| `void BorderShape::clipToOuterShape(GraphicsContext& context, float deviceScaleFactor) const` | paint | unchanged body |
| `void BorderShape::clipToInnerShape(GraphicsContext& context, float deviceScaleFactor) const` | paint | unchanged body |
| `void BorderShape::clipOutOuterShape(GraphicsContext& context, float deviceScaleFactor) const` | paint | unchanged body |
| `void BorderShape::clipOutInnerShape(GraphicsContext& context, float deviceScaleFactor) const` | paint | unchanged body |
| `void BorderShape::fillOuterShape(GraphicsContext& context, const Color& color, float deviceScaleFactor) const` | paint | unchanged body |
| `void BorderShape::fillInnerShape(GraphicsContext& context, const Color& color, float deviceScaleFactor) const` | paint | unchanged body |
| `void BorderShape::fillRectWithInnerHoleShape(GraphicsContext& context, const LayoutRect& outerRect, const Color& color, float deviceScaleFactor) const` | paint | unchanged body |
| `FloatRoundedRect BorderShape::snappedInnerEdgeRectForPainting(float deviceScaleFactor) const` | rendertree | unchanged body |
| `LayoutRoundedRect BorderShape::computeInnerEdgeRoundedRect(const LayoutRoundedRect& borderRoundedRect, const RectEdges<LayoutUnit>& borderWidths)` | rendertree | unchanged body |
| `BorderEdge::BorderEdge(float edgeWidth, Color edgeColor, BorderStyle edgeStyle, bool edgeIsTransparent, bool edgeIsPresent, float devicePixelRatio)` | rendertree | unchanged body |
| `bool BorderEdge::obscuresBackgroundEdge(float scale) const` | rendertree | unchanged body |
| `bool BorderEdge::obscuresBackground() const` | rendertree | unchanged body |
| `void BorderEdge::getDoubleBorderStripeWidths(LayoutUnit& outerWidth, LayoutUnit& innerWidth) const` | rendertree | unchanged body |

## P8-base verification checkpoint (superseded by P10 below)

The before tree is **origin/rust-workspace `38cd8c355b726c25647ee120372e709b0d8a5c41`**, merged by `8bcd782d`; after is implementation head `70589aff` plus the documentation-only completion commit. A fresh fetch/merge before final verification reported already up to date; P10 #64 was not present. The before build temporarily reversed only the B2 delta in this worktree, applied the same stale-inventory reconciliation needed to measure the merged base, and restored the implementation with an EXIT trap. Its counts.json records the enclosing merge HEAD, not a separate baseline commit. No other package's implementation was removed. These measurements supersede the initial-base numbers above and isolate B2 from the P8 merge.

| Stage | Before plain bytes | After plain bytes | Before init-aware seams (P/B/L/compose) | After init-aware seams (P/B/L/compose) |
| --- | ---: | ---: | --- | --- |
| rendertree | 12,671,727 | 12,654,503 | 1,028 (1/217/751/59) | 979 (1/204/715/59) |
| boxlayout | 6,458,726 | 6,455,456 | 78 (1/69/0/8) | 78 (1/69/0/8) |

Init-aware bytes: rendertree 21,846,929 -> 21,831,666; boxlayout 21,959,492 -> 21,944,229. Original diagnostic roots retain P=0 in core/layout; core backend=136, combined layout-cut=284 -> 243, modern-layout backend=3. Root matches remain core 4 and layout 5. G5 report-only exits 0 with valid complete inputs; the strict global gate remains **RED**, with unfinished package cuts and native extraction still required. No gate exceptions were added.

B2 includes: **7 files / 59 pairs (B32/L26/compose1), 7 mixed -> 10 native-stage inputs / 19 pairs (B18/compose1), 0 mixed**. All-package pairs: 5,141 -> 5,101; mixed inputs 463 -> 456. Eight B2 inputs have zero pairs, including both family/state headers and all BorderEdge/BorderShape inputs. The remaining exact per-TU counts are:

| Input | B | compose | Shared owner |
| --- | ---: | ---: | --- |
| rendering/RenderBoxModelObject.cpp | 11 | 0 | G5 V/Q/H view/layer contracts; G6 graphics/image types; G3 ED VisiblePosition declaration |
| layout/algorithms/g5/b2/RenderBoxModelLayout.cpp | 7 | 1 | G5 V/Q view facts; G6 graphics/image bridge; G4 P8/G5 R used image sizing |

The render TU's transitive headers are GraphicsContext, GraphicsContextState, GraphicsContextStateSaver, GraphicsLayerEnums, ImageBufferFormat, NativeImage, SkiaGPUTypes, PaintInfo, PaintPhase, RegionContext and rendering/editing/VisiblePosition. The layout TU reaches GraphicsContext, GraphicsContextState, GraphicsContextStateSaver, ImageBufferFormat, NativeImage, SkiaGPUTypes and PaintPhase, plus its direct StyleImageRenderer sizing bridge. Earlier include-chain inventory above describes the initial base; the final list here is authoritative. Four separately compiled lower objects have **zero direct references to B2 concrete upper implementations**; the layout object explicitly reports the P8 computeIntrinsicDimensions shared bridge. P8 behavior is preserved, not replaced with raw intrinsic metadata.

All six changed production TUs compiled individually. llvm-size text/data/bss totals for separate package objects: lower 50,481 bytes, layout 8,708 bytes, paint 10,875 bytes; these include headers/template instantiations and are not unique linked closure sizes. Independent crate binaries and isolation sizes belong to N1/N2 after the shared closures are cut; B2 does not claim native extraction is complete.

Final verification logs are under build/b2-final/ (the implementation/mutation evidence is also retained under build/b2-resume-after/):

- Six targets margen_render, margen_reftest, margen_features, margen_snapshot, margen_drive and margen_smoke, plus margen_g5_plumbing: exit 0. The final build reports `ninja: no work to do.` and `build finished in 1s`; the preceding implementation build compiled B2 TUs and linked all seven executables in 13 steps / 41s.
- All plumbing from check-quick passes, including P8; the unfiltered G5 executable also reports `G5 B2 plumbing GREEN: positioning, border/padding/radii, paint dispatch, detach/rebind and cleanup`.
- Mutation demonstration: temporarily changed renderer-specific context lookup to document lookup. The distinctive assertion `box->relativePositionOffset() == LayoutSize(137, 251)` failed with exit 1. Restored the source, rebuilt plumbing and all six tools, and passed again. Mutation-check wrapper exit 0; no mutation remains in git.
- check-quick: ratchet GREEN, golden 480 / current 484 / lost 0. check-full: ratchet GREEN, golden 14,876 / current 14,982 / lost 0, across 18,120 selected tests. Full parity includes borders, box-model, outline and box-shadow tests. F01-F28 and F29 PASS, 29/29 with 0 lost. Golden lists, tolerances, harness and gate scripts have no diff against the merged base.
- G1 before/after: 0 PAGE seams in dom/style/render/css; link GREEN, include violations 0 (268 -> 269 lower objects); existing G2-boundary pairs stay 7 into 2 headers. G2 before/after: css 0 seams / 4.19 MB, resload 0 seams / 2.68 MB, link GREEN, 0/425 include violations. No regression.
- Vendored snapshot freshness and its fail-closed self-test pass in check-quick. svgdom was regenerated with the prescribed vendor command in separate commits; no other snapshot needs regeneration.

P0b commit `60acec82` adds build/header wiring only and contains no implementation. Mechanical caller/inventory handoff `7272a86a` names P0/D/G3 owners; no ordinary public caller rewrite was needed. Derived SVG provenance regeneration `35ba2f66` retains G3 ownership. Remaining bridge work is assigned above, with no B3, P8 or P10 source edits.

## Final P10 merged-base verification (authoritative B2-only result)

Before = merged rust-workspace `22e0a4fdf45550f511c245f03ef228d5ee974a07` (P10 #64 included by `df300fcd`); after = implementation `4e3e9f1968d5d7f1cbae31c61e5f560f5e4d2a64` plus this documentation-only report commit. This supersedes the earlier P8 checkpoint. The final merge retained both packages' source/build/plumbing additions; the sole conflict was generated svgdom provenance counts. The prescribed svgdom regeneration is separate commit `4e3e9f19`. P10's published grid-area accessors still satisfy B2; no P10 or B3 source was edited by B2.

The before run reversed only B2 against the pinned merged base, retained the same mechanical G3/D inventory reconciliation needed for complete gate input, and restored the full implementation with an EXIT trap. Before JSON HEAD names the enclosing B2 head; the built source is the reconstructed merged base. Later origin updates cannot alter this pinned comparison.

| Stage | Before plain bytes | After plain bytes | Before seams (P/B/L/compose) | After seams (P/B/L/compose) |
| --- | ---: | ---: | --- | --- |
| rendertree | 12,673,017 | 12,655,793 | 1,028 (1/217/751/59) | 979 (1/204/715/59) |
| boxlayout | 6,456,796 | 6,453,526 | 78 (1/69/0/8) | 78 (1/69/0/8) |

Init-aware / after-cut bytes:
- rendertree: init-aware 21,846,101 -> 21,830,838; after-cut 11,238,506 -> 10,751,857.
- boxlayout: init-aware 21,958,664 -> 21,943,401; after-cut 5,999,139 -> 5,995,869.

B2 includes: 7 inputs / 59 pairs {'B': 32, 'L': 26, 'compose': 1} / 7 mixed -> 10 inputs / 19 pairs {'B': 18, 'compose': 1} / 0 mixed. Full per-TU counts:

| Input | Before pairs | After pairs |
| --- | ---: | ---: |
| layout/algorithms/g5/b2/RenderBoxModelLayout.cpp | new | 8 |
| rendering/BorderEdge.cpp | 0 | 0 |
| rendering/BorderEdge.h | 0 | 0 |
| rendering/BorderShape.cpp | 6 | 0 |
| rendering/BorderShape.h | 0 | 0 |
| rendering/RenderBoxModelObject.cpp | 53 | 11 |
| rendering/RenderBoxModelObject.h | 0 | 0 |
| rendering/RenderBoxModelObjectInlines.h | 0 | 0 |
| rendering/stage/b2/RenderBoxModelStageClients.h | new | 0 |
| rendering/stage/b2/RenderBoxModelStageState.h | new | 0 |

Final surviving include pairs (shared owner assignments remain the G1 interface owner, G3 ED, G4 P8/G5 R, G5 V/Q/H and G6 bridges listed above; these are required cuts, never exemptions):
- layout/algorithms/g5/b2/RenderBoxModelLayout.cpp: platform/graphics/GraphicsContext.h (B); platform/graphics/GraphicsContextState.h (B); platform/graphics/GraphicsContextStateSaver.h (B); platform/graphics/ImageBufferFormat.h (B); platform/graphics/NativeImage.h (B); platform/graphics/skia/SkiaGPUTypes.h (B); rendering/PaintPhase.h (B); stylecompose/StyleImageRenderer.h (compose)
- rendering/RenderBoxModelObject.cpp: platform/graphics/GraphicsContext.h (B); platform/graphics/GraphicsContextState.h (B); platform/graphics/GraphicsContextStateSaver.h (B); platform/graphics/GraphicsLayerEnums.h (B); platform/graphics/ImageBufferFormat.h (B); platform/graphics/NativeImage.h (B); platform/graphics/skia/SkiaGPUTypes.h (B); rendering/PaintInfo.h (B); rendering/PaintPhase.h (B); rendering/RegionContext.h (B); rendering/editing/VisiblePosition.h (B)

The strict global G5 gate remains RED for unfinished package/shared cuts and native extraction. Both report-only runs exit 0 with complete valid input; B2 does not claim independent rendertree/boxlayout crates are finished. Exact final diagnostics:

```text
G5 rendertree: 12655793 plain bytes; 21830838 init-aware bytes; 979 init-aware seams {'L': 715, 'B': 204, 'compose': 59, 'P': 1}; native not extracted
G5 boxlayout: 6453526 plain bytes; 21943401 init-aware bytes; 78 init-aware seams {'B': 69, 'compose': 8, 'P': 1}; native not extracted
G5 original diagnostics: {"core-backend": {"after_cut_mb": 12.05, "seams": 136}, "core-layoutcut": {"after_cut_mb": 10.91, "seams": 243}, "core-page": {"after_cut_mb": 12.66, "seams": 0}, "core-plain": {"plain_mb": 12.66, "root_matches": 4}, "layout-backend": {"after_cut_mb": 2.33, "seams": 3}, "layout-page": {"after_cut_mb": 2.34, "seams": 0}, "layout-plain": {"plain_mb": 2.34, "root_matches": 5}}
G5 per-TU includes: 754 files; 5092 forbidden file/header pairs; {'B': 3328, 'compose': 35, 'L': 1729}; 456 mixed inventory inputs
G5 gate: RED (measured unfinished cuts)
```

All six production TUs compiled individually. Object audit:

```text
COMPILED rendering/BorderEdge.cpp
COMPILED rendering/BorderShape.cpp
COMPILED rendering/RenderBoxModelObject.cpp
COMPILED layout/algorithms/g5/b2/RenderBoxModelLayout.cpp
COMPILED paint/g5/b2/RenderBoxModelPaint.cpp
COMPILED paint/g5/b2/BorderShapePaint.cpp
BorderEdge direct B2 upper implementation edges: 0
BorderShape direct B2 upper implementation edges: 0
RenderBoxModelObject direct B2 upper implementation edges: 0
RenderBoxModelLayout direct B2 upper implementation edges: 0
SHARED G4 P8 SIZING BRIDGE U WebCore::StyleCompose::StyleImageRenderer::computeIntrinsicDimensions(WebCore::RenderElement const*, float&, float&, WebCore::FloatSize&) const
```

All six Margen targets and G5 plumbing built; every quick-tier plumbing check, including P10, passed. Exact final build tail:

```text
[161/171] Building CXX object Source/Margen/CMakeFiles/margen_drive.dir/Engine.cpp.o
[162/171] Building CXX object Source/Margen/CMakeFiles/margen_drive.dir/snapshot/SnapshotCapture.cpp.o
[163/171] Building CXX object Source/WebCore/CMakeFiles/WebCore.dir/__/__/WebCore/DerivedSources/unified-sources/UnifiedSource-svg-14.cpp.o
[164/171] Linking CXX static library lib/libWebCore.a
[165/171] Linking CXX executable bin/margen_reftest
[166/171] Linking CXX executable bin/margen_smoke
[167/171] Linking CXX executable bin/margen_render
[168/171] Linking CXX executable bin/margen_g5_plumbing
[169/171] Linking CXX executable bin/margen_features
[170/171] Linking CXX executable bin/margen_snapshot
[171/171] Linking CXX executable bin/margen_drive
build finished in 10s
```

Unfiltered G5 plumbing:

```text
G5 B2 plumbing GREEN: positioning, border/padding/radii, paint dispatch, detach/rebind and cleanup
G5 plumbing GREEN: typed dispatch, per-tree state, missing capabilities, reentrancy, attachment ordering, weak lifetime, automatic integrated creation/teardown, integrated layout, layout attachment teardown orders, RenderElement stage families, frame-view stage families, RenderBox stage families
```

Quick/full ratchet and feature evidence:

```text
quick:
run 1/1: 585 tests in 5s: FAIL=101, PASS=484
golden: 480   current: 484   lost: 0   newly passing: 4
GREEN
--- full: 29 passing, 0 failing
golden: 29   current: 29   lost: 0   newly passing: 0
GREEN
QUICK TIER OK
full:
run 1/1: 18120 tests in 122s: FAIL=3138, PASS=14982
golden: 14876   current: 14982   lost: 0   newly passing: 106
GREEN
--- full: 29 passing, 0 failing
golden: 29   current: 29   lost: 0   newly passing: 0
GREEN
FULL TIER OK
```

F01-F28 and F29 PASS. Golden lists, tolerances, harnesses and gate scripts have no B2 diff. The stale manifest was deleted before testing. Strict G3 and vendored snapshot freshness pass inside quick. The earlier renderer-context mutation demonstration remains valid: distinctive offset (137,251) failed with exit 1 after the broken switch, and restoring/rebuilding passed; no mutation remains.

| Full-tier filename group (overlapping) | Selected | Passing | Golden lost |
| --- | ---: | ---: | ---: |
| borders | 773 | 732 | 0 |
| box-model | 133 | 119 | 0 |
| outline | 98 | 85 | 0 |
| box-shadow | 41 | 32 | 0 |

G1/G2 exact before/after summary:

```text
build/b2-p10-before:
G1 dom: 0 PAGE cuts (0 exempt AccessibilityRegionContext edges not counted); 117 STOP cuts {'CachedResourceHandleBase': 78, 'CachedImage': 5, 'CachedResource': 25, 'CachedCSSStyleSheet': 4, 'MemoryCache': 3, None: 2}
G1 style: 0 PAGE cuts (0 exempt AccessibilityRegionContext edges not counted); 105 STOP cuts {'CachedResourceHandleBase': 72, 'CachedImage': 4, None: 7, 'CachedResource': 20, 'CachedFont': 1, 'MemoryCache': 1}
G1 render: 0 PAGE cuts (9 exempt AccessibilityRegionContext edges not counted); 253 STOP cuts {'CachedResourceHandleBase': 145, 'CachedImage': 52, 'CachedResource': 39, 'MemoryCache': 5, None: 8, 'CachedCSSStyleSheet': 3, 'CachedFont': 1}
G1 css: 0 PAGE cuts (0 exempt AccessibilityRegionContext edges not counted); 0 STOP cuts {}
G1 link gate: GREEN
G1 includes: 270 lower-layer objects, 0 violations; G2 boundary: 7 pairs into 2 headers (reported for G2, not counted)
G2 css: 0 seams; 4.19 MB plain closure; 4.19 MB after cuts
G2 resload: 0 seams; 2.68 MB plain closure; 2.68 MB after cuts
G2 link gate: GREEN (css and resload zero-strict)
G2 includes: 0/425 files; 0 file/header violations; 0 distinct forbidden headers
build/b2-p10-after:
G1 dom: 0 PAGE cuts (0 exempt AccessibilityRegionContext edges not counted); 117 STOP cuts {'CachedResourceHandleBase': 78, 'CachedImage': 5, 'CachedResource': 25, 'CachedCSSStyleSheet': 4, 'MemoryCache': 3, None: 2}
G1 style: 0 PAGE cuts (0 exempt AccessibilityRegionContext edges not counted); 104 STOP cuts {'CachedResourceHandleBase': 72, 'CachedImage': 3, None: 7, 'CachedResource': 20, 'CachedFont': 1, 'MemoryCache': 1}
G1 render: 0 PAGE cuts (9 exempt AccessibilityRegionContext edges not counted); 253 STOP cuts {'CachedResourceHandleBase': 145, 'CachedImage': 52, 'CachedResource': 39, 'MemoryCache': 5, None: 8, 'CachedCSSStyleSheet': 3, 'CachedFont': 1}
G1 css: 0 PAGE cuts (0 exempt AccessibilityRegionContext edges not counted); 0 STOP cuts {}
G1 link gate: GREEN
G1 includes: 271 lower-layer objects, 0 violations; G2 boundary: 7 pairs into 2 headers (reported for G2, not counted)
G2 css: 0 seams; 4.19 MB plain closure; 4.19 MB after cuts
G2 resload: 0 seams; 2.68 MB plain closure; 2.68 MB after cuts
G2 link gate: GREEN (css and resload zero-strict)
G2 includes: 0/425 files; 0 file/header violations; 0 distinct forbidden headers
```

All required commands exit 0. Logs and JSON: build/b2-p10-before/, build/b2-p10-after/; initial merged build: build/b2-p10-build.log; mutation: build/b2-resume-mutation*. Source/body audit, lifecycle review, the P0b wiring-only disclosure, and owner handoffs above remain applicable.

Separate production object text/data/bss totals (includes template instantiations; not unique linked closure sizes): rendertree 50,481 bytes; boxlayout 8,708; paint 10,875. Independent native artifact sizes/isolation belong to N1/N2 after the shared cuts; B2 does not claim that extraction is complete.

All 15 plumbing/theme executables were also run unfiltered with exit 0, including G4 P7's integrated plumbing and lower standalone theme root (outside quick), plus P10. See build/b2-p10-after/all-plumbing.log.

## Fix round (PR #65 review, lead decisions L1-L4)

| Decision | Commit | Result |
| --- | --- | --- |
| L3 trim RenderBoxModelPaint.cpp includes | 49e3b686 | 30 unused includes dropped (RenderTreeBuilder, HTMLNames, iOS block, RenderFlexibleBox, ScrollingConstraints, AnchorPositionEvaluator, ...). Paint TU include closure before 1328 files / 16,651,591 bytes, after 1242 files / 15,874,540 bytes. |
| L1 observable willBeDestroyed | b852d59b | `RenderBoxModelPaintCounters` gained `destroyed` (only the willBeDestroyed forwarding) and `detached` (only the stage detach hook); the teardown check asserts on `destroyed`. |
| L2 plumbing coverage | b852d59b | Probes record the renderer and operands and answer distinctive values for the three auto-height lookups, out-of-flow removal, decoding mode, interpolation quality and text-fill mask; a recording GraphicsContext asserts the seven BorderShape drawing operations (plus the square-corner clip/clipOut/fill) and their operands; a context with no families checks the hasRunningAcceleratedAnimations() and out-of-flow fallbacks; the paint-service-detached fallback is asserted against the probe's true answer. |
| L4 deviations note | 4e98bc74 | G5-design.md B2 deviations: without a paint service hasRunningAcceleratedAnimations() is false (correct, no compositor); a compositor requires the paint service. |

Mutation evidence (temporary env-gated local mutations in RenderBoxModelObject.cpp and BorderShapePaint.cpp, built, run, then reverted with git checkout; none committed; log build/fix/mut-results.txt). Unmutated run: GREEN. Each mutation made the plumbing fail: 1 willBeDestroyed forwarding deleted (RenderBoxModelObject.cpp:203): `teardownAfter.destroyed > teardownBefore.destroyed`; 2/3/4 the Preferred/Minimum/Maximum auto-height lookup: its `== parentBlock/grandParentBlock/rootBlock` check; 5 out-of-flow removal skipped: `log.outOfFlow == 1`; 6 decoding mode bypassed: the integrated operations counter; 7 interpolation quality bypassed: the DoNotInterpolate check; 8 text-fill mask skipped: the recorded-operand check; 9 clipOutInnerShape using the outer rect: ops[3]; 10 fillOuterShape dropped: `ops.size() == 7`; 11 no-paint fallback returning true: `!box->hasRunningAcceleratedAnimations()`; 12 no-layout fallback demanding the required client: abort (exit 134).

Not covered: willBeDestroyed with no paint family installed. It needs a renderer destroyed while bound to an explicit context, which leaves the binding with a dangling renderer; the branch is the same null check that the no-family `hasRunningAcceleratedAnimations()` case exercises.

Verification after the fix round (logs build/fix/): six targets + margen_g5_plumbing exit 0; all plumbing executables exit 0 (all-plumbing.log); quick GREEN lost 0 (golden 480, current 484; full-feature 29/29); full GREEN lost 0 (golden 14876, current 14982); G5 gate report-only exit 0 with unchanged numbers (rendertree 12,655,793 plain bytes / 979 seams; boxlayout 6,453,526 / 78).
