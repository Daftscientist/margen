// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/BoundaryPoint.h>
#include <WebCore/DoublePoint.h>
#include <WebCore/FloatPoint.h>
#include <WebCore/FloatRect.h>
#include <WebCore/FloatSize.h>
#include <WebCore/IntPoint.h>
#include <WebCore/IntSize.h>
#include <WebCore/FrameIdentifier.h>
#include <WebCore/LayoutRect.h>
#include <WebCore/ScrollRectToVisibleOptions.h>
#include <WebCore/ScrollTypes.h>
#include <optional>
#include <memory>
#include <wtf/Forward.h>
#include <wtf/RefPtr.h>
#include <wtf/Variant.h>

namespace WebCore {

class CachedImage;
class Document;
class DOMRect;
class DOMRectList;
class Element;
class HTMLElement;
class FloatRect;
class IntRect;
class Node;
class Range;
class TreeScope;

struct ScrollIntoViewOptions;
struct SimpleRange;
struct ScrollToOptions;

enum class HitTestSource : bool;

// MapCoordinatesMode::UseTransforms or no mode, the two forms dom/html pass to RenderObject's coordinate mapping
// (the render-layer option set stays in rendering/RenderObjectEnums.h).
enum class CoordinateTransforms : bool { Ignore, Use };

// P0b (N2): the two target-relative coordinates of a mouse event (MouseRelatedEvent::m_offsetLocation and m_layerLocation).
struct MouseEventRelativeLocation {
    DoublePoint offset;
    LayoutPoint layer;
};

// A marker query keeps the same frame and view alive across the caller's layout update.
class DocumentMarkerFrame {
public:
    virtual ~DocumentMarkerFrame() = default;
    virtual bool isSubframe() const = 0;
    virtual IntRect clipRect() const = 0;
};

// P0b (H1): results of the form-control queries below.
struct SliderThumbPosition {
    LayoutUnit trackLength;
    LayoutUnit position;
    bool isVertical { false };
    bool isInlineFlipped { false };
};

struct SpinButtonPointerHit {
    bool isInsideBorderBox { false };
    bool isUpPart { false }; // the half of the button that increments, under the theme's InnerSpinButtonLayout
};

// Where a box with `position: sticky` may move, in the coordinates of the content of its scroll container, without the zoom taken
// out. An edge is one the box sticks to, with its distance (the inset) from that edge of the scroll container.
struct StickyPosition {
    // How far the box that was asked about is from where it would be if nothing stuck.
    FloatSize offset;
    bool anchorsTop { false };
    bool anchorsBottom { false };
    bool anchorsLeft { false };
    bool anchorsRight { false };
    FloatRect containingBlockRect;
    FloatRect stickyBoxRect; // without sticking
    float topOffset { 0 };
    float bottomOffset { 0 };
    float leftOffset { 0 };
    float rightOffset { 0 };
};

struct SoftLineBreakPosition {
    RefPtr<Node> node;
    unsigned offset { 0 };
};

// G3 D9: geometry, hit testing and scrolling that dom/html read from the render tree today. Each operation
// is the body the DOM member runs after its updateLayout*() call (which stays in the DOM member), moved, not
// rewritten (IR implements it over the render tree; N1, N2, D2, H1-H3 switch the callers). Signatures are
// the DOM members' with the receiver as first argument. With no render layer there is no geometry: zero
// sizes, empty rects, no hit.
class DocumentLayoutQueries {
public:
    // D2: observer and marker geometry. False resize sizes means skipped content.
    virtual bool resizeObservationSizes(Element& element, LayoutSize& content, LayoutSize& logicalContent, LayoutSize& border) = 0;
    virtual LayoutPoint resizeObservationLocation(Element& element) = 0;
    virtual void dumpResizeObservationTarget(WTF::TextStream& stream, Element& element) = 0;
    virtual bool isBlockRenderer(const Node& node) = 0;
    virtual bool isVisibleTextRenderer(const Node& node) = 0;
    virtual bool isReplacedRenderer(const Node& node) = 0;
    virtual FloatRect clippedOverflowRectForRepaint(const Node& node) = 0;
    virtual Vector<FloatRect> markerRects(Node& node, const SimpleRange& range) = 0;
    virtual void updateMainFrameLayoutForMarkers(Document& document) = 0;
    virtual std::unique_ptr<DocumentMarkerFrame> markerFrame(Document&) = 0;
    virtual IntRect imageOverlayContainerRect(HTMLElement&) = 0;

