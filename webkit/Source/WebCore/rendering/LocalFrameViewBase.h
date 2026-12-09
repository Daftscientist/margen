/*
   Copyright (C) 1997 Martin Jones (mjones@kde.org)
             (C) 1998 Waldo Bastian (bastian@kde.org)
             (C) 1998, 1999 Torben Weis (weis@kde.org)
             (C) 1999 Lars Knoll (knoll@kde.org)
             (C) 1999 Antti Koivisto (koivisto@kde.org)
   Copyright (C) 2004-2019 Apple Inc. All rights reserved.

   This library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Library General Public
   License as published by the Free Software Foundation; either
   version 2 of the License, or (at your option) any later version.

   This library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Library General Public License for more details.

   You should have received a copy of the GNU Library General Public License
   along with this library; see the file COPYING.LIB.  If not, write to
   the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
   Boston, MA 02110-1301, USA.
*/

#pragma once

#include <WebCore/BoxSides.h>
#include <WebCore/Color.h>
#include <WebCore/FrameView.h>
#include <WebCore/LayoutMilestone.h>
#include <WebCore/LayoutRect.h>
#include <WebCore/LocalFrameViewLayoutContext.h>
#include <WebCore/Pagination.h>
#include <WebCore/PaintPhase.h>
#include <WebCore/RenderPtr.h>
#include <WebCore/SimpleRange.h>
#include <wtf/Function.h>
#include <wtf/text/AtomString.h>
#include <wtf/HashSet.h>
#include <wtf/ListHashSet.h>
#include <wtf/TZoneMalloc.h>
#include <wtf/WeakHashSet.h>
#include <wtf/WeakRef.h>
#include <wtf/text/WTFString.h>

namespace WTF {
class TextStream;
}

