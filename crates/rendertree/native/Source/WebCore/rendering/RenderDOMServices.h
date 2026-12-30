// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/DOMRenderLayer.h>
#include "RenderDocumentExtension.h"
#include <WebCore/DocumentLayoutQueries.h>
#include <wtf/TZoneMalloc.h>

namespace WebCore {

// G3 D1/D9/D10: the render layer as the DOM sees it. One object implements the layer, the layout queries and
// (through RenderTheme::singleton()) hands out the form-control theme. The layout query bodies are the bodies
// the DOM members run today after their updateLayout*() call (design 4.1, D9): the DOM member keeps its layout
// update and calls the operation, so each body here starts where that update ends. The DOM members' own bodies
// stay until their packages (N1, N2, D2, H1-H3) switch the callers and delete them (design D15).
class RenderDOMServices final : public DOMRenderLayer, public DocumentLayoutQueries {
public:
    static RenderDOMServices& singleton();

    // DOMRenderLayer.
    std::unique_ptr<DocumentExtension> createDocumentExtension(Document&) final;
    void suspendWidgetHierarchyUpdates() final;
    void resumeWidgetHierarchyUpdates() final;
    DocumentLayoutQueries& layoutQueries(Document&) final;
    FormControlTheme& formControlTheme() final;
    DOMSVGRenderLayer& svg() final;
    FormControlRendererOperations& formControlRenderers() final; // P0b (H2), defined in RenderFormControlDOMUpdates.cpp
    EditingLayoutQueries& editingLayout() final;
    // The editing layer that editingLayout() answers with; it lives as long as the process.
    static void setEditingLayout(EditingLayoutQueries&);
    void tearDownRenderers(Element&) final;
    void tearDownRenderersForShadowRootInsertion(Element&) final;
    void tearDownRenderersAfterSlotChange(Element& host) final;
    void tearDownRenderer(Text&) final;
    // P0b (H3), defined in rendering/RenderHTMLDOMUpdates.cpp.
    void updateOrderedListItemValues(const HTMLOListElement&) final;
    unsigned orderedListItemCount(const HTMLOListElement&) final;

    ExceptionOr<void> captureOldViewTransitionState(ViewTransition&) final;
    void activateViewTransition(ViewTransition&) final;
    void handleViewTransitionFrame(ViewTransition&) final;
    void clearViewTransition(ViewTransition&) final;
    bool viewTransitionDocumentElementIsCaptured(const ViewTransition&) final;

    bool updateIntersectionObservations(IntersectionObserver&, const BrowsingContext&) final;

    const OrderedHashSet<AtomString>& viewTransitionCapturedNames(const ViewTransition&) final;
    std::optional<ViewTransitionCapturedFacts> viewTransitionCapturedElementFacts(const ViewTransition&, const AtomString&) final;
    void resetImageLoaderAnimation(Element&) final;
    void updateImageLoaderRenderer(Element&, CachedImage*, bool imageComplete) final;
    bool imageLoaderContentIsVisible(const Element&) final;

    // DocumentLayoutQueries.
    bool resizeObservationSizes(Element& element, LayoutSize& content, LayoutSize& logicalContent, LayoutSize& border) final;
    LayoutPoint resizeObservationLocation(Element& element) final;
    void dumpResizeObservationTarget(WTF::TextStream& stream, Element& element) final;
    bool isBlockRenderer(const Node& node) final;
    bool isVisibleTextRenderer(const Node& node) final;
    bool isReplacedRenderer(const Node& node) final;
    FloatRect clippedOverflowRectForRepaint(const Node& node) final;
    Vector<FloatRect> markerRects(Node& node, const SimpleRange& range) final;
    void updateMainFrameLayoutForMarkers(Document& document) final;
    std::unique_ptr<DocumentMarkerFrame> markerFrame(Document&) final;
    IntRect imageOverlayContainerRect(HTMLElement&) final;