    // Element (CSSOM View).
    virtual int offsetLeft(Element&) = 0;
    virtual int offsetTop(Element&) = 0;
    virtual int offsetWidth(Element&) = 0;
    virtual int offsetHeight(Element&) = 0;
    virtual Element* offsetParent(Element&) = 0;
    virtual int clientLeft(Element&) = 0;
    virtual int clientTop(Element&) = 0;
    virtual int clientWidth(Element&) = 0;
    virtual int clientHeight(Element&) = 0;
    virtual int scrollLeft(Element&) = 0;
    virtual int scrollTop(Element&) = 0;
    virtual void setScrollLeft(Element&, int) = 0;
    virtual void setScrollTop(Element&, int) = 0;
    virtual int scrollWidth(Element&) = 0;
    virtual int scrollHeight(Element&) = 0;
    virtual double currentCSSZoom(Element&) = 0;
    virtual FloatRect boundingClientRect(Element&) = 0;
    virtual Ref<DOMRectList> clientRects(Element&) = 0;
    virtual IntRect boundingBoxInRootViewCoordinates(const Element&) const = 0;
    // H1/D3: root frame identity for text/date/color inputs; nullopt without a frame view.
    virtual std::optional<FrameIdentifier> rootFrameID(const Document&) const = 0;
    // Element::absoluteEventBounds's body. Output contract: every implementation first sets both flags to
    // false, as that body does, so callers may pass uninitialized bools; the null one then returns an empty rect
    // (today's no-renderer path).
    virtual LayoutRect absoluteEventBounds(Element&, bool& boundsIncludeAllDescendantElements, bool& includesFixedPositionElements) = 0;

    // P0b (N1): the bodies of Element::scrollIntoView (both forms), scrollIntoViewIfNeeded, scrollIntoViewIfNotVisible
    // and the box part of Element::scrollTo, after the layout updates (and, for scrollTo, the window and short-circuit
    // paths) that the DOM members keep running first; Element::boundsInRootViewSpace and Element::screenRect.
    virtual void scrollIntoViewWithOptions(Element&, Variant<bool, ScrollIntoViewOptions>&&) = 0;
    virtual void scrollIntoViewAligned(Element&, bool alignToTop) = 0;
    virtual void scrollIntoViewIfNeeded(Element&, bool centerIfNeeded) = 0;
    virtual void scrollIntoViewIfNotVisible(Element&, bool centerIfNotVisible, AllowScrollingOverflowHidden) = 0;
    virtual void scrollBoxTo(Element&, const ScrollToOptions&, ScrollClamping, ScrollSnapPointSelectionMethod, std::optional<FloatSize> originalScrollDelta) = 0;
    // The text extraction of Element::innerText for an element with a box or display:contents: plainText of the contents with
    // EmitsNewlinesPerInnerTextSpec (it reads the line boxes). With no render layer there is no layout text: textContent.
    virtual String innerTextOfContents(Element&) = 0;
    virtual IntRect boundsInRootViewSpace(Element&) = 0;
    virtual IntRect screenRect(const Element&) const = 0;

    // TreeScope / Document hit testing.
    virtual RefPtr<Node> nodeFromPoint(TreeScope&, const LayoutPoint& clientPoint, LayoutPoint* localPoint, HitTestSource) = 0;
    virtual Vector<Ref<Element>> elementsFromPoint(TreeScope&, double clientX, double clientY, HitTestSource) = 0;
    virtual std::optional<BoundaryPoint> caretPositionFromPoint(Document&, const LayoutPoint& clientPoint, HitTestSource) = 0;

    // Range.
    virtual Ref<DOMRectList> clientRects(const Range&) = 0;
    virtual Ref<DOMRect> boundingClientRect(const Range&) = 0;
    // P0b (N2): the static Range::boundingClientRect(const SimpleRange&) (CaretPosition passes a range no Range object backs).
    virtual Ref<DOMRect> boundingClientRect(const SimpleRange&) = 0;