namespace WebCore {

class AXObjectCache;
class ContainerNode;
class Element;
class FloatSize;
class GraphicsContext;
class HTMLFrameOwnerElement;
class RegionContext;
class RenderBox;
class RenderElement;
class RenderLayer;
class RenderLayerModelObject;
class RenderObject;
class RenderReplaced;
class RenderScrollbarPart;
class RenderView;
class RenderWidget;
class ScrollingCoordinator;
class ScrollAnchoringController;
class FrameViewLayoutClient;
class FrameViewPaintClient;
class FrameViewStyleClient;
class RenderViewPaintState;
class TemporarySelectionChange;
class TiledBacking;

struct FixedContainerEdges;
struct FrameViewStageState;
struct ScrollRectToVisibleOptions;
struct SimpleRange;
struct VelocityData;

enum class NullGraphicsContextPaintInvalidationReasons : uint8_t;
enum class StyleColorOptions : uint8_t;
enum class TemporarySelectionOption : uint16_t;
enum class TiledBackingScrollability : uint8_t;

namespace Style {
class ComputedStyle;
}

Pagination::Mode NODELETE paginationModeForRenderStyle(const Style::ComputedStyle&);

enum class LayoutViewportConstraint : bool { Unconstrained, ConstrainedToDocumentRect };

using WeakElementEdges = RectEdges<WeakPtr<Element, WeakPtrImplWithEventTargetData>>;

class LocalFrameViewBase : public FrameView {
public:
    ~LocalFrameViewBase() override;
    friend class LocalFrameViewLayoutContext;
    Document* document() const { return host().document(); }
    enum class TriggerLayoutOrNot : bool { No, Yes };
    WEBCORE_EXPORT RenderView* NODELETE renderView() const;
    int mapFromLayoutToCSSUnits(LayoutUnit) const;
    LayoutUnit mapFromCSSToLayoutUnits(int) const;
    const LocalFrameViewLayoutContext& NODELETE layoutContext() const { return m_layoutContext; }
    LocalFrameViewLayoutContext& NODELETE layoutContext() { return m_layoutContext; }
    WEBCORE_EXPORT bool NODELETE didFirstLayout() const;
    WEBCORE_EXPORT bool needsLayout() const;
    WEBCORE_EXPORT void setNeedsLayoutAfterViewConfigurationChange();
    void scheduleSelectionUpdate();
    bool isAutoSizeEnabled() const { return host().isAutoSizeEnabled(); }
    bool hasEnoughContentForVisualMilestones() const { return host().hasEnoughContentForVisualMilestones(); }
    WEBCORE_EXPORT void setViewportConstrainedObjectsNeedLayout();
    ScrollPosition unscaledMinimumScrollPosition() const;
    ScrollPosition unscaledMaximumScrollPosition() const;
    IntPoint unscaledScrollOrigin() const;
    WEBCORE_EXPORT LayoutPoint minStableLayoutViewportOrigin() const;
    WEBCORE_EXPORT LayoutPoint maxStableLayoutViewportOrigin() const;
    void setBaseLayoutViewportOrigin(LayoutPoint, TriggerLayoutOrNot = TriggerLayoutOrNot::Yes);
    WEBCORE_EXPORT LayoutSize baseLayoutViewportSize() const;
    WEBCORE_EXPORT void setLayoutViewportOverrideRect(std::optional<LayoutRect>, TriggerLayoutOrNot = TriggerLayoutOrNot::Yes);
    std::optional<LayoutRect> layoutViewportOverrideRect() const { return m_layoutViewportOverrideRect; }
    WEBCORE_EXPORT void NODELETE setVisualViewportOverrideRect(std::optional<LayoutRect>);
    std::optional<LayoutRect> visualViewportOverrideRect() const { return m_visualViewportOverrideRect; }
    WEBCORE_EXPORT LayoutRect layoutViewportRect() const final;
    void updateLayoutViewportRect();
    WEBCORE_EXPORT LayoutRect visualViewportRect() const;
    static LayoutRect visibleDocumentRect(const FloatRect& visibleContentRect, float headerHeight, float footerHeight, const FloatSize& totalContentsSize, float pageScaleFactor);
    LayoutRect viewportConstrainedVisibleContentRect() const;
    LayoutRect rectForFixedPositionLayout() const;
    WEBCORE_EXPORT bool NODELETE hasViewportConstrainedObjects() const;
    float frameScaleFactor() const;
    LayoutPoint scrollPositionForFixedPosition() const;
    WEBCORE_EXPORT static LayoutPoint scrollPositionForFixedPosition(const LayoutRect& visibleContentRect, const LayoutSize& totalContentsSize, const LayoutPoint& scrollPosition, const LayoutPoint& scrollOrigin, float frameScaleFactor, bool fixedElementsLayoutRelativeToFrame, ScrollBehaviorForFixedElements, int headerHeight, int footerHeight);
    WEBCORE_EXPORT static LayoutSize expandedLayoutViewportSize(const LayoutSize& baseLayoutViewportSize, const LayoutSize& documentSize, double heightExpansionFactor);
    WEBCORE_EXPORT static LayoutRect computeUpdatedLayoutViewportRect(const LayoutRect& layoutViewport, const LayoutRect& documentRect, const LayoutSize& unobscuredContentSize, const LayoutRect& unobscuredContentRect, const LayoutSize& baseLayoutViewportSize, const LayoutPoint& stableLayoutViewportOriginMin, const LayoutPoint& stableLayoutViewportOriginMax, LayoutViewportConstraint);
    WEBCORE_EXPORT static LayoutPoint computeLayoutViewportOrigin(const LayoutRect& visualViewport, const LayoutPoint& stableLayoutViewportOriginMin, const LayoutPoint& stableLayoutViewportOriginMax, const LayoutRect& layoutViewport, ScrollBehaviorForFixedElements);
    static FloatRect insetClipLayerRect(const FloatPoint& scrollPosition, const FloatSize& totalContentsSize, const FloatBoxExtent& obscuredContentInsets, const FloatSize& sizeForVisibleContent);
    WEBCORE_EXPORT static FloatPoint positionForRootContentLayer(const FloatPoint& scrollPosition, const FloatPoint& scrollOrigin, const FloatBoxExtent& obscuredContentInsets, float headerHeight);
    WEBCORE_EXPORT FloatPoint positionForRootContentLayer() const;
    WEBCORE_EXPORT static float yPositionForHeaderLayer(const FloatPoint& scrollPosition, float topInset);
    WEBCORE_EXPORT static float yPositionForFooterLayer(const FloatPoint& scrollPosition, float topInset, float totalContentsHeight, float footerHeight);
    bool NODELETE fixedElementsLayoutRelativeToFrame() const;
    float documentToAbsoluteScaleFactor(std::optional<float> usedZoom = { }) const;
    float absoluteToDocumentScaleFactor(std::optional<float> usedZoom = { }) const;
    WEBCORE_EXPORT FloatRect absoluteToDocumentRect(FloatRect, std::optional<float> usedZoom = { }) const;
    WEBCORE_EXPORT FloatPoint absoluteToDocumentPoint(FloatPoint, std::optional<float> usedZoom = { }) const;
    WEBCORE_EXPORT DoublePoint absoluteToDocumentPoint(DoublePoint, std::optional<float> usedZoom = { }) const;
    FloatRect absoluteToClientRect(FloatRect, std::optional<float> usedZoom = { }) const;
    FloatSize documentToClientOffset() const;
    WEBCORE_EXPORT FloatRect documentToClientRect(FloatRect) const;
    FloatPoint documentToClientPoint(FloatPoint) const;
    DoublePoint documentToClientPoint(DoublePoint) const;
    WEBCORE_EXPORT FloatRect clientToDocumentRect(FloatRect) const;
    WEBCORE_EXPORT FloatPoint clientToDocumentPoint(FloatPoint) const;
    WEBCORE_EXPORT FloatRect clientToLayoutViewportRect(FloatRect) const;
    WEBCORE_EXPORT FloatPoint NODELETE clientToLayoutViewportPoint(FloatPoint) const;
    void updateLayoutAndStyleIfNeededRecursive(OptionSet<LayoutOptions> options = { }) { host().updateLayoutAndStyleIfNeededRecursive(options); }
    void flushAnyPendingPostLayoutTasks();
    LayoutRect fixedScrollableAreaBoundsInflatedForScrolling(const LayoutRect& uninflatedBounds) const;
    LayoutPoint scrollPositionRespectingCustomFixedPosition() const;
    ScrollBehaviorForFixedElements NODELETE scrollBehaviorForFixedElements() const;

