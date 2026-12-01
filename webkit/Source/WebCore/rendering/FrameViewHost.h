// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include <WebCore/LayoutRect.h>
#include <WebCore/TransformationMatrix.h>
#include <WebCore/DoublePoint.h>
#include <WebCore/FloatSize.h>
#include <WebCore/InsetType.h>
#include <WebCore/BoxSides.h>
#include <WebCore/ScrollTypes.h>
#include <WebCore/LayerHostingContextIdentifier.h>

#include <memory>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/AbstractRefCountedAndCanMakeWeakPtr.h>
#include <wtf/AbstractThreadSafeRefCountedAndCanMakeWeakPtr.h>
#include <wtf/CheckedPtr.h>
#include <wtf/Function.h>
#include <wtf/MonotonicTime.h>
#include <wtf/ReducedResolutionSeconds.h>
#include <wtf/Seconds.h>
#include <wtf/WeakHashSet.h>
#include <WebCore/FrameIdentifier.h>
#include <WebCore/LayoutRect.h>
#include <WebCore/BoxExtents.h>
#include <WebCore/CornerRadii.h>
#include <WebCore/ImageTypes.h>
#include <WebCore/CompositingPolicy.h>
#include <WebCore/CompositingTriggerFlags.h>
#include <WebCore/RenderingUpdateStep.h>
#include <WebCore/LinkDecorationFilteringTrigger.h>
#include <WebCore/SimpleRange.h>