    // Coordinate mapping through the node's own renderer: RenderObject::absoluteToLocal and
    // RenderObject::localToAbsolute (wasFixed not requested), with MapCoordinatesMode::UseTransforms for
    // CoordinateTransforms::Use and no mode for Ignore. The caller keeps its renderer check (and its layout
    // update) and calls these only for a node that has a renderer; with no render layer there is no renderer and
    // the mapping is the identity (the point is returned unchanged, as Node::convertFromPage does with no
    // renderer on the ancestor chain). Callers: N2 (Node::convertToPage/convertFromPage, MouseRelatedEvent),
    // H1 (SliderThumbElement, SpinButtonElement, CheckboxInputType), H2 (HTMLSelectElement), H3
    // (HTMLAnchorElement, HTMLAreaElement, HTMLImageElement, ValidationMessage). IR implements both.
    // P0b (N2): the body of Node::absoluteBoundingRect (the box that hit-testing callers report for a node: the nearest
    // block, atomic inline or replaced renderer up the chain, or the image of an <area>); `*isReplaced` is always set.
    virtual LayoutRect absoluteBoundingRect(Node&, bool* isReplaced) = 0;
    // P0b (N2): the layout-dependent half of MouseRelatedEvent::computeRelativePosition after its updateLayout call: the
    // offset relative to the target's padding box (the outermost SVG root for an SVG renderer) and the position relative
    // to the nearest self-painting layer. `defaults` are the values the event holds when the node has no renderer or no
    // layer; the operation returns them unchanged for the part that does not apply (and with no render layer).
    virtual MouseEventRelativeLocation mouseEventRelativeLocation(Node& target, const DoublePoint& absoluteLocation, float documentToAbsoluteScaleFactor, const MouseEventRelativeLocation& defaults) = 0;
    virtual FloatPoint absoluteToLocal(const Node&, const DoublePoint& absolutePoint, CoordinateTransforms) = 0;
    virtual FloatPoint localToAbsolute(const Node&, const FloatPoint& localPoint, CoordinateTransforms) = 0;

