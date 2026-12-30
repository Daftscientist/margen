// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// The view of a render tree that no frame shows. Every RenderView reads its viewport and page state from a frame view and
// from that view's host. In a browser those are the page's; here there is no page, no window, no scrolling and no painting,
// so this pair answers for a document on its own: the viewport comes from the style environment the document was given
// (cssstyle::set_viewport), its settings are the document's, everything that would act on a page does nothing, and
// everything that would name one is null.
#pragma once

#include "Document.h"
#include "FixedContainerEdges.h"
#include "FrameViewHost.h"
#include "LocalFrameViewBase.h"
#include "Pagination.h"
#include "PopupMenu.h"
#include "SearchPopupMenu.h"
#include "Settings.h"
#include <wtf/CheckedRef.h>
#include <wtf/TZoneMalloc.h>
#include <wtf/URL.h>

namespace WebCore {

class StandaloneFrameViewHost final : public FrameViewHost {
public:
    explicit StandaloneFrameViewHost(Document& document)
        : m_document(document)
    {
    }

    // The document and its environment.
    Document* document() const final { return m_document.ptr(); }
    RenderView* renderView() const final;
    const Settings& settings() const final { return m_document->settings(); }
    const Settings* pageSettings() const final { return &m_document->settings(); }
    float pageZoomFactor() const final;
    float deviceScaleFactor() const final;
    AtomString overrideMediaType() const final { return { }; }
    float frameScaleFactor() const final { return 1; }
    float pageScaleFactor() const final { return 1; }
    std::optional<float> pageScaleFactorIfPresent() const final { return std::nullopt; }
    float zoomedOutPageScaleFactor() const final { return 1; }
    float visibleContentScaleFactor() const final { return 1; }
    float documentToAbsoluteScaleFactor() const final { return 1; }

    // Nothing is scrolled or scaled, so every coordinate space is the document's.
    LayoutRect layoutViewportRectIncludingObscuredInsets() const final;
    FloatRect absoluteToClientRect(FloatRect rect, std::optional<float>) const final { return rect; }
    DoublePoint absoluteToDocumentPoint(DoublePoint point) const final { return point; }
    DoublePoint documentToClientPoint(DoublePoint point) const final { return point; }
    FloatPoint clientToLayoutViewportPoint(FloatPoint point) const final { return point; }
    FloatPoint layoutViewportToAbsolutePoint(FloatPoint point) const final { return point; }
    LayoutPoint scrollPositionRespectingCustomFixedPosition() const final { return { }; }
    FloatBoxExtent layoutViewportObscuredInsets() const final { return { }; }
    FloatBoxExtent obscuredContentInsets(InsetType) const final { return { }; }
    CornerRadii scrollbarAvoidanceCornerRadii() const final { return { }; }
    int pageHeaderHeight() const final { return 0; }
    int pageFooterHeight() const final { return 0; }