    struct OverrideViewportSize {
        std::optional<float> width;
        std::optional<float> height;

        friend bool operator==(const OverrideViewportSize&, const OverrideViewportSize&) = default;
    };
    WEBCORE_EXPORT void setOverrideSizeForCSSDefaultViewportUnits(OverrideViewportSize);
    std::optional<OverrideViewportSize> overrideSizeForCSSDefaultViewportUnits() const { return m_defaultViewportSizeOverride; }
    WEBCORE_EXPORT void setSizeForCSSDefaultViewportUnits(FloatSize);
    void clearSizeOverrideForCSSDefaultViewportUnits();
    FloatSize sizeForCSSDefaultViewportUnits() const;
    void setShouldUseDynamicViewportUnitsAsDefault(bool value) { m_shouldUseDynamicViewportUnitsAsDefault = value; }
    bool shouldUseDynamicViewportUnitsAsDefault() const { return m_shouldUseDynamicViewportUnitsAsDefault; }
    WEBCORE_EXPORT void setOverrideSizeForCSSSmallViewportUnits(OverrideViewportSize);
    std::optional<OverrideViewportSize> overrideSizeForCSSSmallViewportUnits() const { return m_smallViewportSizeOverride; }
    WEBCORE_EXPORT void setSizeForCSSSmallViewportUnits(FloatSize);
    void clearSizeOverrideForCSSSmallViewportUnits();
    FloatSize sizeForCSSSmallViewportUnits() const;
    WEBCORE_EXPORT void setOverrideSizeForCSSLargeViewportUnits(OverrideViewportSize);
    std::optional<OverrideViewportSize> overrideSizeForCSSLargeViewportUnits() const { return m_largeViewportSizeOverride; }
    WEBCORE_EXPORT void setSizeForCSSLargeViewportUnits(FloatSize);
    void clearSizeOverrideForCSSLargeViewportUnits();
    FloatSize sizeForCSSLargeViewportUnits() const;
    FloatSize sizeForCSSDynamicViewportUnits() const;
    AtomString mediaType() const;
    WEBCORE_EXPORT void setMediaType(const AtomString&);
    void adjustMediaTypeForPrinting(bool printing);
    // Page and LocalFrameView both store a Pagination value. Page::pagination() is set only by API,
    // and LocalFrameView::pagination() is set only by CSS. Page::pagination() will affect all
    // FrameViews in the back/forward cache, but LocalFrameView::pagination() only affects the current
    // LocalFrameView. LocalFrameView::pagination() will return m_pagination if it has been set. Otherwise,
    // it will return Page::pagination() since currently there are no callers that need to
    // distinguish between the two.
    const Pagination& NODELETE pagination() const LIFETIME_BOUND;
    void setPagination(const Pagination&);
    FloatSize calculateSizeForCSSViewportUnitsOverride(std::optional<OverrideViewportSize>) const;
    void overrideWidthForCSSDefaultViewportUnits(float);
    void resetOverriddenWidthForCSSDefaultViewportUnits();
    void overrideWidthForCSSSmallViewportUnits(float);
    void resetOverriddenWidthForCSSSmallViewportUnits();
    void overrideWidthForCSSLargeViewportUnits(float);
    void resetOverriddenWidthForCSSLargeViewportUnits();