    // P0b (H3), bodies of the HTMLImageElement, HTMLAreaElement, HTMLTableCellElement, HTMLElement and ImageDocument
    // members that read the render tree. With no render layer: no box (nullopt), zero sizes, no cell, no view.
    // HTMLImageElement::width/height: the content box of the element's RenderBox in CSS pixels
    // (Style::adjustLayoutUnitForAbsoluteZoom of contentBoxRect, rounded); nullopt without a RenderBox.
    virtual std::optional<IntSize> contentBoxSizeAdjustedForZoom(const Element&) = 0;
    // HTMLImageElement::autoSizesLayoutWidth: RenderBox::contentBoxWidth(); nullopt without a RenderBox.
    virtual std::optional<float> contentBoxWidth(const Element&) = 0;
    // HTMLImageElement::naturalWidth/naturalHeight and ImageDocument::imageSize: CachedImage::imageSize
    // (multiplier, used size) and unclampedImageSize (multiplier 1, intrinsic size, density) with the inputs of the
    // element's renderer (the defaults without one). They take the image the caller holds; with no render layer the
    // element has no renderer, so the null implementation passes the defaults.
    virtual LayoutSize imageSizeForElement(const Element&, CachedImage&, float multiplier) = 0;
    virtual LayoutSize unclampedIntrinsicImageSizeForElement(const Element&, CachedImage&, float density) = 0;
    // HTMLAreaElement::computePath: the node's RenderElement::absoluteOutlineBounds().size() and style().usedZoom().
    virtual LayoutSize absoluteOutlineSize(const Node&) = 0;
    virtual float usedZoom(const Node&) = 0;
    // HTMLTableCellElement::cellAbove: the element of RenderTable::cellAbove for the element's RenderTableCell;
    // null if the element has no RenderTableCell or there is no cell above.
    virtual Element* tableCellAbove(const Element&) = 0;
    // HTMLElement::shouldExtendSelectionToTargetNode: whether both nodes share their nearest out-of-flow positioned
    // ancestor (true if either has no renderer).
    virtual bool haveSameOutOfFlowAncestor(const Node& anchor, const Node& target) = 0;
    // ImageDocument: the document's view (LocalFrameViewBase::visibleSize, setScrollPosition); nullopt and no effect
    // without a view.
    virtual std::optional<IntSize> visibleViewSize(Document&) = 0;
    virtual void setViewScrollPosition(Document&, const IntPoint&) = 0;
    // P0b (Z): the reads of the document's view that dom and html code made through Document::frameView(). HTMLFormElement's
    // submission assertion (a layout is pending: false without a view); FallbackPopupMenu::buildPopupTree (scrollX(), scrollY()
    // and visibleContentRect().height()); nullopt without a view.
    virtual bool frameViewNeedsLayout(const Document&) = 0;
    struct ViewScrollGeometry {
        int scrollX { 0 };
        int scrollY { 0 };
        int visibleContentHeight { 0 };
    };
    virtual std::optional<ViewScrollGeometry> viewScrollGeometry(const Document&) = 0;
    // P0b (H1): the layout-dependent bodies of the input elements and text controls. Each is the code the DOM member ran
    // against its renderer, moved unchanged; the DOM member keeps its own guards, layout updates and DOM work around it.
    // Without a render layer there is no renderer: the null implementation answers as a node without one.
    // RenderObject::absoluteBoundingBoxRect() of the element's renderer (no transforms); empty without a renderer.
    virtual IntRect absoluteBoundingBoxRect(const Element&) = 0;
    // The nearest box with `position: sticky` from the element's own up to its scroll container (null for the viewport); nullopt
    // if there is none. View timelines count from where a box would be without sticking, and from how far it can stick.
    virtual std::optional<StickyPosition> stickyPosition(const Element&, const Element* scrollContainer) = 0;
    // Style::adjustForAbsoluteZoom(downcast<RenderBox>(renderer).contentBox{Width,Height}(), renderer); nullopt without a renderer.
    virtual std::optional<unsigned> zoomAdjustedContentBoxWidth(Element&) = 0;
    virtual std::optional<unsigned> zoomAdjustedContentBoxHeight(Element&) = 0;
    // SliderThumbElement::setPositionFromPoint up to the unclamped track position, relative to the input's box. nullopt when the
    // input, thumb or track has no box renderer.
    virtual std::optional<SliderThumbPosition> sliderThumbPositionFromPoint(Element& input, Element& thumb, Element& track, const LayoutPoint& absolutePoint) = 0;
    // SpinButtonElement::defaultEventHandler's pointer test; nullopt when the spin button has no box renderer.
    virtual std::optional<SpinButtonPointerHit> spinButtonPointerHit(Element& spinButton, const DoublePoint& absoluteLocation) = 0;
    // The spin button's share of NumberInputType::decorationWidth (border and padding, plus its fixed or percentage width);
    // 0 without a box renderer.
    virtual float spinButtonDecorationWidth(Element& spinButton, float inputWidth) = 0;
    // The renderer part of TextFieldInputType::elementDidBlur: scroll the inner text's layer back to its start. False when the
    // text field, its inner text or the inner text's layer has no renderer (the caller stops there, as the member did).
    virtual bool resetTextFieldInnerScrollOnBlur(Element& textField, Element& innerText) = 0;
    // The soft line breaks of a text control's inner text, in order, as (text node, offset) pairs, by walking its line boxes
    // (HTMLTextFormControlElement::valueWithHardLineBreaks). nullopt without a renderer or a first line box.
    virtual std::optional<Vector<SoftLineBreakPosition>> softLineBreakPositions(Element& innerText) = 0;
    // The text of the first RenderText below a text control's renderer (setInnerTextValue's password-field read for ATSPI);
    // nullopt when there is none.
    virtual std::optional<String> renderedTextOfFirstText(Element& textControl) = 0;
    // renderBox() && renderBox()->borderBoxHeight() (HTMLTextFormControlElement::setSelectionRange).
    virtual bool hasNonEmptyBorderBoxHeight(const Node&) = 0;
    // The offset of the containing block of the element's renderer (localToAbsolute() plus its border widths), the correction
    // ValidationMessage::adjustBubblePosition subtracts; nullopt without a renderer or a containing block.
    virtual std::optional<FloatSize> containingBlockBorderBoxOrigin(Element&) = 0;

protected:
    ~DocumentLayoutQueries() = default;
};

} // namespace WebCore
