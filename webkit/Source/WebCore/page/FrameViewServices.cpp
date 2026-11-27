// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "FrameViewServices.h"
#include "DocumentSecurityOrigin.h"
#include "HTMLFrameOwnerElement.h"
#include "LocalFrameServices.h"
#include "SecurityOrigin.h"
#include "FrameView.h"
#include "LocalFrameView.h"
#include "LocalFrameViewInlines.h"
#include "LocalFrameInlines.h"
#include "LocalFrame.h"
#include "RemoteFrame.h"
#include "RemoteFrameClient.h"
#include "Page.h"
#include "Chrome.h"
#include "ChromeClient.h"
#include "FrameTree.h"
#include "FrameInlines.h"
#include "Document.h"
#include "DocumentView.h"
#include "DocumentPage.h"
#include "FocusController.h"
#include "EventHandler.h"
#include "GraphicsLayer.h"
#include "GraphicsLayerFactory.h"
#include "PageOverlayController.h"
#include "ScrollingCoordinator.h"
#include "ScrollAnimator.h"
#include "ScrollbarsController.h"
#include "SearchPopupMenu.h"
#include "PopupMenu.h"
#include "RenderWidget.h"
#include "RenderWidgetInlines.h"
#include "RenderView.h"
#include "VisiblePosition.h"
#include "SimpleRange.h"
#include "Settings.h"
#include "FrameLoader.h"
#include "LocalFrameLoaderClient.h"
#include "DebugPageOverlays.h"
#include "PerformanceLoggingClient.h"
#include "WheelEventTestMonitor.h"
#include "PageOverlay.h"
#include "HostWindow.h"
namespace WebCore {
Ref<Page> FrameViewServices::protectedPage() const { return *m_view.frame().page(); }
LocalFrameView* FrameViewServices::localView() const { return dynamicDowncast<LocalFrameView>(m_view); }
DocumentHost* FrameViewServices::documentHost() const
{
    auto* frame = dynamicDowncast<LocalFrame>(m_view.frame());
    return frame ? &frame->services() : nullptr;
}
void FrameViewServices::deviceOrPageScaleFactorChanged()
{
    if (RefPtr frame = dynamicDowncast<LocalFrame>(m_view.frame()))
        frame->deviceOrPageScaleFactorChanged();
}
void FrameViewServices::scheduleResizeEventIfNeeded()
{
    if (auto* view = localView())
        view->scheduleResizeEventIfNeeded();
}
bool FrameViewServices::useSlowRepaintsIfNotOverlapped() const
{
    auto* view = localView();
    return view && view->useSlowRepaintsIfNotOverlapped();
}
void FrameViewServices::setIsOverlapped(bool value)
{
    if (auto* view = localView())
        view->setIsOverlapped(value);
}
bool FrameViewServices::frameOwnerContentIsSameOriginDomain(const HTMLFrameOwnerElement& owner, const Document& document) const
{
    RefPtr contentFrame = owner.contentFrame();
    if (!contentFrame)
        return false;
    RefPtr origin = contentFrame->frameDocumentSecurityOrigin();
    return origin && protect(protect(document)->securityOrigin())->isSameOriginDomain(*origin);
}
bool FrameViewServices::isSVGImage() const
{
    RefPtr page = m_view.frame().page();
    return page && page->chrome().client().isSVGImageChromeClient();
}
void FrameViewServices::forceLayout()
{
    if (auto* view = localView())
        view->forceLayout();
}

LayoutPoint FrameViewServices::scrollPositionRespectingCustomFixedPosition() const
{
    if (auto* view = localView())
        return view->scrollPositionRespectingCustomFixedPosition();
    return { };
}

bool FrameViewServices::isMainFrame() const
{
    return m_view.frame().isMainFrame();
}
std::optional<FrameIdentifier> FrameViewServices::rootFrameID() const
{
    auto* frame = dynamicDowncast<LocalFrame>(m_view.frame());
    return frame ? std::optional { frame->rootFrame().frameID() } : std::nullopt;
}
bool FrameViewServices::hasEverSetVisibilityAdjustment() const
{
    return protectedPage()->hasEverSetVisibilityAdjustment();
}
bool FrameViewServices::isRootFrame() const
{
    return m_view.frame().isRootFrame();
}
std::optional<FrameIdentifier> FrameViewServices::frameID() const
{
    return m_view.frame().frameID();
}
LocalFrameViewBase* FrameViewServices::rootFrameView() const
{
    auto* frame = dynamicDowncast<LocalFrame>(m_view.frame()); return frame ? frame->rootFrame().view() : nullptr;
}
LocalFrameViewBase* FrameViewServices::parentFrameView() const
{
    auto* frame = dynamicDowncast<LocalFrame>(m_view.frame().tree().parent()); return frame ? frame->view() : nullptr;
}
LocalFrameViewBase* FrameViewServices::localMainFrameView() const
{
    auto* frame = dynamicDowncast<LocalFrame>(protectedPage()->mainFrame()); return frame ? frame->view() : nullptr;
}
RenderWidget* FrameViewServices::ownerRenderer() const
{
    return m_view.frame().ownerRenderer();
}
HTMLFrameOwnerElement* FrameViewServices::ownerElement() const
{
    return m_view.frame().ownerElement();
}
void FrameViewServices::forEachChildFrameView(NOESCAPE const Function<void(LocalFrameViewBase&)>& arg0) const
{
    for (auto* child = m_view.frame().tree().firstChild(); child; child = child->tree().nextSibling()) { if (auto* frame = dynamicDowncast<LocalFrame>(child); frame && frame->view()) arg0(*frame->view()); }
}
Document* FrameViewServices::document() const
{
    auto* frame = dynamicDowncast<LocalFrame>(m_view.frame());
    return frame ? frame->document() : nullptr;
}
const Settings* FrameViewServices::pageSettings() const
{
    auto* page = m_view.frame().page();
    return page ? &page->settings() : nullptr;
}
float FrameViewServices::frameScaleFactor() const
{
    return m_view.frame().frameScaleFactor();
}
float FrameViewServices::pageZoomFactor() const
{
    auto* frame = dynamicDowncast<LocalFrame>(m_view.frame());
    return frame ? frame->pageZoomFactor() : 1;
}
TiledBacking* FrameViewServices::tiledBacking() const
{
    return localView() ? localView()->tiledBacking() : nullptr;
}
void FrameViewServices::broadcastLayoutViewportRect(const LayoutRect& rect)
{
    if (auto* frame = dynamicDowncast<LocalFrame>(m_view.frame()))
        frame->loader().client().broadcastFrameLayoutViewportRectToOtherProcesses(rect);
}
void FrameViewServices::autoSizeIfEnabled()
{
    if (auto* view = localView()) view->autoSizeIfEnabled();
}
void FrameViewServices::adjustViewSize()
{
    if (auto* view = localView()) view->adjustViewSize();
}
void FrameViewServices::willDoLayout(SingleThreadWeakPtr<RenderElement> root)
{
    if (auto* view = localView()) view->willDoLayout(root);
}
void FrameViewServices::didLayout(SingleThreadWeakPtr<RenderElement> root, bool defer)
{
    if (auto* view = localView()) view->didLayout(root, defer);
}
void FrameViewServices::performPostLayoutTasks()
{
    if (auto* view = localView()) view->performPostLayoutTasks();
}
void FrameViewServices::applyPaginationToViewport()
{
    if (auto* view = localView()) view->applyPaginationToViewport();
}
void FrameViewServices::didLayoutRenderTree()
{
    if (auto* frame = dynamicDowncast<LocalFrame>(m_view.frame())) DebugPageOverlays::didLayout(*frame);
}
void FrameViewServices::forEachRenderedDescendantFrameView(NOESCAPE const Function<void(LocalFrameViewBase&)>& callback) const
{
    for (RefPtr child = m_view.frame().tree().firstRenderedChild(); child; child = child->tree().traverseNextRendered()) {
        if (RefPtr local = dynamicDowncast<LocalFrame>(child); local && local->view())
            callback(*local->view());
    }
}
void FrameViewServices::forEachFrameView(NOESCAPE const Function<void(LocalFrameViewBase&)>& callback) const
{
    for (RefPtr frame = &protectedPage()->mainFrame(); frame; frame = frame->tree().traverseNext()) {
        if (RefPtr local = dynamicDowncast<LocalFrame>(frame); local && local->view())
            callback(*local->view());
    }
}
void FrameViewServices::triggerRenderingUpdateForTesting()
{
    protectedPage()->triggerRenderingUpdateForTesting();
}
void FrameViewServices::updateLayoutAndStyleIfNeededRecursive(OptionSet<LayoutOptions> options)
{
    if (auto* view = localView()) view->updateLayoutAndStyleIfNeededRecursive(options);
}
bool FrameViewServices::hasRemoteFrame(const RenderWidget& widget) const
{
    return !!widget.remoteFrame();
}
OptionSet<LayoutMilestone> FrameViewServices::milestonesPendingPaint() const
{
    return localView() ? localView()->milestonesPendingPaint() : OptionSet<LayoutMilestone> { };
}
void FrameViewServices::firePaintRelatedMilestonesIfNeeded()
{
    if (auto* view = localView()) view->firePaintRelatedMilestonesIfNeeded();
}
float FrameViewServices::deviceScaleFactor() const
{
    return protectedPage()->deviceScaleFactor();
}
float FrameViewServices::pageScaleFactor() const
{
    return protectedPage()->pageScaleFactor();
}
float FrameViewServices::zoomedOutPageScaleFactor() const
{
    return protectedPage()->zoomedOutPageScaleFactor();
}
bool FrameViewServices::delegatesScaling() const
{
    return protectedPage()->delegatesScaling();
}
bool FrameViewServices::isPageVisible() const
{
    RefPtr page = m_view.frame().page();
    return page && page->isVisible();
}
bool FrameViewServices::isInWindow() const
{
    RefPtr page = m_view.frame().page();
    return page && page->isInWindow();
}
bool FrameViewServices::isPageActive() const
{
    RefPtr page = m_view.frame().page();
    return page && page->focusController().isActive();
}
int FrameViewServices::pageHeaderHeight() const
{
    RefPtr page = m_view.frame().page();
    return isMainFrame() && page ? page->headerHeight() : 0;
}
int FrameViewServices::pageFooterHeight() const
{
    RefPtr page = m_view.frame().page();
    return isMainFrame() && page ? page->footerHeight() : 0;
}
FloatBoxExtent FrameViewServices::obscuredContentInsets(InsetType arg0) const
{
    if (m_view.platformWidget() && arg0 == InsetType::WebCoreOrPlatformInset)
        return m_view.platformContentInsets();
    RefPtr page = m_view.frame().page();
    return isMainFrame() && page ? page->obscuredContentInsets() : FloatBoxExtent { };
}
CornerRadii FrameViewServices::scrollbarAvoidanceCornerRadii() const
{
    RefPtr page = m_view.frame().page();
    return isMainFrame() && page ? page->chrome().client().scrollbarAvoidanceCornerRadii() : CornerRadii { };
}
float FrameViewServices::visibleContentScaleFactor() const
{
    RefPtr page = m_view.frame().page();
    return isMainFrame() && page && page->delegatesScaling() ? page->pageScaleFactor() : 1;
}
HostWindow* FrameViewServices::hostWindow() const
{
    RefPtr page = m_view.frame().page();
    return page ? &page->chrome() : nullptr;
}
void FrameViewServices::invalidateContentsAndRootView(const IntRect& arg0)
{
    if (RefPtr page = m_view.frame().page())
        page->chrome().invalidateContentsAndRootView(arg0);
}
void FrameViewServices::recommendedScrollbarStyleDidChange(ScrollbarStyle arg0)
{
    if (RefPtr page = m_view.frame().page())
        page->chrome().client().recommendedScrollbarStyleDidChange(arg0);
}
const Pagination& FrameViewServices::pagePagination() const
{
    return protectedPage()->pagination();
}
bool FrameViewServices::imageAnimationEnabled() const
{
    return protectedPage()->imageAnimationEnabled();
}
bool FrameViewServices::inLowQualityImageInterpolationMode() const
{
    return protectedPage()->inLowQualityImageInterpolationMode();
}
OptionSet<FilterRenderingMode> FrameViewServices::preferredFilterRenderingModes(const GraphicsContext& arg0) const
{
    return protectedPage()->preferredFilterRenderingModes(arg0);
}
Headroom FrameViewServices::displayEDRHeadroom() const
{
    #if HAVE(SUPPORT_HDR_DISPLAY)
    return protectedPage()->displayEDRHeadroom();
#else
    return Headroom::None;
#endif
}
bool FrameViewServices::hdrLayersRequireTonemapping() const
{
    #if HAVE(SUPPORT_HDR_DISPLAY)
    return protectedPage()->hdrLayersRequireTonemapping();
#else
    return false;
#endif
}
Color FrameViewServices::underPageBackgroundColorOverride() const
{
    return protectedPage()->underPageBackgroundColorOverride();
}
bool FrameViewServices::shouldBuildInteractionRegions() const
{
    #if ENABLE(INTERACTION_REGIONS_IN_EVENT_REGION)
    return protectedPage()->shouldBuildInteractionRegions();
#else
    return false;
#endif
}
bool FrameViewServices::shouldBuildEditableRegion() const
{
    #if ENABLE(EDITABLE_REGION)
    return protectedPage()->shouldBuildEditableRegion();
#else
    return false;
#endif
}
MonotonicTime FrameViewServices::lastRenderingUpdateTimestamp() const
{
    return protectedPage()->lastRenderingUpdateTimestamp();
}
void FrameViewServices::scheduleRenderingUpdate(OptionSet<RenderingUpdateStep> arg0)
{
    protectedPage()->scheduleRenderingUpdate(arg0);
}
void FrameViewServices::setPageIsPainting(bool arg0)
{
    #ifndef NDEBUG
    protectedPage()->setIsPainting(arg0);
#else
    UNUSED_PARAM(arg0);
#endif
}
bool FrameViewServices::pageIsPainting() const
{
    #ifndef NDEBUG
    return protectedPage()->isPainting();
#else
    return false;
#endif
}
bool FrameViewServices::hasLocalDataForURL(const URL& arg0) const
{
    return protectedPage()->hasLocalDataForURL(arg0);
}
URL FrameViewServices::applyLinkDecorationFiltering(const URL& arg0, LinkDecorationFilteringTrigger arg1) const
{
    return protectedPage()->applyLinkDecorationFiltering(arg0, arg1);
}
void FrameViewServices::addRelevantRepaintedObject(const RenderObject& arg0, const LayoutRect& arg1)
{
    protectedPage()->addRelevantRepaintedObject(arg0, arg1);
}
void FrameViewServices::addRelevantUnpaintedObject(const RenderObject& arg0, const LayoutRect& arg1)
{
    protectedPage()->addRelevantUnpaintedObject(arg0, arg1);
}
void FrameViewServices::didLayout(bool arg0)
{
    #if PLATFORM(IOS_FAMILY)
    protectedPage()->chrome().client().didLayout(arg0 ? Scroll : NormalLayout);
#else
    UNUSED_PARAM(arg0);
#endif
}
void FrameViewServices::willPaintContents(bool flattened)
{
    if (flattened) {
        if (auto* view = localView())
            view->notifyWidgetsInAllFrames(WidgetNotification::WillPaintFlattened);
    }
}
void FrameViewServices::didPaintContents(bool flattened, bool paintingDisabled)
{
    if (auto* view = localView()) {
        if (flattened)
            view->notifyWidgetsInAllFrames(WidgetNotification::DidPaintFlattened);
        if (!paintingDisabled)
            view->firePaintRelatedMilestonesIfNeeded();
    }
}
GraphicsLayerFactory* FrameViewServices::graphicsLayerFactory() const
{
    return protectedPage()->chrome().client().graphicsLayerFactory();
}
void FrameViewServices::attachRootGraphicsLayer(GraphicsLayer* arg0)
{
    if (auto* frame = dynamicDowncast<LocalFrame>(m_view.frame()))
        protectedPage()->chrome().client().attachRootGraphicsLayer(*frame, arg0);
}
void FrameViewServices::didFlushCompositingLayers()
{
    #if PLATFORM(IOS_FAMILY)
    protectedPage()->chrome().client().didFlushCompositingLayers();
#endif
}
void FrameViewServices::didAddHeaderLayer(GraphicsLayer& arg0)
{
    protectedPage()->chrome().client().didAddHeaderLayer(arg0);
}
void FrameViewServices::didAddFooterLayer(GraphicsLayer& arg0)
{
    protectedPage()->chrome().client().didAddFooterLayer(arg0);
}
CompositingTriggerFlags FrameViewServices::allowedCompositingTriggers() const
{
    return protectedPage()->chrome().client().allowedCompositingTriggers();
}
std::optional<CompositingPolicy> FrameViewServices::compositingPolicyOverride() const
{
    return protectedPage()->compositingPolicyOverride();
}
bool FrameViewServices::shouldUseTiledBacking() const
{
    return localView() && protectedPage()->chrome().client().shouldUseTiledBackingForFrameView(*localView());
}
bool FrameViewServices::isUsingUISideCompositing() const
{
    return protectedPage()->chrome().client().isUsingUISideCompositing();
}
bool FrameViewServices::hasStablePageScaleFactor() const
{
    return protectedPage()->chrome().client().hasStablePageScaleFactor();
}
const FixedContainerEdges& FrameViewServices::fixedContainerEdges() const
{
    return protectedPage()->fixedContainerEdges();
}
void FrameViewServices::setNeedsFixedContainerEdgesUpdate()
{
    protectedPage()->chrome().client().setNeedsFixedContainerEdgesUpdate();
}
void FrameViewServices::pageExtendedBackgroundColorDidChange()
{
    protectedPage()->chrome().client().pageExtendedBackgroundColorDidChange();
}
size_t FrameViewServices::pageOverlayCount() const
{
    return protectedPage()->pageOverlayController().overlayCount();
}
bool FrameViewServices::hasDocumentOverlays() const
{
    return protectedPage()->pageOverlayController().hasDocumentOverlays();
}
GraphicsLayer* FrameViewServices::layerWithDocumentOverlays()
{
    return &protectedPage()->pageOverlayController().layerWithDocumentOverlays();
}
ScrollingNodeRegistry* FrameViewServices::scrollingNodeRegistry() const
{
    return protectedPage()->scrollingCoordinator();
}
PerformanceLoggingClient* FrameViewServices::performanceLoggingClient() const
{
    return protectedPage()->performanceLoggingClient();
}
void FrameViewServices::ensureScrollbarsController(ScrollableArea& arg0, bool arg1) const
{
    Ref page = protectedPage();
    page->chrome().client().ensureScrollbarsController(page.get(), arg0, arg1);
}
void FrameViewServices::didStartOverflowScroll()
{
    #if PLATFORM(IOS_FAMILY)
    protectedPage()->chrome().client().didStartOverflowScroll();
#endif
}
void FrameViewServices::didEndOverflowScroll()
{
    #if PLATFORM(IOS_FAMILY)
    protectedPage()->chrome().client().didEndOverflowScroll();
#endif
}
void FrameViewServices::attachWheelEventTestMonitorIfNeeded(ScrollableArea& area) const
{
    Ref page = protectedPage();
    if (!page->isMonitoringWheelEvents())
        return;
    area.scrollAnimator().setWheelEventTestMonitor(page->wheelEventTestMonitor());
}
void FrameViewServices::attachWheelEventTestMonitorIfNeeded(ScrollAnimator& arg0) const
{
    if (RefPtr monitor = protectedPage()->wheelEventTestMonitor()) arg0.setWheelEventTestMonitor(WTF::move(monitor));
}
bool FrameViewServices::isHandlingWheelEvent() const
{
    auto* frame = dynamicDowncast<LocalFrame>(m_view.frame()); return frame && frame->eventHandler().isHandlingWheelEvent();
}
DoublePoint FrameViewServices::lastKnownMousePosition() const
{
    auto* frame = dynamicDowncast<LocalFrame>(m_view.frame()); return frame ? frame->eventHandler().lastKnownMousePosition() : DoublePoint { };
}
void FrameViewServices::scheduleCursorUpdate()
{
    if (auto* frame = dynamicDowncast<LocalFrame>(m_view.frame())) frame->eventHandler().scheduleCursorUpdate();
}
void FrameViewServices::showPopupMenu(PopupMenu& popup, const IntRect& rect, int selectedIndex)
{
    if (RefPtr view = localView())
        popup.show(rect, *view, selectedIndex);
}
RefPtr<SearchPopupMenu> FrameViewServices::createSearchPopupMenu(PopupMenuClient& arg0) const
{
    return protectedPage()->chrome().createSearchPopupMenu(arg0);
}
std::optional<LayerHostingContextIdentifier> FrameViewServices::remoteLayerHostingContext(const RenderWidget& widget) const
{
    RefPtr frame = widget.remoteFrame();
    return frame ? frame->layerHostingContextIdentifier() : std::nullopt;
}
std::optional<String> FrameViewServices::remoteLayerTreeAsText(const RenderWidget& widget, size_t indent, OptionSet<LayerTreeAsTextOptions> options) const
{
    RefPtr frame = widget.remoteFrame();
    if (!frame)
        return std::nullopt;
    return frame->client().layerTreeAsText(indent, options);
}
VisiblePosition FrameViewServices::visiblePositionForPoint(const IntPoint& arg0) const
{
    auto* frame = dynamicDowncast<LocalFrame>(m_view.frame()); return frame ? frame->visiblePositionForPoint(arg0) : VisiblePosition { };
}
std::optional<SimpleRange> FrameViewServices::rangeForPoint(const IntPoint& arg0)
{
    auto* frame = dynamicDowncast<LocalFrame>(m_view.frame()); return frame ? frame->rangeForPoint(arg0) : std::nullopt;
}
RemoteFrame* NODELETE RenderWidget::remoteFrame() const
{
    return dynamicDowncast<RemoteFrame>(frameOwnerElement().contentFrame());
}


LocalFrameViewLayoutContext& FrameViewServices::layoutContext()
{
    RELEASE_ASSERT(localView());
    return localView()->layoutContext();
}
bool FrameViewServices::isPainting() const
{
    RELEASE_ASSERT(localView());
    return localView()->isPainting();
}
bool FrameViewServices::needsLayout() const
{
    RELEASE_ASSERT(localView());
    return localView()->needsLayout();
}
void FrameViewServices::willRecalcStyle()
{
    RELEASE_ASSERT(localView());
    localView()->willRecalcStyle();
}
void FrameViewServices::styleAndRenderTreeDidChange()
{
    RELEASE_ASSERT(localView());
    localView()->styleAndRenderTreeDidChange();
}
void FrameViewServices::viewportContentsChanged()
{
    RELEASE_ASSERT(localView());
    localView()->viewportContentsChanged();
}
void FrameViewServices::updateBaseBackgroundColorIfNecessary()
{
    RELEASE_ASSERT(localView());
    localView()->updateBaseBackgroundColorIfNecessary();
}
void FrameViewServices::flushAnyPendingPostLayoutTasks()
{
    RELEASE_ASSERT(localView());
    localView()->flushAnyPendingPostLayoutTasks();
}
void FrameViewServices::willDestroyRenderTree()
{
    RELEASE_ASSERT(localView());
    localView()->willDestroyRenderTree();
}
void FrameViewServices::didDestroyRenderTree()
{
    RELEASE_ASSERT(localView());
    localView()->didDestroyRenderTree();
}
void FrameViewServices::fireLayoutRelatedMilestonesIfNeeded()
{
    RELEASE_ASSERT(localView());
    localView()->fireLayoutRelatedMilestonesIfNeeded();
}
bool FrameViewServices::isVisuallyNonEmpty() const
{
    RELEASE_ASSERT(localView());
    return localView()->isVisuallyNonEmpty();
}
bool FrameViewServices::hasEverPainted() const
{
    RELEASE_ASSERT(localView());
    return localView()->hasEverPainted();
}
const WeakHashSet<ScrollableArea>* FrameViewServices::scrollableAreas() const
{
    RELEASE_ASSERT(localView());
    return localView()->scrollableAreas();
}
const WeakHashSet<ScrollableArea>* FrameViewServices::scrollableAreasForAnimatedScroll() const
{
    RELEASE_ASSERT(localView());
    return localView()->scrollableAreasForAnimatedScroll();
}
void FrameViewServices::adjustScrollAnchoringPositionForScrollableAreas()
{
    RELEASE_ASSERT(localView());
    localView()->adjustScrollAnchoringPositionForScrollableAreas();
}
ScrollableArea* FrameViewServices::scrollableAreaForNode(ContainerNode& node)
{
    RELEASE_ASSERT(localView());
    return localView()->scrollableAreaForNode(node);
}
void FrameViewServices::invalidateScrollbarsForAllScrollableAreas()
{
    RELEASE_ASSERT(localView());
    localView()->invalidateScrollbarsForAllScrollableAreas();
}
void FrameViewServices::setIsInWindow(bool value)
{
    RELEASE_ASSERT(localView());
    localView()->setIsInWindow(value);
}
float FrameViewServices::absoluteToDocumentScaleFactor(std::optional<float> zoom) const
{
    RELEASE_ASSERT(localView());
    return localView()->absoluteToDocumentScaleFactor(zoom);
}
FloatSize FrameViewServices::documentToClientOffset() const
{
    RELEASE_ASSERT(localView());
    return localView()->documentToClientOffset();
}
FloatRect FrameViewServices::absoluteToDocumentRect(FloatRect rect, std::optional<float> zoom) const
{
    RELEASE_ASSERT(localView());
    return localView()->absoluteToDocumentRect(rect, zoom);
}
FloatRect FrameViewServices::documentToClientRect(FloatRect rect) const
{
    RELEASE_ASSERT(localView());
    return localView()->documentToClientRect(rect);
}
bool FrameViewServices::isTransparent() const
{
    RELEASE_ASSERT(localView());
    return localView()->isTransparent();
}
}
