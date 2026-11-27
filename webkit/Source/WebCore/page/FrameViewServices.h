// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include <WebCore/FrameViewHost.h>
namespace WebCore {
class FrameView; class Page; class LocalFrameView;
class FrameViewServices final : public FrameViewHost {
public:
    explicit FrameViewServices(FrameView& view) : m_view(view) { }
    BrowsingContext& browsingContext() const final;
    FrameView* parentFrameViewIncludingRemote() const final;
    RenderView* renderView() const final;
    LayoutRect layoutViewportRectIncludingObscuredInsets() const final;
    FloatRect absoluteToClientRect(FloatRect, std::optional<float>) const final;
    std::optional<LayoutRect> visibleRectOfChild(const BrowsingContext&) const final;
    LayoutPoint childFrameOwnerContentBoxLocation(const BrowsingContext&) const final;
    TransformationMatrix childFrameOwnerToRootContentTransform(const BrowsingContext&) const final;
    TransformationMatrix absoluteToChildFrameOwnerLocalTransform(const BrowsingContext&) const final;
    void forceLayout() final;
    LayoutPoint scrollPositionRespectingCustomFixedPosition() const final;
    bool isMainFrame() const final;
    bool isRootFrame() const final;
    std::optional<FrameIdentifier> frameID() const final;
    LocalFrameViewBase* rootFrameView() const final;
    LocalFrameViewBase* parentFrameView() const final;
    LocalFrameViewBase* localMainFrameView() const final;
    RenderWidget* ownerRenderer() const final;
    HTMLFrameOwnerElement* ownerElement() const final;
    void forEachChildFrameView(NOESCAPE const Function<void(LocalFrameViewBase&)>& arg0) const final;
    float deviceScaleFactor() const final;
    float pageScaleFactor() const final;
    float zoomedOutPageScaleFactor() const final;
    bool delegatesScaling() const final;
    bool isPageVisible() const final;
    bool isInWindow() const final;
    bool isPageActive() const final;
    int pageHeaderHeight() const final;
    int pageFooterHeight() const final;
    FloatBoxExtent obscuredContentInsets(InsetType arg0) const final;
    CornerRadii scrollbarAvoidanceCornerRadii() const final;
    float visibleContentScaleFactor() const final;
    HostWindow* hostWindow() const final;
    void invalidateContentsAndRootView(const IntRect& arg0) final;
    void recommendedScrollbarStyleDidChange(ScrollbarStyle arg0) final;
    const Pagination& pagePagination() const final;
    bool imageAnimationEnabled() const final;
    bool inLowQualityImageInterpolationMode() const final;
    OptionSet<FilterRenderingMode> preferredFilterRenderingModes(const GraphicsContext& arg0) const final;
    Headroom displayEDRHeadroom() const final;
    bool hdrLayersRequireTonemapping() const final;
    Color underPageBackgroundColorOverride() const final;
    bool shouldBuildInteractionRegions() const final;
    bool shouldBuildEditableRegion() const final;
    MonotonicTime lastRenderingUpdateTimestamp() const final;
    void scheduleRenderingUpdate(OptionSet<RenderingUpdateStep> arg0) final;
    void setPageIsPainting(bool arg0) final;
    bool pageIsPainting() const final;
    bool hasLocalDataForURL(const URL& arg0) const final;
    URL applyLinkDecorationFiltering(const URL& arg0, LinkDecorationFilteringTrigger arg1) const final;
    void addRelevantRepaintedObject(const RenderObject& arg0, const LayoutRect& arg1) final;
    void addRelevantUnpaintedObject(const RenderObject& arg0, const LayoutRect& arg1) final;
    void didLayout(bool arg0) final;
    void willPaintContents(bool flattened) final;
    void didPaintContents(bool flattened, bool paintingDisabled) final;
    GraphicsLayerFactory* graphicsLayerFactory() const final;
    void attachRootGraphicsLayer(GraphicsLayer* arg0) final;
    void didFlushCompositingLayers() final;
    void didAddHeaderLayer(GraphicsLayer& arg0) final;
    void didAddFooterLayer(GraphicsLayer& arg0) final;
    CompositingTriggerFlags allowedCompositingTriggers() const final;
    std::optional<CompositingPolicy> compositingPolicyOverride() const final;
    bool shouldUseTiledBacking() const final;
    bool isUsingUISideCompositing() const final;
    bool hasStablePageScaleFactor() const final;
    const FixedContainerEdges& fixedContainerEdges() const final;
    void setNeedsFixedContainerEdgesUpdate() final;
    void pageExtendedBackgroundColorDidChange() final;
    size_t pageOverlayCount() const final;
    bool hasDocumentOverlays() const final;
    GraphicsLayer* layerWithDocumentOverlays() final;
    ScrollingNodeRegistry* scrollingNodeRegistry() const final;
    PerformanceLoggingClient* performanceLoggingClient() const final;
    void ensureScrollbarsController(ScrollableArea& arg0, bool arg1) const final;
    void didStartOverflowScroll() final;
    void didEndOverflowScroll() final;
    void attachWheelEventTestMonitorIfNeeded(ScrollAnimator& arg0) const final;
    bool isHandlingWheelEvent() const final;
    DoublePoint lastKnownMousePosition() const final;
    void scheduleCursorUpdate() final;
    RefPtr<SearchPopupMenu> createSearchPopupMenu(PopupMenuClient& arg0) const final;
    VisiblePosition visiblePositionForPoint(const IntPoint& arg0) const final;
    std::optional<SimpleRange> rangeForPoint(const IntPoint& arg0) final;

    // Local document view operations; P6 owns their implementation extraction.
    LocalFrameViewLayoutContext& layoutContext() final;
    bool isPainting() const final;
    bool needsLayout() const final;
    void willRecalcStyle() final;
    void styleAndRenderTreeDidChange() final;
    void viewportContentsChanged() final;
    void updateBaseBackgroundColorIfNecessary() final;
    void flushAnyPendingPostLayoutTasks() final;
    void willDestroyRenderTree() final;
    void didDestroyRenderTree() final;
    void fireLayoutRelatedMilestonesIfNeeded() final;
    bool isVisuallyNonEmpty() const final;
    bool hasEverPainted() const final;
    const WeakHashSet<ScrollableArea>* scrollableAreas() const final;
    const WeakHashSet<ScrollableArea>* scrollableAreasForAnimatedScroll() const final;
    void adjustScrollAnchoringPositionForScrollableAreas() final;
    ScrollableArea* scrollableAreaForNode(ContainerNode& node) final;
    void invalidateScrollbarsForAllScrollableAreas() final;
    void setIsInWindow(bool value) final;
    float absoluteToDocumentScaleFactor(std::optional<float> zoom) const final;
    FloatSize documentToClientOffset() const final;
    FloatRect absoluteToDocumentRect(FloatRect rect, std::optional<float> zoom) const final;
    FloatRect documentToClientRect(FloatRect rect) const final;
    bool isTransparent() const final;
    void updateLayoutAndStyleIfNeededRecursive(OptionSet<LayoutOptions> = { }) final;
private:
    Ref<Page> protectedPage() const;
    LocalFrameView* localView() const;
    FrameView& m_view;
};
}
