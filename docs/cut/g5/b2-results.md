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

Final build, parity, mutation, gate and merged-base evidence follows below once completed. Golden lists, tolerances, harnesses and gate rules are unchanged.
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
