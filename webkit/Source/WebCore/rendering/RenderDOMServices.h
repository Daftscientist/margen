// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/DOMRenderLayer.h>
#include <WebCore/DocumentExtension.h>
#include <WebCore/DocumentLayoutQueries.h>
#include <wtf/TZoneMalloc.h>

namespace WebCore {

// G3 D2/C6: the render extension of a document. D1 moves the members that belong to the render layer
// (RenderView, the pending render tree update) into it; until then it has no state.
class RenderDocumentExtension final : public DocumentExtension {
    WTF_MAKE_TZONE_ALLOCATED(RenderDocumentExtension);
};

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
    RendererHandle* rendererHandle(const Node&) final;
    void suspendWidgetHierarchyUpdates() final;
    void resumeWidgetHierarchyUpdates() final;
    DocumentLayoutQueries& layoutQueries(Document&) final;
    FormControlTheme& formControlTheme() final;
    void tearDownRenderers(Element&) final;
    void tearDownRenderersForShadowRootInsertion(Element&) final;
    void tearDownRenderersAfterSlotChange(Element& host) final;
    void tearDownRenderer(Text&) final;

    // DocumentLayoutQueries.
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

    // P0b (H1): defined in rendering/RenderTextControlDOMUpdates.cpp.
    std::optional<FrameIdentifier> rootFrameID(const Document&) final;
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
};

} // namespace WebCore