    // The document is not in a frame tree. It is its own main and root frame, as a page's top document is.
    BrowsingContext& browsingContext() const final { RELEASE_ASSERT_NOT_REACHED(); }
    DocumentHost* documentHost() const final { return nullptr; }
    bool isMainFrame() const final { return true; }
    bool isRootFrame() const final { return true; }
    bool hasFrameView() const final { return true; }
    bool hasParentFrame() const final { return false; }
    std::optional<FrameIdentifier> frameID() const final { return std::nullopt; }
    FrameView* parentFrameViewIncludingRemote() const final { return nullptr; }
    LocalFrameViewBase* parentFrameView() const final { return nullptr; }
    RenderWidget* ownerRenderer() const final { return nullptr; }
    HTMLFrameOwnerElement* ownerElement() const final { return nullptr; }
    std::optional<bool> ownerElementDarkAppearance() const final { return std::nullopt; }
    bool frameOwnerContentIsSameOriginDomain(const HTMLFrameOwnerElement&, const Document&) const final { return false; }
    std::optional<LayoutRect> visibleRectOfChild(const BrowsingContext&) const final { return std::nullopt; }
    LayoutPoint childFrameOwnerContentBoxLocation(const BrowsingContext&) const final { return { }; }
    TransformationMatrix childFrameOwnerToRootContentTransform(const BrowsingContext&) const final { return { }; }
    TransformationMatrix absoluteToChildFrameOwnerLocalTransform(const BrowsingContext&) const final { return { }; }
    bool hasRemoteFrame(const RenderWidget&) const final { return false; }
    std::optional<LayerHostingContextIdentifier> remoteLayerHostingContext(const RenderWidget&) const final { return std::nullopt; }
    std::optional<String> remoteLayerTreeAsText(const RenderWidget&, size_t, OptionSet<LayerTreeAsTextOptions>) const final { return std::nullopt; }
    void forEachRenderedDescendantFrameView(NOESCAPE const Function<void(LocalFrameViewBase&)>&) const final { }
    void forEachFrameView(NOESCAPE const Function<void(LocalFrameViewBase&)>&) const final { }
    void applyRecursivelyWithVisibleRect(NOESCAPE const Function<void(LocalFrameViewBase&, const IntRect&)>&) final { }

    // No window, page or screen.
    HostWindow* hostWindow() const final { return nullptr; }
    bool isInWindow() const final { return false; }
    void setIsInWindow(bool) final { }
    bool isPageVisible() const final { return false; }
    bool isPageActive() const final { return false; }
    bool shouldUpdate() const final { return false; }
    const Pagination& pagePagination() const final { return m_pagination; }
    bool shouldUsePrintingLayout() const final { return false; }
    bool isAutoSizeEnabled() const final { return false; }
    bool delegatesScaling() const final { return false; }
    bool hasEverSetVisibilityAdjustment() const final { return false; }
    bool imageAnimationEnabled() const final { return false; }
    bool inLowQualityImageInterpolationMode() const final { return false; }
    OptionSet<FilterRenderingMode> preferredFilterRenderingModes(const GraphicsContext&) const final { return { }; }
    Headroom displayEDRHeadroom() const final { return Headroom::None; }
    bool hdrLayersRequireTonemapping() const final { return false; }
    Color underPageBackgroundColorOverride() const final { return { }; }
    bool hasLocalDataForURL(const URL&) const final { return false; }
    URL applyLinkDecorationFiltering(const URL& url, LinkDecorationFilteringTrigger) const final { return url; }
#if ENABLE(FULLSCREEN_API)
    Document* outermostFullscreenDocument() const final { return nullptr; }
    Element* fullscreenElement(Document&) const final { return nullptr; }
#endif

    // What the layout driver leaves to the view after it laid out the tree: the size of the document, and the positions of the
    // layers.
    void adjustViewSize() final;
    void didLayout(SingleThreadWeakPtr<RenderElement> layoutRoot, bool canDeferUpdateLayerPositions) final;