    struct PaintingState {
        OptionSet<PaintBehavior> paintBehavior;
        bool isTopLevelPainter;
        bool isFlatteningPaintOfRootFrame;
        PaintingState()
            : paintBehavior()
            , isTopLevelPainter(false)
            , isFlatteningPaintOfRootFrame(false)
        {
        }
    };
#if ASSERT_ENABLED
    struct AutoPreventLayerAccess {
        AutoPreventLayerAccess(LocalFrameViewBase* view)
            : frameView(view)
            , oldPreventLayerAccess(view && view->layerAccessPrevented())
        {
            if (view)
                view->setLayerAcessPrevented(true);
        }

        ~AutoPreventLayerAccess()
        {
            if (frameView)
                frameView->setLayerAcessPrevented(oldPreventLayerAccess);
        }

    private:
        SingleThreadWeakPtr<LocalFrameViewBase> frameView;
        bool oldPreventLayerAccess { false };
    };

    void setLayerAcessPrevented(bool prevented) { m_layerAccessPrevented = prevented; }
    bool layerAccessPrevented() const { return m_layerAccessPrevented; }
#else
    struct AutoPreventLayerAccess {
        AutoPreventLayerAccess(LocalFrameViewBase*) { }
    };
#endif
    void setNeedsOneShotDrawingSynchronization();
    void setCannotBlitToWindow();
    void setIsOverlapped(bool);
    void setContentIsOpaque(bool);
    void addSlowRepaintObject(RenderElement&);
    void removeSlowRepaintObject(RenderElement&);
    bool NODELETE hasSlowRepaintObject(const RenderElement& renderer) const;
    bool NODELETE hasSlowRepaintObjects() const;
    SingleThreadWeakKeyHashSet<RenderElement>* slowRepaintObjects() const LIFETIME_BOUND { return m_slowRepaintObjects.get(); }
    void addViewportConstrainedObject(RenderLayerModelObject&);
    void removeViewportConstrainedObject(RenderLayerModelObject&);
    const SingleThreadWeakHashSet<RenderLayerModelObject>* viewportConstrainedObjects() const LIFETIME_BOUND { return m_viewportConstrainedObjects.get(); }
    bool hasAnchorPositionedViewportConstrainedObjects() const;
    void NODELETE clearCachedHasAnchorPositionedViewportConstrainedObjects();
    WEBCORE_EXPORT void paintContents(GraphicsContext&, const IntRect& dirtyRect, SecurityOriginPaintPolicy = SecurityOriginPaintPolicy::AnyOrigin, RegionContext* = nullptr) final;
    // Defined with the paint family (paint/g5/v): called by painters only.
    void willPaintContents(GraphicsContext&, const IntRect& dirtyRect, PaintingState&, RegionContext* = nullptr);
    void didPaintContents(GraphicsContext&, const IntRect& dirtyRect, PaintingState&);
    WEBCORE_EXPORT void NODELETE setPaintBehavior(OptionSet<PaintBehavior>);
    WEBCORE_EXPORT OptionSet<PaintBehavior> NODELETE paintBehavior() const;
    bool NODELETE isPainting() const;
    bool hasEverPainted() const { return !!m_lastPaintTime; }
    void setLastPaintTime(MonotonicTime lastPaintTime) { m_lastPaintTime = lastPaintTime; }
    static MonotonicTime currentPaintTimeStamp() { return sCurrentPaintTimeStamp; } // returns 0 if not painting
    void incrementVisuallyNonEmptyCharacterCount(const String&);
    void incrementVisuallyNonEmptyPixelCount(const IntSize&);
    bool isVisuallyNonEmpty() const { return m_contentQualifiesAsVisuallyNonEmpty; }
    WEBCORE_EXPORT void setTracksRepaints(bool);
    bool isTrackingRepaints() const { return m_isTrackingRepaints; }
    WEBCORE_EXPORT void resetTrackedRepaints();
    const Vector<FloatRect>& trackedRepaintRects() const LIFETIME_BOUND { return m_trackedRepaintRects; }
    String trackedRepaintRectsAsText() const;
    void addTrackedRepaintRect(const FloatRect&);
    void NODELETE incrementVisuallyNonEmptyCharacterCountSlowCase(const String&);
    void repaintContentRectangle(const IntRect&) final;
    void paintContents(GraphicsContext&, const IntRect& dirtyRect, Node* subtreePaintRoot, SecurityOriginPaintPolicy, RegionContext*);

