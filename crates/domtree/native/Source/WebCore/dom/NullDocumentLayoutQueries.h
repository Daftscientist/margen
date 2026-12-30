// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "CachedImage.h"
#include "CaretPositionFromPointOptions.h"
#include "DOMRect.h"
#include "DOMRectList.h"
#include "DocumentLayoutQueries.h"
#include "Element.h"
#include "ScrollIntoViewOptions.h"
#include "ScrollToOptions.h"
#include "SimpleRange.h"

namespace WebCore {

// What the DOM gets when it asks for geometry and nothing lays the document out: the answers a document without renderers
// gives (empty rectangles, zero sizes, no offset parent). A layout that has no render tree derives from this class and
// overrides the questions it can answer (Source/Margen/DocumentGeometry.cpp).
class NullDocumentLayoutQueries : public DocumentLayoutQueries {
public:
    bool resizeObservationSizes(Element&, LayoutSize& content, LayoutSize& logicalContent, LayoutSize& border) override { content = { }; logicalContent = { }; border = { }; return true; }
    LayoutPoint resizeObservationLocation(Element&) override { return { }; }
    void dumpResizeObservationTarget(WTF::TextStream&, Element&) override {  }
    bool isBlockRenderer(const Node&) override { return false; }
    bool isVisibleTextRenderer(const Node&) override { return false; }
    bool isReplacedRenderer(const Node&) override { return false; }
    FloatRect clippedOverflowRectForRepaint(const Node&) override { return { }; }
    Vector<FloatRect> markerRects(Node&, const SimpleRange&) override { return { }; }
    void updateMainFrameLayoutForMarkers(Document&) override {  }
    std::unique_ptr<DocumentMarkerFrame> markerFrame(Document&) override { return nullptr; }
    IntRect imageOverlayContainerRect(HTMLElement&) override { return { }; }

