// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include "DocumentUpdateDriver.h"
#include <wtf/Vector.h>

namespace WebCore {

// How a document is driven when no render tree can exist: the style composer (which builds render trees and lays them
// out) is not registered, so the style layer drives documents itself. Style is resolved on demand, element by element,
// as getComputedStyle resolves it for an element without a renderer; there is no tree style resolution, render tree,
// layout, hit testing or painting, and the operations that need them answer as a document that was never laid out
// does. Post resolution callbacks queued while their suspension is active run when the outermost suspension ends if it
// asked for them to be drained (getComputedStyle does not), otherwise with the next callback queued outside any
// suspension, which runs at once.
// One driver serves every document (there is no per-document render state).
class RendererFreeDocumentUpdateDriver final : public DocumentUpdateDriver {
    WTF_MAKE_NONCOPYABLE(RendererFreeDocumentUpdateDriver);
public:
    static RendererFreeDocumentUpdateDriver& singleton();
    RendererFreeDocumentUpdateDriver() = default; // public for NeverDestroyed; use singleton()

    void resolveStyle(Document::ResolveStyleType) final { }
    bool updateStyleIfNeeded() final { return false; }
    bool updateStyleIfNeededIgnoringPendingStylesheets() final { return false; }
    void scheduleFullStyleRebuild() final { }

    bool updatesStylesOfBoxes() const final { return false; }

    Document::UpdateLayoutResult updateLayout(OptionSet<LayoutOptions>, const Element*) final;
    Document::UpdateLayoutResult updateLayoutIgnorePendingStylesheets(OptionSet<LayoutOptions>, const Element*) final;
    bool updateLayoutIfDimensionsOutOfDate(Element&, OptionSet<DimensionsCheck>, OptionSet<LayoutOptions>) final { return false; }

    ComputedStyleHandle styleForElementIgnoringPendingStylesheets(Element&, const Style::ComputedStyle* parentStyle, const std::optional<Style::PseudoElementIdentifier>&) final;

    void createRenderTree() final { }
    void destroyRenderTree() final { }
    bool hasPendingRenderTreeUpdate() const final { return false; }

    void invalidateScrollbars() final { }
    void updateEventRegions() final { }
    void updateAccessibilityObjectRegions() final { }
    void invalidateEventRegionsForFrame(HTMLFrameOwnerElement&) final { }
    void convertAbsoluteToClientQuads(Vector<FloatQuad>&, const Style::ComputedStyle&) final { }
    void convertAbsoluteToClientRects(Vector<FloatRect>&, const Style::ComputedStyle&) final { }
    void convertAbsoluteToClientRect(FloatRect&, const Style::ComputedStyle&) final { }
    CompositeOperator compositeOperatorForBackgroundColor(const Color&, const RenderElement&) const final;
    void updateMainArticleElementAfterLayout() final { }
    bool hitTest(const HitTestRequest&, const HitTestLocation&, HitTestResult&) final { return false; }
    Document::RegionFixedPair absoluteRegionForWheelEventTargets() final;
    RefPtr<CaretPosition> caretPositionFromPoint(double, double, CaretPositionFromPointOptions) final;
    void containIntrinsicSizeChanged(const Vector<Ref<ResizeObserverEntry>>&, ResizeObserver&) final { }
    void freezeActiveChain(Element&) final { }
    bool hitTest(const HitTestRequest&, HitTestResult&) final { return false; }
    Variant<Document::SkipTransition, Vector<AtomString>> resolveViewTransitionRule() final;
    void setVisuallyOrdered() final { }
    void parsingDidFinish() final { }
    bool isVisuallyNonEmpty() const final { return true; }
    bool hasEverPainted() const final { return false; }
    void setElementFocus(Element*, bool) final { }
    void documentWillBecomeInactive() final { }
    void viewTransitionStateChanged(bool) final { }
    void suppressRenderingForViewTransition(bool) final { }
    void serviceScrollAnimations() final { }
    uint32_t willDispatchScrollEvent(Node&) final { return 0; }
    void didDispatchScrollEvent(uint32_t) final { }
    void updateQuirksMode() final { }
    void repaintView() final { }
    LayoutRect absoluteEventHandlerBounds(bool& includesFixedPositionElements) final;
    void invalidateEventListenerRegions() final { }
    bool needsLayout() const final { return false; }
    void resetPendingRenderTreeUpdate() final { }
    void updateRenderTree(std::unique_ptr<Style::Update>&&) final { }
    void updateTextRenderer(Text&, unsigned, unsigned) final { }
    void updateSVGRenderer(Element&, SVGRendererUpdateType) final { }
    bool isPageBoxVisible(int) final { return false; }
    void pageSizeAndMarginsInPixels(int, IntSize&, int&, int&, int&, int&) final { }
    bool isLayoutPending() const final { return false; }
    bool usesStyleBasedEditability() const final { return false; }

    bool postResolutionCallbacksAreSuspended() const final { return m_postResolutionSuspensionCount; }
    PostResolutionToken suspendPostResolutionCallbacks(bool drainCallbacks) final;
    void resumePostResolutionCallbacks(PostResolutionToken) final;
    void deprecatedQueuePostResolutionCallback(Function<void()>&&) final;

private:
    void runPostResolutionCallbacks();

    unsigned m_postResolutionSuspensionCount { 0 };
    bool m_drainWhenResumed { false };
    Vector<Function<void()>> m_postResolutionCallbacks;
};

// Whether the document is driven by the renderer-free driver: no style composer is registered, or the registered one does not
// compose this document.
bool isRendererFree(const Document&);

} // namespace WebCore