    // Nobody waits for layout or painting: the notifications a page turns into events and rendering updates go nowhere.
    void deviceOrPageScaleFactorChanged() final { }
    void scheduleResizeEventIfNeeded() final { }
    void updateLayoutAndStyleIfNeededRecursive(OptionSet<LayoutOptions>) final { }
    void forceLayout() final { }
    void autoSizeIfEnabled() final { }
    void willDoLayout(SingleThreadWeakPtr<RenderElement>) final { }
    void didLayout(bool) final { }
    void performPostLayoutTasks() final { }
    void applyPaginationToViewport() final { }
    void didLayoutRenderTree() final { }
    void fireLayoutRelatedMilestonesIfNeeded() final { }
    void firePaintRelatedMilestonesIfNeeded() final { }
    OptionSet<LayoutMilestone> milestonesPendingPaint() const final { return { }; }
    bool hasEnoughContentForVisualMilestones() const final { return false; }
    void checkAndDispatchDidReachVisuallyNonEmptyState() final { }
    void updateValidationBubbleStateIfNeeded() final { }
    void scheduleRenderingUpdate(OptionSet<RenderingUpdateStep>) final { }
    void triggerRenderingUpdateForTesting() final { }
    MonotonicTime lastRenderingUpdateTimestamp() const final { return { }; }
    void addRelevantRepaintedObject(const RenderObject&, const LayoutRect&) final { }
    void addRelevantUnpaintedObject(const RenderObject&, const LayoutRect&) final { }
    void willPaintContents(bool) final { }
    void didPaintContents(bool, bool) final { }
    void setPageIsPainting(bool) final { }
    bool pageIsPainting() const final { return false; }
    void invalidateContentsAndRootView(const IntRect&) final { }
    void updateBackgroundRecursively(const std::optional<Color>&) final { }
    void pageExtendedBackgroundColorDidChange() final { }
    BoxSideSet calculateExtendedBackgroundMode() const final { return { }; }
    void updateTilesForExtendedBackgroundMode(BoxSideSet) final { }
    void resumeVisibleImageAnimations(const IntRect&) final { }

    // No scrolling and no scrollbars.
    ScrollbarMode scrollingMode() const final { return ScrollbarMode::AlwaysOff; }
    std::optional<ScrollbarOverlayStyle> preferredScrollbarOverlayStyle() const final { return std::nullopt; }
    void recommendedScrollbarStyleDidChange(ScrollbarStyle) final { }
    bool overlayScrollbarsLockedHidden() const final { return false; }
    void detachCustomScrollbars() final { }
    void ensureScrollbarsController(ScrollableArea&, bool) const final;
    void didChangeScrollOffset() final { }
    void broadcastLayoutViewportRect(const LayoutRect&) final { }
    void didAddOrRemoveViewportConstrainedObjects() final { }
    bool useSlowRepaintsIfNotOverlapped() const final { return false; }
    void updateCanBlitOnScrollRecursively() final { }
    void didStartOverflowScroll() final { }
    void didEndOverflowScroll() final { }
    void attachWheelEventTestMonitorIfNeeded(ScrollAnimator&) const final { }
    void attachWheelEventTestMonitorIfNeeded(ScrollableArea&) const final { }
    bool isHandlingWheelEvent() const final { return false; }

    // No compositing.
    GraphicsLayerFactory* graphicsLayerFactory() const final { return nullptr; }
    void attachRootGraphicsLayer(GraphicsLayer*) final { }
    void setNeedsOneShotDrawingSynchronization() final { }
    void didFlushCompositingLayers() final { }
    void didAddHeaderLayer(GraphicsLayer&) final { }
    void didAddFooterLayer(GraphicsLayer&) final { }
    CompositingTriggerFlags allowedCompositingTriggers() const final { return { }; }
    std::optional<CompositingPolicy> compositingPolicyOverride() const final { return std::nullopt; }
    bool shouldUseTiledBacking() const final { return false; }
    TiledBacking* tiledBacking() const final { return nullptr; }
    bool isUsingUISideCompositing() const final { return false; }
    bool hasStablePageScaleFactor() const final { return true; }
    const FixedContainerEdges& fixedContainerEdges() const final { return m_fixedContainerEdges; }
    void setNeedsFixedContainerEdgesUpdate() final { }
    size_t pageOverlayCount() const final { return 0; }
    bool hasDocumentOverlays() const final { return false; }
    GraphicsLayer* layerWithDocumentOverlays() final { return nullptr; }
    ScrollingNodeRegistry* scrollingNodeRegistry() const final { return nullptr; }
    bool shouldBuildInteractionRegions() const final { return false; }
    bool shouldBuildEditableRegion() const final { return false; }
    DebugOverlayVisibility debugOverlayVisibility() const final { return { }; }
    void logFilledVisibleFreshTile(unsigned) final { }