namespace WebCore {
class BrowsingContext; class FrameView; class RenderView;

class TiledBacking; class RenderElement; class Settings; class Document; class Element;
class DocumentHost;
class GraphicsContext; class HostWindow; class Color; class PerformanceLoggingClient; class VisiblePosition;
struct Pagination; struct FixedContainerEdges;
enum class LayoutOptions : uint8_t;
enum class LayoutMilestone : uint16_t;
enum class LayerTreeAsTextOptions : uint16_t;
enum class FilterRenderingMode : uint8_t;

enum class ScrollbarStyle : uint8_t;
enum class ScrollbarOverlayStyle : uint8_t;
class ContainerNode; class LocalFrameViewLayoutContext;
class Frame; class GraphicsLayer; class GraphicsLayerFactory; class HTMLFrameOwnerElement; class LocalFrameViewBase;
class PopupMenu; class PopupMenuClient; class RenderLayer; class RenderObject; class RenderWidget; class ScrollAnimator;
class ScrollableArea; class ScrollingNodeRegistry; class SearchPopupMenu;

class FrameViewHost {
public:
    virtual ~FrameViewHost() = default;
    virtual BrowsingContext& browsingContext() const = 0;
    virtual FrameView* parentFrameViewIncludingRemote() const = 0;
    virtual RenderView* renderView() const = 0;
    virtual LayoutRect layoutViewportRectIncludingObscuredInsets() const = 0;
    virtual FloatRect absoluteToClientRect(FloatRect, std::optional<float>) const = 0;
    virtual std::optional<LayoutRect> visibleRectOfChild(const BrowsingContext&) const = 0;
    virtual LayoutPoint childFrameOwnerContentBoxLocation(const BrowsingContext&) const = 0;
    virtual TransformationMatrix childFrameOwnerToRootContentTransform(const BrowsingContext&) const = 0;
    virtual TransformationMatrix absoluteToChildFrameOwnerLocalTransform(const BrowsingContext&) const = 0;
    virtual float documentToAbsoluteScaleFactor() const = 0;
    virtual DoublePoint absoluteToDocumentPoint(DoublePoint point) const = 0;
    virtual DoublePoint documentToClientPoint(DoublePoint point) const = 0;
    virtual FloatPoint clientToLayoutViewportPoint(FloatPoint point) const = 0;
    virtual FloatPoint layoutViewportToAbsolutePoint(FloatPoint point) const = 0;
    // frame tree
    virtual DocumentHost* documentHost() const = 0;
    virtual void deviceOrPageScaleFactorChanged() = 0;
    virtual void scheduleResizeEventIfNeeded() = 0;
    virtual bool useSlowRepaintsIfNotOverlapped() const = 0;
    virtual bool frameOwnerContentIsSameOriginDomain(const HTMLFrameOwnerElement&, const Document&) const = 0;
    virtual void forceLayout() = 0;
    virtual LayoutPoint scrollPositionRespectingCustomFixedPosition() const = 0;
    virtual bool isMainFrame() const = 0;
    virtual bool isSVGImage() const = 0;
    virtual bool isRootFrame() const = 0;
    virtual std::optional<FrameIdentifier> frameID() const = 0;
    virtual LocalFrameViewBase* rootFrameView() const = 0;          // frame().rootFrame().view()
    virtual LocalFrameViewBase* parentFrameView() const = 0;
    virtual LocalFrameViewBase* localMainFrameView() const = 0;
    virtual RenderWidget* ownerRenderer() const = 0;
    virtual HTMLFrameOwnerElement* ownerElement() const = 0;
    virtual void forEachChildFrameView(NOESCAPE const Function<void(LocalFrameViewBase&)>&) const = 0; // frame().tree() walks
    virtual bool hasEverSetVisibilityAdjustment() const = 0;
#if ENABLE(FULLSCREEN_API)
    virtual Document* outermostFullscreenDocument() const = 0;
    virtual Element* fullscreenElement(Document&) const = 0;
#endif
    virtual Document* document() const = 0;
    virtual bool shouldUpdate() const = 0;
    virtual FloatBoxExtent layoutViewportObscuredInsets() const = 0;
    virtual const Settings& settings() const = 0;
    virtual AtomString overrideMediaType() const = 0;
    virtual void updateCanBlitOnScrollRecursively() = 0;
    virtual void didAddOrRemoveViewportConstrainedObjects() = 0;
    virtual void setNeedsOneShotDrawingSynchronization() = 0;
    virtual bool hasParentFrame() const = 0;
    virtual std::optional<bool> ownerElementDarkAppearance() const = 0;
    virtual bool shouldUsePrintingLayout() const = 0;
    virtual std::optional<ScrollbarOverlayStyle> preferredScrollbarOverlayStyle() const = 0;
    virtual void updateBackgroundRecursively(const std::optional<Color>& color) = 0;
    virtual BoxSideSet calculateExtendedBackgroundMode() const = 0;
    virtual void updateTilesForExtendedBackgroundMode(BoxSideSet mode) = 0;
    virtual void checkAndDispatchDidReachVisuallyNonEmptyState() = 0;
    virtual void detachCustomScrollbars() = 0;
    virtual bool hasFrameView() const = 0;
    virtual void updateValidationBubbleStateIfNeeded() = 0;
    virtual void applyRecursivelyWithVisibleRect(NOESCAPE const Function<void(LocalFrameViewBase&, const IntRect&)>& callback) = 0;
    virtual void resumeVisibleImageAnimations(const IntRect& rect) = 0;
    virtual void didChangeScrollOffset() = 0;
    virtual ScrollbarMode scrollingMode() const = 0;
    virtual void forEachRenderedDescendantFrameView(NOESCAPE const Function<void(LocalFrameViewBase&)>& callback) const = 0;
    virtual void forEachFrameView(NOESCAPE const Function<void(LocalFrameViewBase&)>& callback) const = 0;
    virtual void triggerRenderingUpdateForTesting() = 0;
    virtual bool hasRemoteFrame(const RenderWidget& widget) const = 0;
    virtual OptionSet<LayoutMilestone> milestonesPendingPaint() const = 0;
    virtual void firePaintRelatedMilestonesIfNeeded() = 0;
    virtual const Settings* pageSettings() const = 0;
    virtual float frameScaleFactor() const = 0;
    virtual float pageZoomFactor() const = 0;
    virtual TiledBacking* tiledBacking() const = 0;
    virtual void broadcastLayoutViewportRect(const LayoutRect& rect) = 0;
    virtual bool isAutoSizeEnabled() const = 0;
    virtual bool hasEnoughContentForVisualMilestones() const = 0;
    virtual void autoSizeIfEnabled() = 0;
    virtual void adjustViewSize() = 0;
    virtual void willDoLayout(SingleThreadWeakPtr<RenderElement> root) = 0;
    virtual void didLayout(SingleThreadWeakPtr<RenderElement> root, bool defer) = 0;
    virtual void performPostLayoutTasks() = 0;
    virtual void applyPaginationToViewport() = 0;
    virtual void didLayoutRenderTree() = 0;
    // page metrics and state
    virtual float deviceScaleFactor() const = 0;
    virtual float pageScaleFactor() const = 0;
    virtual std::optional<float> pageScaleFactorIfPresent() const = 0;
    virtual float zoomedOutPageScaleFactor() const = 0;
    virtual bool delegatesScaling() const = 0;
    virtual bool overlayScrollbarsLockedHidden() const = 0;
    virtual bool isPageVisible() const = 0;
    virtual bool isInWindow() const = 0;
    virtual bool isPageActive() const = 0;                          // focusController().isActive()
    virtual int pageHeaderHeight() const = 0;                       // FrameView::headerHeight
    virtual int pageFooterHeight() const = 0;
    virtual FloatBoxExtent obscuredContentInsets(InsetType) const = 0;
    virtual CornerRadii scrollbarAvoidanceCornerRadii() const = 0;
    virtual float visibleContentScaleFactor() const = 0;
    virtual HostWindow* hostWindow() const = 0;                     // Chrome (already an abstract platform class)
    virtual void invalidateContentsAndRootView(const IntRect&) = 0;
    virtual void recommendedScrollbarStyleDidChange(ScrollbarStyle) = 0;
    virtual const Pagination& pagePagination() const = 0;
    virtual bool imageAnimationEnabled() const = 0;
    virtual bool inLowQualityImageInterpolationMode() const = 0;
    virtual OptionSet<FilterRenderingMode> preferredFilterRenderingModes(const GraphicsContext&) const = 0;
    virtual Headroom displayEDRHeadroom() const = 0;
    virtual bool hdrLayersRequireTonemapping() const = 0;
    virtual Color underPageBackgroundColorOverride() const = 0;
    virtual bool shouldBuildInteractionRegions() const = 0;
    virtual bool shouldBuildEditableRegion() const = 0;
    virtual MonotonicTime lastRenderingUpdateTimestamp() const = 0;
    virtual void scheduleRenderingUpdate(OptionSet<RenderingUpdateStep>) = 0;
    virtual void setPageIsPainting(bool) = 0;
    virtual bool pageIsPainting() const = 0;
    virtual bool hasLocalDataForURL(const URL&) const = 0;
    virtual URL applyLinkDecorationFiltering(const URL&, LinkDecorationFilteringTrigger) const = 0;
    // paint milestones and contentful paint (Page)
    virtual void addRelevantRepaintedObject(const RenderObject&, const LayoutRect&) = 0;
    virtual void addRelevantUnpaintedObject(const RenderObject&, const LayoutRect&) = 0;
    virtual void didLayout(bool isScrollRelatedLayout) = 0;          // ChromeClient::didLayout + FrameLoader milestones
    virtual void willPaintContents(bool flattened) = 0;
    virtual void didPaintContents(bool flattened, bool paintingDisabled) = 0;
    // compositing (ChromeClient, Page, page overlays)
    virtual GraphicsLayerFactory* graphicsLayerFactory() const = 0;
    virtual void attachRootGraphicsLayer(GraphicsLayer*) = 0;
    virtual void didFlushCompositingLayers() = 0;
    virtual void didAddHeaderLayer(GraphicsLayer&) = 0;
    virtual void didAddFooterLayer(GraphicsLayer&) = 0;
    virtual CompositingTriggerFlags allowedCompositingTriggers() const = 0;
    virtual std::optional<CompositingPolicy> compositingPolicyOverride() const = 0;
    virtual bool shouldUseTiledBacking() const = 0;
    virtual bool isUsingUISideCompositing() const = 0;
    virtual bool hasStablePageScaleFactor() const = 0;
    virtual const FixedContainerEdges& fixedContainerEdges() const = 0;
    virtual void setNeedsFixedContainerEdgesUpdate() = 0;
    virtual void pageExtendedBackgroundColorDidChange() = 0;
    virtual size_t pageOverlayCount() const = 0;
    virtual bool hasDocumentOverlays() const = 0;
    virtual GraphicsLayer* layerWithDocumentOverlays() = 0;
    virtual ScrollingNodeRegistry* scrollingNodeRegistry() const = 0;
    virtual PerformanceLoggingClient* performanceLoggingClient() const = 0;
    struct DebugOverlayVisibility {
        bool touchActionRegion;
        bool wheelEventHandlerRegion;
        bool touchEventRegion;
        bool editableElementRegion;
        bool interactionRegion;
    };
    virtual DebugOverlayVisibility debugOverlayVisibility() const = 0;
    virtual void logFilledVisibleFreshTile(unsigned blankPixelCount) = 0;
    // scrolling (ChromeClient, EventHandler, WheelEventTestMonitor)
    virtual void ensureScrollbarsController(ScrollableArea&, bool update) const = 0;
    virtual void didStartOverflowScroll() = 0;
    virtual void didEndOverflowScroll() = 0;
    virtual void attachWheelEventTestMonitorIfNeeded(ScrollAnimator&) const = 0;
    virtual void attachWheelEventTestMonitorIfNeeded(ScrollableArea&) const = 0;
    virtual bool isHandlingWheelEvent() const = 0;
    virtual DoublePoint lastKnownMousePosition() const = 0;
    virtual void scheduleCursorUpdate() = 0;
    virtual void showPopupMenu(PopupMenu&, const IntRect&, int selectedIndex) = 0;
    virtual RefPtr<SearchPopupMenu> createSearchPopupMenu(PopupMenuClient&) const = 0;
    virtual std::optional<LayerHostingContextIdentifier> remoteLayerHostingContext(const RenderWidget&) const = 0;
    virtual std::optional<String> remoteLayerTreeAsText(const RenderWidget&, size_t indent, OptionSet<LayerTreeAsTextOptions>) const = 0;
    // hit testing helpers that need the frame
    virtual VisiblePosition visiblePositionForPoint(const IntPoint&) const = 0;
    virtual std::optional<SimpleRange> rangeForPoint(const IntPoint&) = 0;