    void setNeedsCompositingConfigurationUpdate();
    void setNeedsCompositingGeometryUpdate();
    void setDescendantsNeedUpdateBackingAndHierarchyTraversal();
    WEBCORE_EXPORT void recalculateScrollbarOverlayStyle();
    void updateBaseBackgroundColorIfNecessary();
    WEBCORE_EXPORT bool NODELETE isTransparent() const;
    WEBCORE_EXPORT void setTransparent(bool isTransparent);
    bool NODELETE hasOpaqueBackground() const;
    void invalidateForBaseBackgroundChange();
    WEBCORE_EXPORT Color NODELETE baseBackgroundColor() const;
    WEBCORE_EXPORT void setBaseBackgroundColor(const Color&);
    void updateExtendBackgroundIfNecessary();
    bool hasExtendedBackgroundRectForPainting() const;
    IntRect extendedBackgroundRectForPainting() const;
    WEBCORE_EXPORT Color documentBackgroundColor() const;
    WEBCORE_EXPORT bool useDarkAppearance() const final;
    OptionSet<StyleColorOptions> styleColorOptions() const;
    RenderElement* NODELETE rendererForColorScheme() const;
    bool NODELETE isViewForDocumentInFrame() const;

    void updateLayerPositionsAfterOverflowScroll(RenderLayer&);
    void viewportContentsChanged();
    ScrollableArea* scrollableAreaForNode(ContainerNode&);
    bool isFrameViewScrollCorner(const RenderScrollbarPart& scrollCorner) const { return m_scrollCorner.get() == &scrollCorner; }
    // isScrollable() takes an optional Scrollability parameter that allows the caller to define what they mean by 'scrollable.'
    enum class Scrollability { Scrollable, ScrollableOrRubberbandable };
    WEBCORE_EXPORT bool isScrollable(Scrollability definitionOfScrollable = Scrollability::Scrollable);
    enum ScrollbarModesCalculationStrategy { RulesFromWebContentOnly, AnyRule };
    void calculateScrollbarModesForLayout(ScrollbarMode& hMode, ScrollbarMode& vMode, ScrollbarModesCalculationStrategy = AnyRule);
    typedef WeakHashSet<ScrollableArea> ScrollableAreaSet;
    WEBCORE_EXPORT bool addScrollableArea(ScrollableArea*);
    WEBCORE_EXPORT bool removeScrollableArea(ScrollableArea*);
    bool NODELETE containsScrollableArea(ScrollableArea*) const;
    const ScrollableAreaSet* scrollableAreas() const LIFETIME_BOUND { return m_scrollableAreas.get(); }
    void addScrollableAreaForAnimatedScroll(ScrollableArea*);
    void removeScrollableAreaForAnimatedScroll(ScrollableArea*);
    const ScrollableAreaSet* scrollableAreasForAnimatedScroll() const LIFETIME_BOUND { return m_scrollableAreasForAnimatedScroll.get(); }
    void updateWidgetPositions();
    void scheduleUpdateWidgetPositions();
    void didAddWidgetToRenderTree(Widget&);
    void willRemoveWidgetFromRenderTree(Widget&);
    const HashSet<SingleThreadWeakRef<Widget>>& widgetsInRenderTree() const LIFETIME_BOUND { return m_widgetsInRenderTree; }
    void didChangeScrollOffset();
    void invalidateScrollbarsForAllScrollableAreas();
    void addScrollableAreaForScrollAnchoring(ScrollableArea&);
    void removeScrollableAreaForScrollAnchoring(ScrollableArea&);
    const ScrollableAreaSet* scrollableAreasForScrollAnchoring() const LIFETIME_BOUND { return m_anchoringScrollableAreas.get(); }
    void dequeueScrollableAreaForScrollAnchoringUpdate(ScrollableArea&);
    void queueScrollableAreaForScrollAnchoringUpdate(ScrollableArea&);
    void clearScrollAnchorsInScrollableAreas();
    void updateScrollAnchoringBeforeLayoutForScrollableAreas();
    void adjustScrollAnchoringPositionForScrollableAreas();
    ScrollAnchoringController* scrollAnchoringController() const final { return m_scrollAnchoringController.get(); }
    int scrollbarGutterWidth(bool isHorizontalWritingMode = true) const;
    void applyOverflowToViewport(const RenderElement&, ScrollbarMode& hMode, ScrollbarMode& vMode);
    void updateWidgetPositionsTimerFired();
    void scrollableAreaSetChanged();
    RenderElement* viewportRenderer() const;