    // No pointer, popup menus or hit testing.
    DoublePoint lastKnownMousePosition() const final { return { }; }
    void scheduleCursorUpdate() final { }
    void showPopupMenu(PopupMenu&, const IntRect&, int) final { }
    RefPtr<SearchPopupMenu> createSearchPopupMenu(PopupMenuClient&) const final { return nullptr; }
    void visiblePositionForPoint(const IntPoint&, VisiblePosition&) const final { }
    std::optional<SimpleRange> rangeForPoint(const IntPoint&) final { return std::nullopt; }

private:
    const CheckedRef<Document> m_document;
    Pagination m_pagination;
    FixedContainerEdges m_fixedContainerEdges;
};

// The frame view itself: a fixed rectangle, as large as the document's viewport, that never scrolls.
class StandaloneFrameView final : public LocalFrameViewBase {
    WTF_MAKE_TZONE_ALLOCATED(StandaloneFrameView);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(StandaloneFrameView);
public:
    static Ref<StandaloneFrameView> create(Document& document) { return adoptRef(*new StandaloneFrameView(document)); }

    // Takes the size of the document's viewport. A render tree that is there already then waits for a layout.
    void updateViewportSize();

    // Takes the size of the document, and where it starts: a document that overflows to the left or the top starts before 0.
    void setDocumentRect(const IntRect&);

    FrameViewHost& host() const final { return m_host; }

private:
    explicit StandaloneFrameView(Document&);

    Type viewType() const final { return Type::Local; }
    Frame& frame() const final { RELEASE_ASSERT_NOT_REACHED(); }
    void writeRenderTreeAsText(TextStream&, OptionSet<RenderAsTextFlag>) final;

    std::optional<LayoutRect> visibleRectOfChild(const Frame&) const final { return std::nullopt; }
    OptionSet<FrameOwnerElementAppearance> appearanceOfOwnerElementOfChildFrame(const Frame&) const final { return { }; }
    LayoutPoint childFrameOwnerContentBoxLocation(const Frame&) const final { return { }; }
    TransformationMatrix childFrameOwnerToRootContentTransform(const Frame&) const final { return { }; }
    TransformationMatrix absoluteToChildFrameOwnerLocalTransform(const Frame&) const final { return { }; }

    // The viewport stays at the start of the document, which is where the host's coordinates put it. Boxes with `overflow` do scroll.
    void setScrollPosition(const ScrollPosition&, const ScrollPositionChangeOptions&) final { }

    IntRect windowClipRect() const final { return frameRect(); }
    void addedOrRemovedScrollbar() final { }
    void delegatedScrollingModeDidChange() final { }
    void updateScrollCorner() final { }
    bool scrollContentsFastPath(const IntSize&, const IntRect&, const IntRect&) final { return false; }
    bool isVerticalDocument() const final { return true; }
    bool isFlippedDocument() const final { return false; }
    bool shouldDeferScrollUpdateAfterContentSizeChange() final { return false; }
    bool isScrollableOrRubberbandable() final { return false; }
    bool hasScrollableOrRubberbandableAncestor() final { return false; }
    bool shouldPlaceVerticalScrollbarOnLeft() const final { return false; }
    void invalidateScrollbarRect(Scrollbar&, const IntRect&) final { }
    void scrollOffsetChangedViaPlatformWidgetImpl(const ScrollOffset&, const ScrollOffset&) final { }
    void unobscuredContentSizeChanged() final { }
    void didFinishProhibitingScrollingWhenChangingContentSize() final { }
    void updateLayerPositionsAfterScrolling() final { }
    void updateCompositingLayersAfterScrolling() final { }
    String debugDescription() const final { return "StandaloneFrameView"_s; }

    const CheckedRef<Document> m_document;
    mutable StandaloneFrameViewHost m_host;
};

} // namespace WebCore