    // Local document view operations; P6 owns their implementation extraction.
    virtual LocalFrameViewLayoutContext& layoutContext() = 0;
    virtual bool isPainting() const = 0;
    virtual bool needsLayout() const = 0;
    virtual void willRecalcStyle() = 0;
    virtual void styleAndRenderTreeDidChange() = 0;
    virtual void viewportContentsChanged() = 0;
    virtual void updateBaseBackgroundColorIfNecessary() = 0;
    virtual void flushAnyPendingPostLayoutTasks() = 0;
    virtual void willDestroyRenderTree() = 0;
    virtual void didDestroyRenderTree() = 0;
    virtual void fireLayoutRelatedMilestonesIfNeeded() = 0;
    virtual bool isVisuallyNonEmpty() const = 0;
    virtual bool hasEverPainted() const = 0;
    virtual const WeakHashSet<ScrollableArea>* scrollableAreas() const = 0;
    virtual const WeakHashSet<ScrollableArea>* scrollableAreasForAnimatedScroll() const = 0;
    virtual void adjustScrollAnchoringPositionForScrollableAreas() = 0;
    virtual ScrollableArea* scrollableAreaForNode(ContainerNode& node) = 0;
    virtual void invalidateScrollbarsForAllScrollableAreas() = 0;
    virtual void setIsInWindow(bool value) = 0;
    virtual float absoluteToDocumentScaleFactor(std::optional<float> zoom) const = 0;
    virtual FloatSize documentToClientOffset() const = 0;
    virtual FloatRect absoluteToDocumentRect(FloatRect rect, std::optional<float> zoom) const = 0;
    virtual FloatRect documentToClientRect(FloatRect rect) const = 0;
    virtual bool isTransparent() const = 0;
    virtual void updateLayoutAndStyleIfNeededRecursive(OptionSet<LayoutOptions> = { }) = 0;
};

} // namespace WebCore