    void willRecalcStyle();
    void styleAndRenderTreeDidChange() override;

    // The typed stage clients (G5 V, rendering/stage/v). The upper-stage implementations are in
    // layout/algorithms/g5/v (layout), paint/g5/v (paint, style). A view without the service of a
    // family stops with a capability assertion in the entries that cannot answer without it.
    FrameViewLayoutClient& layoutStageClient() const;
    FrameViewPaintClient& paintStageClient() const;
    FrameViewStyleClient& styleStageClient() const;
    FrameViewLayoutClient* layoutStageClientIfAvailable() const;
    FrameViewPaintClient* paintStageClientIfAvailable() const;
    FrameViewStyleClient* styleStageClientIfAvailable() const;
    // Drops the cached typed handles; the next execution request rebinds them to the services of the
    // document at that time. Every family calls it from willDetachRenderer.
    void releaseStageHandles() const;
    LayoutRect layoutViewportRectIncludingObscuredInsets() const;
    IntSize scrollGeometryContentSize() const { return m_scrollGeometryContentSize; }
    bool speculativeTilingEnabled() const { return m_speculativeTilingEnabled; }
    RenderReplaced* embeddedSVGRoot() const;
    void NODELETE topContentDirectionDidChange();
    bool hasFlippedBlockRenderers() const { return m_hasFlippedBlockRenderers; }
    void setHasFlippedBlockRenderers(bool b) { m_hasFlippedBlockRenderers = b; }
    std::optional<FloatRect> viewExposedRect() const { return m_viewExposedRect; }
    void willDestroyRenderTree();
    void NODELETE didDestroyRenderTree();
    WEBCORE_EXPORT void scrollbarStyleDidChange();
    void scrollbarWidthChanged(ScrollbarWidth) override;
#if PLATFORM(IOS_FAMILY)
    bool useCustomFixedPositionLayoutRect() const;
    IntRect customFixedPositionLayoutRect() const { return m_customFixedPositionLayoutRect; }
#else
    bool useCustomFixedPositionLayoutRect() const { return false; }
#endif

protected:
    friend class IntegratedFrameViewLayout;
    friend class IntegratedFrameViewPaint;
    bool m_isPainting { false };
    LocalFrameViewBase();
    LocalFrameViewLayoutContext m_layoutContext;
    LayoutPoint m_layoutViewportOrigin;
    std::optional<LayoutRect> m_layoutViewportOverrideRect;
    std::optional<LayoutRect> m_visualViewportOverrideRect; // Used when the iOS keyboard is showing.
    ScrollPinningBehavior m_scrollPinningBehavior { ScrollPinningBehavior::DoNotPin };
    std::unique_ptr<SingleThreadWeakHashSet<RenderLayerModelObject>> m_viewportConstrainedObjects;
    AtomString m_mediaType;
    AtomString m_mediaTypeWhenNotPrinting;
    std::optional<OverrideViewportSize> m_defaultViewportSizeOverride;
    std::optional<OverrideViewportSize> m_smallViewportSizeOverride;
    std::optional<OverrideViewportSize> m_largeViewportSizeOverride;
    bool m_shouldUseDynamicViewportUnitsAsDefault { false };
    Pagination m_pagination;
    static MonotonicTime sCurrentPaintTimeStamp; // used for detecting decoded resource thrash in the cache
    std::unique_ptr<SingleThreadWeakKeyHashSet<RenderElement>> m_slowRepaintObjects;
    MonotonicTime m_lastPaintTime;
    Vector<FloatRect> m_trackedRepaintRects;
    OptionSet<PaintBehavior> m_paintBehavior;
    unsigned m_visuallyNonEmptyCharacterCount { 0 };
    unsigned m_visuallyNonEmptyPixelCount { 0 };
    unsigned m_textRendererCountForVisuallyNonEmptyCharacters { 0 };
    mutable std::optional<bool> m_hasAnchorPositionedViewportConstrainedObjects;
    static const unsigned visualCharacterThreshold = 200;
    static const unsigned visualPixelThreshold = 32 * 32;
    bool m_cannotBlitToWindow { false };
    bool m_isOverlapped { false };
    bool m_contentIsOpaque { false };
    bool m_isTrackingRepaints { false }; // Used for testing.
    bool m_contentQualifiesAsVisuallyNonEmpty { false };
    bool m_hasReachedSignificantRenderedTextThreshold { false };
#if ASSERT_ENABLED
    bool m_layerAccessPrevented { false };
#endif
    Color m_baseBackgroundColor { Color::white };
    bool m_isTransparent { false };
#if ENABLE(DARK_MODE_CSS)
    OptionSet<StyleColorOptions> m_styleColorOptions;
#endif
    HashSet<SingleThreadWeakRef<Widget>> m_widgetsInRenderTree;
    RenderPtr<RenderScrollbarPart> m_scrollCorner;
    Timer m_updateWidgetPositionsTimer;
    std::unique_ptr<ScrollableAreaSet> m_scrollableAreas;
    std::unique_ptr<ScrollableAreaSet> m_scrollableAreasForAnimatedScroll;
    std::unique_ptr<ScrollableAreaSet> m_anchoringScrollableAreas;
    enum class ViewportRendererType : uint8_t { None, Document, Body };
    ViewportRendererType m_viewportRendererType { ViewportRendererType::None };
    ScrollableAreaSet m_scrollableAreasWithScrollAnchoringControllersNeedingUpdate;
    std::unique_ptr<ScrollAnchoringController> m_scrollAnchoringController;
    bool m_canHaveScrollbars { true };
    std::optional<FloatRect> m_viewExposedRect;
    IntSize m_scrollGeometryContentSize;
    bool m_needsDeferredScrollbarsUpdate { false };
    bool m_needsDeferredPositionScrollbarLayers { false };
    bool m_speculativeTilingEnabled { false };
    bool m_hasFlippedBlockRenderers { false };
#if PLATFORM(IOS_FAMILY)
    bool m_useCustomFixedPositionLayoutRect { false };
    IntRect m_customFixedPositionLayoutRect;
#endif

private:
    // The original paintContents() body (G5 V), reached only through FrameViewPaintClient.
    void paintContentsImplementation(GraphicsContext&, const IntRect& dirtyRect, Node* subtreePaintRoot, SecurityOriginPaintPolicy, RegionContext*);
    FrameViewStageState& ensureStageState() const;
    // Cached typed stage handles (rendering/stage/v); created on the first execution request.
    mutable std::unique_ptr<FrameViewStageState> m_stageState;
};

} // namespace WebCore

SPECIALIZE_TYPE_TRAITS_BEGIN(WebCore::LocalFrameViewBase)
static bool isType(const WebCore::FrameView& view) { return view.viewType() == WebCore::FrameView::Type::Local; }
static bool isType(const WebCore::Widget& widget) { return widget.isLocalFrameView(); }
SPECIALIZE_TYPE_TRAITS_END()
