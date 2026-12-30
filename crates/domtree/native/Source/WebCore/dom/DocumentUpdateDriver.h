// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "ComputedStyleHandle.h"
#include "SVGRendererUpdateType.h"
#include <WebCore/Document.h>
#include <optional>
#include <wtf/OptionSet.h>

namespace WebCore {

class Element;
class ResizeObserverEntry;
class ResizeObserver;

namespace Style {
class ComputedStyle;
class Update;
struct PseudoElementIdentifier;
}

// G3 D8: how a Document drives style resolution, the render tree and layout. The bodies of
// Document::resolveStyle, updateStyleIfNeeded*, updateLayout*, createRenderTree, destroyRenderTree and
// styleForElementIgnoringPendingStylesheets move unchanged into the implementation (D1; the TU is in G4's
// compose component "stylecompose", O5). Document's public methods keep their names and forward, so the
// dom/html callers do not change. One driver per document (DOMStyleLayer::updateDriver(Document&)).
// With no layers registered nothing is resolved or laid out.
class DocumentUpdateDriver {
public:
    virtual void resolveStyle(Document::ResolveStyleType) = 0;
    virtual bool updateStyleIfNeeded() = 0;
    virtual bool updateStyleIfNeededIgnoringPendingStylesheets() = 0;
    // Whether an update of the document's style brings the styles of its boxes up to date too. If not, a box keeps the style it was
    // laid out with until its program lays the document out again.
    virtual bool updatesStylesOfBoxes() const { return true; }
    virtual void scheduleFullStyleRebuild() = 0;

    virtual Document::UpdateLayoutResult updateLayout(OptionSet<LayoutOptions>, const Element*) = 0;
    virtual Document::UpdateLayoutResult updateLayoutIgnorePendingStylesheets(OptionSet<LayoutOptions>, const Element*) = 0;
    virtual bool updateLayoutIfDimensionsOutOfDate(Element&, OptionSet<DimensionsCheck>, OptionSet<LayoutOptions>) = 0;

    virtual ComputedStyleHandle styleForElementIgnoringPendingStylesheets(Element&, const Style::ComputedStyle* parentStyle, const std::optional<Style::PseudoElementIdentifier>&) = 0;

    virtual void createRenderTree() = 0;
    virtual void destroyRenderTree() = 0;
    virtual bool hasPendingRenderTreeUpdate() const = 0;

    virtual void invalidateScrollbars() = 0;
    virtual void updateEventRegions() = 0;
    virtual void updateAccessibilityObjectRegions() = 0;
    virtual void invalidateEventRegionsForFrame(HTMLFrameOwnerElement& element) = 0;
    virtual void convertAbsoluteToClientQuads(Vector<FloatQuad>& quads, const Style::ComputedStyle& style) = 0;
    virtual void convertAbsoluteToClientRects(Vector<FloatRect>& rects, const Style::ComputedStyle& style) = 0;
    virtual void convertAbsoluteToClientRect(FloatRect& rect, const Style::ComputedStyle& style) = 0;
    virtual CompositeOperator compositeOperatorForBackgroundColor(const Color& color, const RenderElement& renderer) const = 0;
    virtual void updateMainArticleElementAfterLayout() = 0;
    virtual bool hitTest(const HitTestRequest& request, const HitTestLocation& location, HitTestResult& result) = 0;
    virtual Document::RegionFixedPair absoluteRegionForWheelEventTargets() = 0;
    virtual RefPtr<CaretPosition> caretPositionFromPoint(double x, double y, CaretPositionFromPointOptions options) = 0;
    virtual void containIntrinsicSizeChanged(const Vector<Ref<ResizeObserverEntry>>&, ResizeObserver&) = 0;
    virtual void freezeActiveChain(Element& element) = 0;
    virtual bool hitTest(const HitTestRequest& request, HitTestResult& result) = 0;
    virtual Variant<Document::SkipTransition, Vector<AtomString>> resolveViewTransitionRule() = 0;
    virtual void setVisuallyOrdered() = 0;
    virtual void parsingDidFinish() = 0;
    virtual bool isVisuallyNonEmpty() const = 0;
    virtual bool hasEverPainted() const = 0;
    virtual void setElementFocus(Element* element, bool focused) = 0;
    virtual void documentWillBecomeInactive() = 0;
    virtual void viewTransitionStateChanged(bool active) = 0;
    virtual void suppressRenderingForViewTransition(bool suppressed) = 0;
    virtual void serviceScrollAnimations() = 0;
    virtual uint32_t willDispatchScrollEvent(Node& target) = 0;
    virtual void didDispatchScrollEvent(uint32_t token) = 0;
    virtual void updateQuirksMode() = 0;
    virtual void repaintView() = 0;
    virtual LayoutRect absoluteEventHandlerBounds(bool&) = 0;
    virtual void invalidateEventListenerRegions() = 0;
    virtual bool needsLayout() const = 0;
    virtual void resetPendingRenderTreeUpdate() = 0;
    virtual void updateRenderTree(std::unique_ptr<Style::Update>&& styleUpdate) = 0;
    virtual void updateTextRenderer(Text& text, unsigned offsetOfReplacedText, unsigned lengthOfReplacedText) = 0;
    virtual void updateSVGRenderer(Element& svgElement, SVGRendererUpdateType kind) = 0;
    virtual bool isPageBoxVisible(int pageIndex) = 0;
    virtual void pageSizeAndMarginsInPixels(int pageIndex, IntSize& pageSize, int& marginTop, int& marginRight, int& marginBottom, int& marginLeft) = 0;
    virtual bool isLayoutPending() const = 0;
    virtual bool usesStyleBasedEditability() const = 0;

    // Style::PostResolutionCallbackDisabler and its free functions. suspend returns a token for resume;
    // drainCallbacks is PostResolutionCallbackDisabler::DrainCallbacks::Yes.
    using PostResolutionToken = uint32_t;
    virtual bool postResolutionCallbacksAreSuspended() const = 0;
    virtual PostResolutionToken suspendPostResolutionCallbacks(bool drainCallbacks) = 0;
    virtual void resumePostResolutionCallbacks(PostResolutionToken) = 0;
    virtual void deprecatedQueuePostResolutionCallback(Function<void()>&&) = 0;

protected:
    ~DocumentUpdateDriver() = default;
};

} // namespace WebCore