    int offsetLeft(Element&) override { return 0; }
    int offsetTop(Element&) override { return 0; }
    int offsetWidth(Element&) override { return 0; }
    int offsetHeight(Element&) override { return 0; }
    Element* offsetParent(Element&) override { return nullptr; }
    int clientLeft(Element&) override { return 0; }
    int clientTop(Element&) override { return 0; }
    int clientWidth(Element&) override { return 0; }
    int clientHeight(Element&) override { return 0; }
    int scrollLeft(Element&) override { return 0; }
    int scrollTop(Element&) override { return 0; }
    void setScrollLeft(Element&, int) override { }
    void setScrollTop(Element&, int) override { }
    int scrollWidth(Element&) override { return 0; }
    int scrollHeight(Element&) override { return 0; }
    double currentCSSZoom(Element&) override { return 1.0; }
    FloatRect boundingClientRect(Element&) override { return { }; }
    Ref<DOMRectList> clientRects(Element&) override { return DOMRectList::create(); }
    IntRect boundingBoxInRootViewCoordinates(const Element&) const override { return { }; }
    std::optional<FrameIdentifier> rootFrameID(const Document&) const override { return std::nullopt; }
    // Element::absoluteEventBounds's no-renderer path: both flags are cleared before the empty rect is returned.
    LayoutRect absoluteEventBounds(Element&, bool& boundsIncludeAllDescendantElements, bool& includesFixedPositionElements) override
    {
        boundsIncludeAllDescendantElements = false;
        includesFixedPositionElements = false;
        return { };
    }
    RefPtr<Node> nodeFromPoint(TreeScope&, const LayoutPoint&, LayoutPoint*, HitTestSource) override { return nullptr; }
    Vector<Ref<Element>> elementsFromPoint(TreeScope&, double, double, HitTestSource) override { return { }; }
    std::optional<BoundaryPoint> caretPositionFromPoint(Document&, const LayoutPoint&, HitTestSource) override { return std::nullopt; }
    Ref<DOMRectList> clientRects(const Range&) override { return DOMRectList::create(); }
    Ref<DOMRect> boundingClientRect(const Range&) override { return DOMRect::create(); }
    Ref<DOMRect> boundingClientRect(const SimpleRange&) override { return DOMRect::create(); }
    LayoutRect absoluteBoundingRect(Node&, bool* isReplaced) override
    {
        *isReplaced = false;
        return { };
    }
    MouseEventRelativeLocation mouseEventRelativeLocation(Node&, const DoublePoint&, float, const MouseEventRelativeLocation& defaults) override { return defaults; }
    FloatPoint absoluteToLocal(const Node&, const DoublePoint& absolutePoint, CoordinateTransforms) override { return FloatPoint { absolutePoint }; }
    FloatPoint localToAbsolute(const Node&, const FloatPoint& localPoint, CoordinateTransforms) override { return localPoint; }
    LayoutSize imageSizeForElement(const Element&, CachedImage& image, float multiplier) override { return image.imageSize({ }, multiplier); }
    LayoutSize unclampedIntrinsicImageSizeForElement(const Element&, CachedImage& image, float density) override { return image.unclampedImageSize({ }, 1.0f, CachedImage::IntrinsicSize, density); }
    std::optional<IntSize> contentBoxSizeAdjustedForZoom(const Element&) override { return std::nullopt; }
    std::optional<float> contentBoxWidth(const Element&) override { return std::nullopt; }
    LayoutSize absoluteOutlineSize(const Node&) override { return { }; }
    float usedZoom(const Node&) override { return 1; }
    Element* tableCellAbove(const Element&) override { return nullptr; }
    bool haveSameOutOfFlowAncestor(const Node&, const Node&) override { return true; }
    std::optional<IntSize> visibleViewSize(Document&) override { return std::nullopt; }
    void setViewScrollPosition(Document&, const IntPoint&) override { }
    bool frameViewNeedsLayout(const Document&) override { return false; }
    std::optional<ViewScrollGeometry> viewScrollGeometry(const Document&) override { return std::nullopt; }
    IntRect absoluteBoundingBoxRect(const Element&) override { return { }; }
    std::optional<StickyPosition> stickyPosition(const Element&, const Element*) override { return std::nullopt; }
    std::optional<unsigned> zoomAdjustedContentBoxWidth(Element&) override { return std::nullopt; }
    std::optional<unsigned> zoomAdjustedContentBoxHeight(Element&) override { return std::nullopt; }
    std::optional<SliderThumbPosition> sliderThumbPositionFromPoint(Element&, Element&, Element&, const LayoutPoint&) override { return std::nullopt; }
    std::optional<SpinButtonPointerHit> spinButtonPointerHit(Element&, const DoublePoint&) override { return std::nullopt; }
    float spinButtonDecorationWidth(Element&, float) override { return 0; }
    bool resetTextFieldInnerScrollOnBlur(Element&, Element&) override { return false; }
    std::optional<Vector<SoftLineBreakPosition>> softLineBreakPositions(Element&) override { return std::nullopt; }
    std::optional<String> renderedTextOfFirstText(Element&) override { return std::nullopt; }
    bool hasNonEmptyBorderBoxHeight(const Node&) override { return false; }
    std::optional<FloatSize> containingBlockBorderBoxOrigin(Element&) override { return std::nullopt; }
    void scrollIntoViewWithOptions(Element&, Variant<bool, ScrollIntoViewOptions>&&) override { }
    void scrollIntoViewAligned(Element&, bool) override { }
    void scrollIntoViewIfNeeded(Element&, bool) override { }
    void scrollIntoViewIfNotVisible(Element&, bool, AllowScrollingOverflowHidden) override { }
    void scrollBoxTo(Element&, const ScrollToOptions&, ScrollClamping, ScrollSnapPointSelectionMethod, std::optional<FloatSize>) override { }
    String innerTextOfContents(Element& element) override { return element.textContent(true); }
    IntRect boundsInRootViewSpace(Element&) override { return { }; }
    IntRect screenRect(const Element&) const override { return { }; }
};

} // namespace WebCore