    int offsetLeft(Element&) final;
    int offsetTop(Element&) final;
    int offsetWidth(Element&) final;
    int offsetHeight(Element&) final;
    Element* offsetParent(Element&) final;
    int clientLeft(Element&) final;
    int clientTop(Element&) final;
    int clientWidth(Element&) final;
    int clientHeight(Element&) final;
    int scrollLeft(Element&) final;
    int scrollTop(Element&) final;
    void setScrollLeft(Element&, int) final;
    void setScrollTop(Element&, int) final;
    int scrollWidth(Element&) final;
    int scrollHeight(Element&) final;
    double currentCSSZoom(Element&) final;
    FloatRect boundingClientRect(Element&) final;
    Ref<DOMRectList> clientRects(Element&) final;
    IntRect boundingBoxInRootViewCoordinates(const Element&) const final;
    std::optional<FrameIdentifier> rootFrameID(const Document&) const final;
    LayoutRect absoluteEventBounds(Element&, bool& boundsIncludeAllDescendantElements, bool& includesFixedPositionElements) final;
    void scrollIntoViewWithOptions(Element&, Variant<bool, ScrollIntoViewOptions>&&) final;
    void scrollIntoViewAligned(Element&, bool alignToTop) final;
    void scrollIntoViewIfNeeded(Element&, bool centerIfNeeded) final;
    void scrollIntoViewIfNotVisible(Element&, bool centerIfNotVisible, AllowScrollingOverflowHidden) final;
    void scrollBoxTo(Element&, const ScrollToOptions&, ScrollClamping, ScrollSnapPointSelectionMethod, std::optional<FloatSize> originalScrollDelta) final;
    String innerTextOfContents(Element&) final;
    IntRect boundsInRootViewSpace(Element&) final;
    IntRect screenRect(const Element&) const final;
    RefPtr<Node> nodeFromPoint(TreeScope&, const LayoutPoint& clientPoint, LayoutPoint* localPoint, HitTestSource) final;
    Vector<Ref<Element>> elementsFromPoint(TreeScope&, double clientX, double clientY, HitTestSource) final;
    std::optional<BoundaryPoint> caretPositionFromPoint(Document&, const LayoutPoint& clientPoint, HitTestSource) final;
    Ref<DOMRectList> clientRects(const Range&) final;
    Ref<DOMRect> boundingClientRect(const Range&) final;
    Ref<DOMRect> boundingClientRect(const SimpleRange&) final;
    LayoutRect absoluteBoundingRect(Node&, bool* isReplaced) final;
    MouseEventRelativeLocation mouseEventRelativeLocation(Node& target, const DoublePoint& absoluteLocation, float documentToAbsoluteScaleFactor, const MouseEventRelativeLocation& defaults) final;
    FloatPoint absoluteToLocal(const Node&, const DoublePoint& absolutePoint, CoordinateTransforms) final;
    FloatPoint localToAbsolute(const Node&, const FloatPoint& localPoint, CoordinateTransforms) final;
    // P0b (H3), defined in rendering/RenderHTMLDOMUpdates.cpp.
    LayoutSize imageSizeForElement(const Element&, CachedImage&, float multiplier) final;
    LayoutSize unclampedIntrinsicImageSizeForElement(const Element&, CachedImage&, float density) final;
    std::optional<IntSize> contentBoxSizeAdjustedForZoom(const Element&) final;
    std::optional<float> contentBoxWidth(const Element&) final;
    LayoutSize absoluteOutlineSize(const Node&) final;
    float usedZoom(const Node&) final;
    std::optional<StickyPosition> stickyPosition(const Element&, const Element* scrollContainer) final;
    Element* tableCellAbove(const Element&) final;
    bool haveSameOutOfFlowAncestor(const Node& anchor, const Node& target) final;
    std::optional<IntSize> visibleViewSize(Document&) final;
    void setViewScrollPosition(Document&, const IntPoint&) final;
    bool frameViewNeedsLayout(const Document&) final;
    std::optional<ViewScrollGeometry> viewScrollGeometry(const Document&) final;

    // P0b (H1): defined in rendering/RenderTextControlDOMUpdates.cpp.
    IntRect absoluteBoundingBoxRect(const Element&) final;
    std::optional<unsigned> zoomAdjustedContentBoxWidth(Element&) final;
    std::optional<unsigned> zoomAdjustedContentBoxHeight(Element&) final;
    std::optional<SliderThumbPosition> sliderThumbPositionFromPoint(Element& input, Element& thumb, Element& track, const LayoutPoint& absolutePoint) final;
    std::optional<SpinButtonPointerHit> spinButtonPointerHit(Element& spinButton, const DoublePoint& absoluteLocation) final;
    float spinButtonDecorationWidth(Element& spinButton, float inputWidth) final;
    bool resetTextFieldInnerScrollOnBlur(Element& textField, Element& innerText) final;
    std::optional<Vector<SoftLineBreakPosition>> softLineBreakPositions(Element& innerText) final;
    std::optional<String> renderedTextOfFirstText(Element& textControl) final;
    bool hasNonEmptyBorderBoxHeight(const Node&) final;
    std::optional<FloatSize> containingBlockBorderBoxOrigin(Element&) final;

    RenderDOMServices() = default; // public for NeverDestroyed; use singleton()

private:
    friend void registerRenderLayer();

    // What answered before this layer was registered: the DOM's own layer for documents without a render tree.
    DOMRenderLayer* m_layerBefore { nullptr };
};

} // namespace WebCore
