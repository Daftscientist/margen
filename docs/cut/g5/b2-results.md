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

## Final merged-base verification (B2 only)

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
