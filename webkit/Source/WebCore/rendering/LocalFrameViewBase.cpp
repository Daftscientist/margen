/*
 * Copyright (C) 1998, 1999 Torben Weis <weis@kde.org>
 *                     1999 Lars Knoll <knoll@kde.org>
 *                     1999 Antti Koivisto <koivisto@kde.org>
 *                     2000 Dirk Mueller <mueller@kde.org>
 * Copyright (C) 2004-2026 Apple Inc. All rights reserved.
 *           (C) 2006 Graham Dennis (graham.dennis@gmail.com)
 *           (C) 2006 Alexey Proskuryakov (ap@nypop.com)
 * Copyright (C) 2009 Google Inc. All rights reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include "config.h"
#include "RenderElementStyleInlines.h"
#include "RenderElementInlines.h"
#include "ContainerNodeInlines.h"
#include "RenderListBox.h"
#include "ScrollbarsController.h"
#include "RenderSVGRoot.h"
#include "LegacyRenderSVGRoot.h"
#include "HTMLHtmlElement.h"
#include "HTMLFrameOwnerElement.h"
#include "RenderWidget.h"
#include "RenderScrollbarPart.h"
#include "ScrollAnchoringController.h"
#include "DocumentHost.h"
#include "ScrollingNodeRegistry.h"
#include "RenderLayerCompositor.h"
#include "RenderLayerScrollableArea.h"
#include "GraphicsContext.h"
#include "AccessibilityRegionContext.h"
#include "LocalFrameViewBase.h"
#include "Document.h"
#include "ContainerNodeInlines.h"
#include "RenderElementInlines.h"
#include "ColorBlending.h"
#include "HTMLBodyElement.h"
#include "CommonAtomStrings.h"
#include "StyleDocumentScope.h"
#include "DocumentQuirks.h"
#include "Quirks.h"
#include "RenderView.h"
#include "RenderBoxModelObject.h"
#include "RenderLayer.h"
#include "RenderObjectInlines.h"
#include "Settings.h"
#include "Logging.h"
#include "TiledBacking.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <wtf/text/TextStream.h>
namespace WebCore {
LocalFrameViewBase::LocalFrameViewBase()
    : m_layoutContext(*this)
    , m_mediaType(screenAtom())
    , m_updateWidgetPositionsTimer(*this, &LocalFrameViewBase::updateWidgetPositionsTimerFired)
{
}
LocalFrameViewBase::~LocalFrameViewBase() = default;

bool LocalFrameViewBase::didFirstLayout() const
{
    return layoutContext().didFirstLayout();
}

LayoutRect LocalFrameViewBase::fixedScrollableAreaBoundsInflatedForScrolling(const LayoutRect& uninflatedBounds) const
{
    LayoutPoint scrollPosition;
    LayoutSize topLeftExpansion;
    LayoutSize bottomRightExpansion;

    if (host().settings().visualViewportEnabled()) {
        // FIXME: this is wrong under zooming; uninflatedBounds is scaled but the scroll positions are not.
        scrollPosition = layoutViewportRect().location();
        topLeftExpansion = scrollPosition - unscaledMinimumScrollPosition();
        bottomRightExpansion = unscaledMaximumScrollPosition() - scrollPosition;
    } else {
        scrollPosition = scrollPositionRespectingCustomFixedPosition();
        topLeftExpansion = scrollPosition - minimumScrollPosition();
        bottomRightExpansion = maximumScrollPosition() - scrollPosition;
    }

    return LayoutRect(uninflatedBounds.location() - topLeftExpansion, uninflatedBounds.size() + topLeftExpansion + bottomRightExpansion);
}

LayoutPoint LocalFrameViewBase::scrollPositionRespectingCustomFixedPosition() const
{
#if PLATFORM(IOS_FAMILY)
    if (!host().settings().visualViewportEnabled())
        return useCustomFixedPositionLayoutRect() ? customFixedPositionLayoutRect().location() : scrollPosition();
#endif

    return scrollPositionForFixedPosition();
}

bool LocalFrameViewBase::hasViewportConstrainedObjects() const
{
    return m_viewportConstrainedObjects && !m_viewportConstrainedObjects->isEmptyIgnoringNullReferences();
}

LayoutSize LocalFrameViewBase::expandedLayoutViewportSize(const LayoutSize& baseLayoutViewportSize, const LayoutSize& documentSize, double heightExpansionFactor)
{
    if (!heightExpansionFactor)
        return baseLayoutViewportSize;

    auto documentHeight = documentSize.height();
    auto layoutViewportHeight = baseLayoutViewportSize.height();
    if (layoutViewportHeight > documentHeight)
        return baseLayoutViewportSize;

    if (auto expandedHeight = LayoutUnit((1 + heightExpansionFactor) * layoutViewportHeight); expandedHeight < documentHeight)
        layoutViewportHeight = expandedHeight;

    return { baseLayoutViewportSize.width(), std::min(documentHeight, layoutViewportHeight) };
}

LayoutRect LocalFrameViewBase::computeUpdatedLayoutViewportRect(const LayoutRect& layoutViewport, const LayoutRect& documentRect, const LayoutSize& unobscuredContentSize, const LayoutRect& unobscuredContentRect, const LayoutSize& baseLayoutViewportSize, const LayoutPoint& stableLayoutViewportOriginMin, const LayoutPoint& stableLayoutViewportOriginMax, LayoutViewportConstraint constraint)
{
    LayoutRect layoutViewportRect = layoutViewport;

    // The layout viewport is never smaller than baseLayoutViewportSize, and never be smaller than the unobscuredContentRect.
    LayoutSize constrainedSize = baseLayoutViewportSize;
    layoutViewportRect.setSize(constrainedSize.expandedTo(unobscuredContentSize));

    LayoutPoint layoutViewportOrigin = computeLayoutViewportOrigin(unobscuredContentRect, stableLayoutViewportOriginMin, stableLayoutViewportOriginMax, layoutViewportRect, ScrollBehaviorForFixedElements::StickToViewportBounds);

    // FIXME: Is this equivalent to calling computeLayoutViewportOrigin() with StickToDocumentBounds?
    if (constraint == LayoutViewportConstraint::ConstrainedToDocumentRect) {
        // The max stable layout viewport origin really depends on the size of the layout viewport itself, so we need to adjust the location of the layout viewport one final time to make sure it does not end up out of bounds of the document.
        // Without this adjustment (and with using the non-constrained unobscuredContentRect's size as the size of the layout viewport) the layout viewport can be pushed past the bounds of the document during rubber-banding, and cannot be pushed
        // back in until the user scrolls back in the other direction.
        layoutViewportOrigin.setX(clampTo<float>(layoutViewportOrigin.x().toFloat(), documentRect.x(), documentRect.maxX() - layoutViewportRect.width()));
        layoutViewportOrigin.setY(clampTo<float>(layoutViewportOrigin.y().toFloat(), documentRect.y(), documentRect.maxY() - layoutViewportRect.height()));
    }
    layoutViewportRect.setLocation(layoutViewportOrigin);

    return layoutViewportRect;
}

LayoutPoint LocalFrameViewBase::computeLayoutViewportOrigin(const LayoutRect& visualViewport, const LayoutPoint& stableLayoutViewportOriginMin, const LayoutPoint& stableLayoutViewportOriginMax, const LayoutRect& layoutViewport, ScrollBehaviorForFixedElements fixedBehavior)
{
    LayoutPoint layoutViewportOrigin = layoutViewport.location();
    bool allowRubberBanding = fixedBehavior == ScrollBehaviorForFixedElements::StickToViewportBounds;

    if (visualViewport.width() > layoutViewport.width()) {
        layoutViewportOrigin.setX(visualViewport.x());
        if (!allowRubberBanding) {
            if (layoutViewportOrigin.x() < stableLayoutViewportOriginMin.x())
                layoutViewportOrigin.setX(stableLayoutViewportOriginMin.x());
            else if (layoutViewportOrigin.x() > stableLayoutViewportOriginMax.x())
                layoutViewportOrigin.setX(stableLayoutViewportOriginMax.x());
        }
    } else {
        bool rubberbandingAtLeft = allowRubberBanding && visualViewport.x() < stableLayoutViewportOriginMin.x();
        bool rubberbandingAtRight = allowRubberBanding && (visualViewport.maxX() - layoutViewport.width()) > stableLayoutViewportOriginMax.x();

        if (visualViewport.x() < layoutViewport.x() || rubberbandingAtLeft)
            layoutViewportOrigin.setX(visualViewport.x());

        if (visualViewport.maxX() > layoutViewport.maxX() || rubberbandingAtRight)
            layoutViewportOrigin.setX(visualViewport.maxX() - layoutViewport.width());

        if (!rubberbandingAtLeft && layoutViewportOrigin.x() < stableLayoutViewportOriginMin.x())
            layoutViewportOrigin.setX(stableLayoutViewportOriginMin.x());

        if (!rubberbandingAtRight && layoutViewportOrigin.x() > stableLayoutViewportOriginMax.x())
            layoutViewportOrigin.setX(stableLayoutViewportOriginMax.x());
    }

    if (visualViewport.height() > layoutViewport.height()) {
        layoutViewportOrigin.setY(visualViewport.y());
        if (!allowRubberBanding) {
            if (layoutViewportOrigin.y() < stableLayoutViewportOriginMin.y())
                layoutViewportOrigin.setY(stableLayoutViewportOriginMin.y());
            else if (layoutViewportOrigin.y() > stableLayoutViewportOriginMax.y())
                layoutViewportOrigin.setY(stableLayoutViewportOriginMax.y());
        }
    } else {
        bool rubberbandingAtTop = allowRubberBanding && visualViewport.y() < stableLayoutViewportOriginMin.y();
        bool rubberbandingAtBottom = allowRubberBanding && (visualViewport.maxY() - layoutViewport.height()) > stableLayoutViewportOriginMax.y();

        if (visualViewport.y() < layoutViewport.y() || rubberbandingAtTop)
            layoutViewportOrigin.setY(visualViewport.y());

        if (visualViewport.maxY() > layoutViewport.maxY() || rubberbandingAtBottom)
            layoutViewportOrigin.setY(visualViewport.maxY() - layoutViewport.height());

        if (!rubberbandingAtTop && layoutViewportOrigin.y() < stableLayoutViewportOriginMin.y())
            layoutViewportOrigin.setY(stableLayoutViewportOriginMin.y());

        if (!rubberbandingAtBottom && layoutViewportOrigin.y() > stableLayoutViewportOriginMax.y())
            layoutViewportOrigin.setY(stableLayoutViewportOriginMax.y());
    }

    return layoutViewportOrigin;
}

void LocalFrameViewBase::setBaseLayoutViewportOrigin(LayoutPoint origin, TriggerLayoutOrNot layoutTriggering)
{
    ASSERT(host().settings().visualViewportEnabled());

    if (origin == m_layoutViewportOrigin)
        return;

    m_layoutViewportOrigin = origin;
    if (layoutTriggering == TriggerLayoutOrNot::Yes)
        setViewportConstrainedObjectsNeedLayout();

    if (TiledBacking* tiledBacking = host().tiledBacking()) {
        FloatRect layoutViewport = layoutViewportRect();
        layoutViewport.moveBy(unscaledScrollOrigin()); // tiledBacking deals in top-left relative coordinates.
        tiledBacking->setLayoutViewportRect(layoutViewport);
    }
}

void LocalFrameViewBase::setLayoutViewportOverrideRect(std::optional<LayoutRect> rect, TriggerLayoutOrNot layoutTriggering)
{
    if (rect == m_layoutViewportOverrideRect)
        return;

    LayoutRect oldRect = layoutViewportRect();
    m_layoutViewportOverrideRect = rect;
    LayoutRect newRect = layoutViewportRect();

    // Triggering layout on height changes is necessary to make bottom-fixed elements behave correctly.
    if (oldRect.height() != newRect.height())
        layoutTriggering = TriggerLayoutOrNot::Yes;

    LOG_WITH_STREAM(Scrolling, stream << "\nFrameView " << this << " setLayoutViewportOverrideRect() - changing override layout viewport from " << oldRect << " to " << valueOrDefault(m_layoutViewportOverrideRect) << " layoutTriggering " << (layoutTriggering == TriggerLayoutOrNot::Yes ? "yes" : "no"));

    if (layoutTriggering == TriggerLayoutOrNot::Yes) {
        if (oldRect != newRect)
            setViewportConstrainedObjectsNeedLayout();

        if (oldRect.size() != newRect.size()) {
            if (RefPtr document = this->document())
                document->updateViewportUnitsOnResize();
        }
    }
}

void LocalFrameViewBase::setVisualViewportOverrideRect(std::optional<LayoutRect> rect)
{
    m_visualViewportOverrideRect = rect;
}

LayoutSize LocalFrameViewBase::baseLayoutViewportSize() const
{
    return renderView() ? renderView()->borderBoxSize() : size();
}

LayoutPoint LocalFrameViewBase::minStableLayoutViewportOrigin() const
{
    return unscaledMinimumScrollPosition();
}

LayoutPoint LocalFrameViewBase::maxStableLayoutViewportOrigin() const
{
    LayoutPoint maxPosition = unscaledMaximumScrollPosition();
    maxPosition = (maxPosition - LayoutSize(0, headerHeight() + footerHeight())).expandedTo({ });
    return maxPosition;
}

IntPoint LocalFrameViewBase::unscaledScrollOrigin() const
{
    if (CheckedPtr renderView = this->renderView())
        return -renderView->unscaledDocumentRect().location(); // Akin to code in adjustViewSize().

    return { };
}

LayoutRect LocalFrameViewBase::layoutViewportRect() const
{
    if (m_layoutViewportOverrideRect)
        return m_layoutViewportOverrideRect.value();

    // Size of initial containing block, anchored at scroll position, in document coordinates (unchanged by scale factor).
    return LayoutRect(m_layoutViewportOrigin, baseLayoutViewportSize());
}

void LocalFrameViewBase::updateLayoutViewportRect()
{
    host().broadcastLayoutViewportRect(layoutViewportRect());
}

LayoutRect LocalFrameViewBase::visibleDocumentRect(const FloatRect& visibleContentRect, float headerHeight, float footerHeight, const FloatSize& totalContentsSize, float pageScaleFactor)
{
    float contentsHeight = totalContentsSize.height() - headerHeight - footerHeight;

    float rubberBandTop = std::min<float>(visibleContentRect.y(), 0);
    float visibleScaledDocumentTop = std::max<float>(visibleContentRect.y() - headerHeight, 0) + rubberBandTop;

    float rubberBandBottom = std::min<float>((totalContentsSize.height() - visibleContentRect.y()) - visibleContentRect.height(), 0);
    float visibleScaledDocumentBottom = std::min<float>(visibleContentRect.maxY() - headerHeight, contentsHeight) - rubberBandBottom;

    FloatRect visibleDocumentRect = visibleContentRect;
    visibleDocumentRect.setY(visibleScaledDocumentTop);
    visibleDocumentRect.setHeight(std::max<float>(visibleScaledDocumentBottom - visibleScaledDocumentTop, 0));
    visibleDocumentRect.scale(1 / pageScaleFactor);

    return LayoutRect(visibleDocumentRect);
}

LayoutRect LocalFrameViewBase::visualViewportRect() const
{
    if (m_visualViewportOverrideRect)
        return m_visualViewportOverrideRect.value();

    FloatRect visibleContentRect = this->visibleContentRect(LegacyIOSDocumentVisibleRect);
    return visibleDocumentRect(visibleContentRect, headerHeight(), footerHeight(), totalContentsSize(), frameScaleFactor());
}

LayoutRect LocalFrameViewBase::viewportConstrainedVisibleContentRect() const
{
    ASSERT(!host().settings().visualViewportEnabled());

#if PLATFORM(IOS_FAMILY)
    if (useCustomFixedPositionLayoutRect())
        return customFixedPositionLayoutRect();
#endif
    LayoutRect viewportRect = visibleContentRect();

    viewportRect.setLocation(scrollPositionForFixedPosition());
    return viewportRect;
}

LayoutRect LocalFrameViewBase::rectForFixedPositionLayout() const
{
    if (host().settings().visualViewportEnabled())
        return layoutViewportRect();

    return viewportConstrainedVisibleContentRect();
}

float LocalFrameViewBase::frameScaleFactor() const
{
    return host().frameScaleFactor();
}

LayoutPoint LocalFrameViewBase::scrollPositionForFixedPosition() const
{
    if (host().settings().visualViewportEnabled())
        return layoutViewportRect().location();

    return scrollPositionForFixedPosition(visibleContentRect(), totalContentsSize(), scrollPosition(), scrollOrigin(), frameScaleFactor(), fixedElementsLayoutRelativeToFrame(), scrollBehaviorForFixedElements(), headerHeight(), footerHeight());
}

LayoutPoint LocalFrameViewBase::scrollPositionForFixedPosition(const LayoutRect& visibleContentRect, const LayoutSize& totalContentsSize, const LayoutPoint& scrollPosition, const LayoutPoint& scrollOrigin, float frameScaleFactor, bool fixedElementsLayoutRelativeToFrame, ScrollBehaviorForFixedElements behaviorForFixed, int headerHeight, int footerHeight)
{
    LayoutPoint position;
    if (behaviorForFixed == ScrollBehaviorForFixedElements::StickToDocumentBounds)
        position = ScrollableArea::constrainScrollPositionForOverhang(visibleContentRect, totalContentsSize, scrollPosition, scrollOrigin, headerHeight, footerHeight);
    else {
        position = scrollPosition;
        position.setY(position.y() - headerHeight);
    }

    LayoutSize maxSize = totalContentsSize - visibleContentRect.size();

    float dragFactorX = (fixedElementsLayoutRelativeToFrame || !maxSize.width()) ? 1 : (totalContentsSize.width() - visibleContentRect.width() * frameScaleFactor) / maxSize.width();
    float dragFactorY = (fixedElementsLayoutRelativeToFrame || !maxSize.height()) ? 1 : (totalContentsSize.height() - visibleContentRect.height() * frameScaleFactor) / maxSize.height();

    return LayoutPoint(position.x() * dragFactorX / frameScaleFactor, position.y() * dragFactorY / frameScaleFactor);
}

FloatRect LocalFrameViewBase::insetClipLayerRect(const FloatPoint& scrollPosition, const FloatSize& totalContentsSize, const FloatBoxExtent& obscuredContentInset, const FloatSize& sizeForVisibleContent)
{
    auto computeOffset = [](float scrollAmount, float insetAmount) {
        if (!insetAmount)
            return 0.f;

        // The insetClipLayer should not move for negative scroll values.
        auto clampedScrollPosition = std::max<float>(0, scrollAmount);
        if (clampedScrollPosition >= insetAmount)
            return 0.f;

        return insetAmount - clampedScrollPosition;
    };

    FloatPoint position { computeOffset(scrollPosition.x(), obscuredContentInset.left()), computeOffset(scrollPosition.y(), obscuredContentInset.top()) };

    auto adjustedSize = sizeForVisibleContent;
    if (obscuredContentInset.top())
        adjustedSize.setHeight(std::max(0.f, adjustedSize.height() - position.y()));

    if (obscuredContentInset.bottom()) {
        float visibleContentTop = std::max(0.f, scrollPosition.y());
        float visibleContentBottom = visibleContentTop + sizeForVisibleContent.height();
        // How much of the visible content rect eats into the bottom obscured content inset area.
        float obscuredInsetOverlap = std::max(0.f, visibleContentBottom - (obscuredContentInset.top() + totalContentsSize.height()));

        adjustedSize.setHeight(std::max(0.f, adjustedSize.height() - obscuredInsetOverlap));
    }

    if (obscuredContentInset.left())
        adjustedSize.setWidth(std::max(0.f, adjustedSize.width() - position.x()));

    if (obscuredContentInset.right()) {
        float visibleContentLeft = std::max(0.f, scrollPosition.x());
        float visibleContentRight = visibleContentLeft + sizeForVisibleContent.width();
        // How much of the visible content rect eats into the right obscured content inset area.
        float obscureInsetOverlap = std::max(0.f, visibleContentRight - (obscuredContentInset.left() + totalContentsSize.width()));

        adjustedSize.setWidth(std::max(0.f, adjustedSize.width() - obscureInsetOverlap));
    }

    return { position, adjustedSize };
}

float LocalFrameViewBase::yPositionForHeaderLayer(const FloatPoint& scrollPosition, float topInset)
{
    if (!topInset)
        return 0;

    float scrollY = std::max<float>(0, scrollPosition.y());

    if (scrollY >= topInset)
        return topInset;

    return scrollY;
}

float LocalFrameViewBase::yPositionForFooterLayer(const FloatPoint& scrollPosition, float topInset, float totalContentsHeight, float footerHeight)
{
    return yPositionForHeaderLayer(scrollPosition, topInset) + totalContentsHeight - footerHeight;
}

FloatPoint LocalFrameViewBase::positionForRootContentLayer(const FloatPoint& scrollPosition, const FloatPoint& scrollOrigin, const FloatBoxExtent& obscuredContentInsets, float headerHeight)
{
    return {
        (scrollPosition.x() >= obscuredContentInsets.left() ? obscuredContentInsets.left() : std::max<float>(0, scrollPosition.x())) - scrollOrigin.x(),
        yPositionForHeaderLayer(scrollPosition, obscuredContentInsets.top()) + headerHeight - scrollOrigin.y()
    };
}

FloatPoint LocalFrameViewBase::positionForRootContentLayer() const
{
    return positionForRootContentLayer(scrollPosition(), scrollOrigin(), obscuredContentInsets(), headerHeight());
}

ScrollPosition LocalFrameViewBase::unscaledMinimumScrollPosition() const
{
    if (CheckedPtr renderView = this->renderView()) {
        IntRect unscaledDocumentRect = renderView->unscaledDocumentRect();
        ScrollPosition minimumPosition = unscaledDocumentRect.location();

        if (host().isMainFrame() && m_scrollPinningBehavior == ScrollPinningBehavior::PinToBottom)
            minimumPosition.setY(unscaledMaximumScrollPosition().y());

        return minimumPosition;
    }

    return minimumScrollPosition();
}

ScrollPosition LocalFrameViewBase::unscaledMaximumScrollPosition() const
{
    if (CheckedPtr renderView = this->renderView()) {
        IntRect unscaledDocumentRect = renderView->unscaledDocumentRect();
        unscaledDocumentRect.expand(0, headerHeight() + footerHeight());
        ScrollPosition maximumPosition = ScrollPosition(unscaledDocumentRect.maxXMaxYCorner() - visibleSize()).expandedTo({ 0, 0 });
        if (host().isMainFrame() && m_scrollPinningBehavior == ScrollPinningBehavior::PinToTop)
            maximumPosition.setY(unscaledMinimumScrollPosition().y());

        return maximumPosition;
    }

    return maximumScrollPosition();
}

bool LocalFrameViewBase::fixedElementsLayoutRelativeToFrame() const
{
    return host().settings().fixedElementsLayoutRelativeToFrame();
}

void LocalFrameViewBase::setViewportConstrainedObjectsNeedLayout()
{
    if (!hasViewportConstrainedObjects())
        return;

    for (CheckedRef renderer : *m_viewportConstrainedObjects) {
        renderer->setNeedsLayout();
        if (renderer->hasLayer()) {
            auto* layer = downcast<RenderBoxModelObject>(renderer).layer();
            layer->setNeedsCompositingGeometryUpdate();
        }
    }
}

bool LocalFrameViewBase::needsLayout() const
{
    return layoutContext().needsLayout();
}

void LocalFrameViewBase::setNeedsLayoutAfterViewConfigurationChange()
{
    layoutContext().setNeedsLayoutAfterViewConfigurationChange();
}

void LocalFrameViewBase::scheduleSelectionUpdate()
{
    if (needsLayout())
        return;
    // FIXME: We should not need to go through the layout process since selection update does not change dimension/geometry.
    // However we can't tell at this point if the tree is stable yet, so let's just schedule a root only layout for now.
    setNeedsLayoutAfterViewConfigurationChange();
}

void LocalFrameViewBase::flushAnyPendingPostLayoutTasks()
{
    layoutContext().flushPostLayoutTasks();
}

float LocalFrameViewBase::documentToAbsoluteScaleFactor(std::optional<float> usedZoom) const
{
    // If usedZoom is passed, it already factors in pageZoomFactor().
#if CPU(X86_64)
    // FIXME(rdar://165780260): Remove when this optimizer issue is resolved.
    // Clang's Intel optimizer requires us to help it figure out `value_or` to
    // avoid a performance regression.
    if (usedZoom.has_value()) [[unlikely]]
        return usedZoom.value() * host().frameScaleFactor();
    return host().pageZoomFactor() * host().frameScaleFactor();
#else
    return usedZoom.value_or(host().pageZoomFactor()) * host().frameScaleFactor();
#endif
}

float LocalFrameViewBase::absoluteToDocumentScaleFactor(std::optional<float> usedZoom) const
{
    // If usedZoom is passed, it already factors in pageZoomFactor().
    return 1 / documentToAbsoluteScaleFactor(usedZoom);
}

FloatRect LocalFrameViewBase::absoluteToDocumentRect(FloatRect rect, std::optional<float> usedZoom) const
{
    rect.scale(absoluteToDocumentScaleFactor(usedZoom));
    return rect;
}

FloatPoint LocalFrameViewBase::absoluteToDocumentPoint(FloatPoint p, std::optional<float> usedZoom) const
{
    return p.scaled(absoluteToDocumentScaleFactor(usedZoom));
}

DoublePoint LocalFrameViewBase::absoluteToDocumentPoint(DoublePoint p, std::optional<float> usedZoom) const
{
    return p.scaled(absoluteToDocumentScaleFactor(usedZoom));
}

FloatRect LocalFrameViewBase::absoluteToClientRect(FloatRect rect, std::optional<float> usedZoom) const
{
    return documentToClientRect(absoluteToDocumentRect(rect, usedZoom));
}

FloatSize LocalFrameViewBase::documentToClientOffset() const
{
    FloatSize clientOrigin;
    RefPtr document = this->document();
    if (document && document->quirks().shouldUseLayoutViewportForClientRects())
        clientOrigin = -toFloatSize(layoutViewportRect().location());
    else
        clientOrigin = -toFloatSize(visibleContentRect().location());

    // Layout and visual viewports are affected by page zoom, so we need to factor that out.
    return clientOrigin.scaled(1 / (host().pageZoomFactor() * host().frameScaleFactor()));
}

FloatRect LocalFrameViewBase::documentToClientRect(FloatRect rect) const
{
    rect.move(documentToClientOffset());
    return rect;
}

FloatPoint LocalFrameViewBase::documentToClientPoint(FloatPoint p) const
{
    p.move(documentToClientOffset());
    return p;
}

DoublePoint LocalFrameViewBase::documentToClientPoint(DoublePoint p) const
{
    p.move(documentToClientOffset());
    return p;
}

FloatRect LocalFrameViewBase::clientToDocumentRect(FloatRect rect) const
{
    rect.move(-documentToClientOffset());
    return rect;
}

FloatPoint LocalFrameViewBase::clientToDocumentPoint(FloatPoint point) const
{
    point.move(-documentToClientOffset());
    return point;
}

FloatRect LocalFrameViewBase::clientToLayoutViewportRect(FloatRect rect) const
{
    ASSERT(host().settings().visualViewportEnabled());
    rect.scale(host().pageZoomFactor());
    return rect;
}

FloatPoint LocalFrameViewBase::clientToLayoutViewportPoint(FloatPoint p) const
{
    ASSERT(host().settings().visualViewportEnabled());
    return p.scaled(host().pageZoomFactor());
}

ScrollBehaviorForFixedElements LocalFrameViewBase::scrollBehaviorForFixedElements() const
{
    return host().settings().backgroundShouldExtendBeyondPage() ? ScrollBehaviorForFixedElements::StickToViewportBounds : ScrollBehaviorForFixedElements::StickToDocumentBounds;
}

RenderView* LocalFrameViewBase::renderView() const
{
    return document() ? document()->renderView() : nullptr;
}

int LocalFrameViewBase::mapFromLayoutToCSSUnits(LayoutUnit value) const
{
    return value / (host().pageZoomFactor() * host().frameScaleFactor());
}

LayoutUnit LocalFrameViewBase::mapFromCSSToLayoutUnits(int value) const
{
    return LayoutUnit(value * host().pageZoomFactor() * host().frameScaleFactor());
}
void LocalFrameViewBase::setMediaType(const AtomString& mediaType)
{
    m_mediaType = mediaType;
}

AtomString LocalFrameViewBase::mediaType() const
{
    // See if we have an override type.
    auto overrideType = host().overrideMediaType();
    if (!overrideType.isNull())
        return overrideType;
    return m_mediaType;
}

void LocalFrameViewBase::adjustMediaTypeForPrinting(bool printing)
{
    if (printing) {
        if (m_mediaTypeWhenNotPrinting.isNull())
            m_mediaTypeWhenNotPrinting = mediaType();
        setMediaType(printAtom());
    } else {
        if (!m_mediaTypeWhenNotPrinting.isNull())
            setMediaType(m_mediaTypeWhenNotPrinting);
        m_mediaTypeWhenNotPrinting = nullAtom();
    }
}

const Pagination& LocalFrameViewBase::pagination() const
{
    if (m_pagination != Pagination())
        return m_pagination;

    if (host().isMainFrame()) {
        if (host().pageSettings())
            return host().pagePagination();
    }

    return m_pagination;
}

void LocalFrameViewBase::setPagination(const Pagination& pagination)
{
    if (m_pagination == pagination)
        return;

    m_pagination = pagination;

    this->document()->styleScope().didChangeStyleSheetEnvironment();
}

void LocalFrameViewBase::clearSizeOverrideForCSSDefaultViewportUnits()
{
    if (!m_defaultViewportSizeOverride)
        return;

    m_defaultViewportSizeOverride = std::nullopt;
    if (RefPtr document = this->document())
        document->styleScope().didChangeStyleSheetEnvironment();
}

void LocalFrameViewBase::setSizeForCSSDefaultViewportUnits(FloatSize size)
{
    setOverrideSizeForCSSDefaultViewportUnits({ size.width(), size.height() });
}

void LocalFrameViewBase::overrideWidthForCSSDefaultViewportUnits(float width)
{
    setOverrideSizeForCSSDefaultViewportUnits({ width, m_defaultViewportSizeOverride ? m_defaultViewportSizeOverride->height : std::nullopt });
}

void LocalFrameViewBase::resetOverriddenWidthForCSSDefaultViewportUnits()
{
    setOverrideSizeForCSSDefaultViewportUnits({ { }, m_defaultViewportSizeOverride ? m_defaultViewportSizeOverride->height : std::nullopt });
}

void LocalFrameViewBase::setOverrideSizeForCSSDefaultViewportUnits(OverrideViewportSize size)
{
    if (m_defaultViewportSizeOverride == size)
        return;

    m_defaultViewportSizeOverride = size;

    if (RefPtr document = this->document())
        document->styleScope().didChangeStyleSheetEnvironment();
}

FloatSize LocalFrameViewBase::sizeForCSSDefaultViewportUnits() const
{
    if (m_shouldUseDynamicViewportUnitsAsDefault)
        return sizeForCSSDynamicViewportUnits();

    return calculateSizeForCSSViewportUnitsOverride(m_defaultViewportSizeOverride);
}

void LocalFrameViewBase::clearSizeOverrideForCSSSmallViewportUnits()
{
    if (!m_smallViewportSizeOverride)
        return;

    m_smallViewportSizeOverride = std::nullopt;
    if (RefPtr document = this->document())
        document->updateViewportUnitsOnResize();
}

void LocalFrameViewBase::setSizeForCSSSmallViewportUnits(FloatSize size)
{
    setOverrideSizeForCSSSmallViewportUnits({ size.width(), size.height() });
}

void LocalFrameViewBase::overrideWidthForCSSSmallViewportUnits(float width)
{
    setOverrideSizeForCSSSmallViewportUnits({ width, m_smallViewportSizeOverride ? m_smallViewportSizeOverride->height : std::nullopt });
}

void LocalFrameViewBase::resetOverriddenWidthForCSSSmallViewportUnits()
{
    setOverrideSizeForCSSSmallViewportUnits({ { }, m_smallViewportSizeOverride ? m_smallViewportSizeOverride->height : std::nullopt });
}

void LocalFrameViewBase::setOverrideSizeForCSSSmallViewportUnits(OverrideViewportSize size)
{
    if (m_smallViewportSizeOverride && *m_smallViewportSizeOverride == size)
        return;

    m_smallViewportSizeOverride = size;

    if (RefPtr document = this->document())
        document->updateViewportUnitsOnResize();
}

FloatSize LocalFrameViewBase::sizeForCSSSmallViewportUnits() const
{
    return calculateSizeForCSSViewportUnitsOverride(m_smallViewportSizeOverride);
}

void LocalFrameViewBase::clearSizeOverrideForCSSLargeViewportUnits()
{
    if (!m_largeViewportSizeOverride)
        return;

    m_largeViewportSizeOverride = std::nullopt;
    if (RefPtr document = this->document())
        document->updateViewportUnitsOnResize();
}

void LocalFrameViewBase::setSizeForCSSLargeViewportUnits(FloatSize size)
{
    setOverrideSizeForCSSLargeViewportUnits({ size.width(), size.height() });
}

void LocalFrameViewBase::overrideWidthForCSSLargeViewportUnits(float width)
{
    setOverrideSizeForCSSLargeViewportUnits({ width, m_largeViewportSizeOverride ? m_largeViewportSizeOverride->height : std::nullopt });
}

void LocalFrameViewBase::resetOverriddenWidthForCSSLargeViewportUnits()
{
    setOverrideSizeForCSSLargeViewportUnits({ { }, m_largeViewportSizeOverride ? m_largeViewportSizeOverride->height : std::nullopt });
}

void LocalFrameViewBase::setOverrideSizeForCSSLargeViewportUnits(OverrideViewportSize size)
{
    if (m_largeViewportSizeOverride && *m_largeViewportSizeOverride == size)
        return;

    m_largeViewportSizeOverride = size;

    if (RefPtr document = this->document())
        document->updateViewportUnitsOnResize();
}

FloatSize LocalFrameViewBase::sizeForCSSLargeViewportUnits() const
{
    return calculateSizeForCSSViewportUnitsOverride(m_largeViewportSizeOverride);
}

FloatSize LocalFrameViewBase::calculateSizeForCSSViewportUnitsOverride(std::optional<OverrideViewportSize> override) const
{
    OverrideViewportSize viewportSize;

    if (override) {
        viewportSize = *override;

        // auto-size overrides the width only, so we can't always bail out early here.
        if (viewportSize.width && viewportSize.height)
            return { *viewportSize.width, *viewportSize.height };
    }

    if (useFixedLayout()) {
        auto fixedLayoutSize = this->fixedLayoutSize();
        viewportSize.width = viewportSize.width.value_or(fixedLayoutSize.width());
        viewportSize.height = viewportSize.height.value_or(fixedLayoutSize.height());
        return { *viewportSize.width, *viewportSize.height };
    }

    // FIXME: the value returned should take into account the value of the overflow
    // property on the root element.
    auto visibleContentSizeIncludingScrollbars = visibleContentRectIncludingScrollbars().size();
    viewportSize.width = viewportSize.width.value_or(visibleContentSizeIncludingScrollbars.width());
    viewportSize.height = viewportSize.height.value_or(visibleContentSizeIncludingScrollbars.height());
    return { *viewportSize.width, *viewportSize.height };
}

FloatSize LocalFrameViewBase::sizeForCSSDynamicViewportUnits() const
{
    if (m_layoutViewportOverrideRect)
        return m_layoutViewportOverrideRect->size();

    if (useFixedLayout())
        return fixedLayoutSize();

    if (host().settings().visualViewportEnabled())
        return unobscuredContentRectIncludingScrollbars().size();

    return viewportConstrainedVisibleContentRect().size();
}

MonotonicTime LocalFrameViewBase::sCurrentPaintTimeStamp { };
template<typename CharacterType>
static size_t nonWhitespaceLength(std::span<const CharacterType> characters)
{
    size_t result = characters.size();
    for (auto character : characters) {
        if (isASCIIWhitespace(character))
            --result;
    }
    return result;
}

void LocalFrameViewBase::setNeedsOneShotDrawingSynchronization()
{
    host().setNeedsOneShotDrawingSynchronization();
}

void LocalFrameViewBase::setCannotBlitToWindow()
{
    m_cannotBlitToWindow = true;
    host().updateCanBlitOnScrollRecursively();
}

void LocalFrameViewBase::addSlowRepaintObject(RenderElement& renderer)
{
    bool hadSlowRepaintObjects = hasSlowRepaintObjects();

    if (!m_slowRepaintObjects)
        m_slowRepaintObjects = makeUnique<SingleThreadWeakKeyHashSet<RenderElement>>();

    auto addResult = m_slowRepaintObjects->add(renderer);
    if (addResult.isNewEntry) {
        if (CheckedPtr layer = renderer.enclosingLayer())
            layer->setNeedsScrollingTreeUpdate();
    }

    if (hadSlowRepaintObjects)
        return;

    host().updateCanBlitOnScrollRecursively();
}

void LocalFrameViewBase::removeSlowRepaintObject(RenderElement& renderer)
{
    if (!m_slowRepaintObjects)
        return;

    bool removed = m_slowRepaintObjects->remove(renderer);
    if (removed) {
        if (CheckedPtr layer = renderer.enclosingLayer())
            layer->setNeedsScrollingTreeUpdate();
    }

    if (!m_slowRepaintObjects->isEmptyIgnoringNullReferences())
        return;

    m_slowRepaintObjects = nullptr;
    host().updateCanBlitOnScrollRecursively();
}

bool LocalFrameViewBase::hasSlowRepaintObject(const RenderElement& renderer) const
{
    return m_slowRepaintObjects && m_slowRepaintObjects->contains(renderer);
}

bool LocalFrameViewBase::hasSlowRepaintObjects() const
{
    return m_slowRepaintObjects && !m_slowRepaintObjects->isEmptyIgnoringNullReferences();
}

void LocalFrameViewBase::addViewportConstrainedObject(RenderLayerModelObject& object)
{
    if (!m_viewportConstrainedObjects)
        m_viewportConstrainedObjects = makeUnique<SingleThreadWeakHashSet<RenderLayerModelObject>>();

    if (!m_viewportConstrainedObjects->contains(object)) {
        m_viewportConstrainedObjects->add(object);
        if (platformWidget())
            host().updateCanBlitOnScrollRecursively();

        if (auto* scrollingCoordinator = host().scrollingNodeRegistry())
            scrollingCoordinator->frameViewFixedObjectsDidChange(*this);

        host().didAddOrRemoveViewportConstrainedObjects();

        clearCachedHasAnchorPositionedViewportConstrainedObjects();
    }
}

void LocalFrameViewBase::removeViewportConstrainedObject(RenderLayerModelObject& object)
{
    if (m_viewportConstrainedObjects && m_viewportConstrainedObjects->remove(object)) {
        if (auto* scrollingCoordinator = host().scrollingNodeRegistry())
            scrollingCoordinator->frameViewFixedObjectsDidChange(*this);

        // FIXME: In addFixedObject() we only call this if there's a platform widget,
        // why isn't the same check being made here?
        host().updateCanBlitOnScrollRecursively();

        host().didAddOrRemoveViewportConstrainedObjects();

        clearCachedHasAnchorPositionedViewportConstrainedObjects();
    }
}

bool LocalFrameViewBase::hasAnchorPositionedViewportConstrainedObjects() const
{
    auto compute = [&] {
        if (!m_viewportConstrainedObjects)
            return false;
        for (CheckedRef renderer : *m_viewportConstrainedObjects) {
            if (Style::AnchorPositionEvaluator::isAnchorPositioned(renderer->style()))
                return true;
        }
        return false;
    };

    if (!m_hasAnchorPositionedViewportConstrainedObjects)
        m_hasAnchorPositionedViewportConstrainedObjects = compute();

    return *m_hasAnchorPositionedViewportConstrainedObjects;
}

void LocalFrameViewBase::clearCachedHasAnchorPositionedViewportConstrainedObjects()
{
    m_hasAnchorPositionedViewportConstrainedObjects = { };
}

void LocalFrameViewBase::setIsOverlapped(bool isOverlapped)
{
    if (isOverlapped == m_isOverlapped)
        return;

    m_isOverlapped = isOverlapped;
    host().updateCanBlitOnScrollRecursively();
}

void LocalFrameViewBase::setContentIsOpaque(bool contentIsOpaque)
{
    if (contentIsOpaque == m_contentIsOpaque)
        return;

    m_contentIsOpaque = contentIsOpaque;
    host().updateCanBlitOnScrollRecursively();
}

void LocalFrameViewBase::addTrackedRepaintRect(const FloatRect& r)
{
    if (!m_isTrackingRepaints || r.isEmpty())
        return;

    FloatRect repaintRect = r;
    repaintRect.moveBy(-scrollPosition());
    m_trackedRepaintRects.append(repaintRect);
}

void LocalFrameViewBase::repaintContentRectangle(const IntRect& r)
{
    ASSERT(!host().ownerElement());

    if (!host().shouldUpdate())
        return;

    ScrollView::repaintContentRectangle(r);
}

void LocalFrameViewBase::willPaintContents(GraphicsContext& context, const IntRect&, PaintingState& paintingState, RegionContext* regionContext)
{
    RefPtr document = this->document();

    paintingState.isTopLevelPainter = !sCurrentPaintTimeStamp;

    if (paintingState.isTopLevelPainter)
        sCurrentPaintTimeStamp = MonotonicTime::now();

    paintingState.paintBehavior = m_paintBehavior;

    if (RefPtr parentView = (parent() ? host().parentFrameView() : nullptr)) {
        static constexpr OptionSet flagsToCopy {
            PaintBehavior::FlattenCompositingLayers,
            PaintBehavior::Snapshotting,
            PaintBehavior::DefaultAsynchronousImageDecode,
            PaintBehavior::ForceSynchronousImageDecode,
            PaintBehavior::ExcludeReplacedContentExceptForIFrames,
            PaintBehavior::ExcludeText,
            PaintBehavior::FixedAndStickyLayersOnly,
        };
        m_paintBehavior.add(parentView->paintBehavior() & flagsToCopy);
    }

    if (document->printing()) {
        m_paintBehavior.add(PaintBehavior::FlattenCompositingLayers);
        m_paintBehavior.add(PaintBehavior::Snapshotting);
    }

    if (is<AccessibilityRegionContext>(regionContext))
        m_paintBehavior.add(PaintBehavior::FlattenCompositingLayers);

    paintingState.isFlatteningPaintOfRootFrame = (m_paintBehavior & PaintBehavior::FlattenCompositingLayers) && !host().ownerElement() && !context.detectingContentfulPaint();
    host().willPaintContents(paintingState.isFlatteningPaintOfRootFrame);

    ASSERT(!m_isPainting);
    m_isPainting = true;
}

void LocalFrameViewBase::didPaintContents(GraphicsContext& context, const IntRect& dirtyRect, PaintingState& paintingState)
{
    m_isPainting = false;

    host().didPaintContents(paintingState.isFlatteningPaintOfRootFrame, true);

    m_paintBehavior = paintingState.paintBehavior;
    m_lastPaintTime = MonotonicTime::now();

    if (paintingState.isTopLevelPainter)
        sCurrentPaintTimeStamp = MonotonicTime();

    if (!context.paintingDisabled()) {
        // FIXME: should probably not fire milestones for snapshot painting. https://bugs.webkit.org/show_bug.cgi?id=117623
        host().didPaintContents(false, false);
    }
}

void LocalFrameViewBase::paintContents(GraphicsContext& context, const IntRect& dirtyRect, SecurityOriginPaintPolicy securityOriginPaintPolicy, RegionContext* regionContext)
{
    paintContents(context, dirtyRect, nullptr, securityOriginPaintPolicy, regionContext);
}

void LocalFrameViewBase::paintContents(GraphicsContext& context, const IntRect& dirtyRect, Node* subtreePaintRoot, SecurityOriginPaintPolicy securityOriginPaintPolicy, RegionContext* regionContext)
{
#ifndef NDEBUG
    bool fillWithWarningColor = [&] {
        if (this->document()->printing())
            return false; // Printing, don't fill with warning color (can't remember why).

        if (host().ownerElement())
            return false; // Subframe, don't fill with warning color.

        if (isTransparent())
            return false; // Transparent, don't fill with warning color.

        if (m_paintBehavior.containsAny({ PaintBehavior::SelectionOnly, PaintBehavior::FixedAndStickyLayersOnly }))
            return false; // Don't fill with warning color for selection and fixed-position snapshots.

        if (subtreePaintRoot)
            return false; // Element images are transparent, don't fill with warning color.

        return true;
    }();

    if (fillWithWarningColor) {
        IntRect debugRect = frameRect();
        debugRect.intersect(dirtyRect);
        context.fillRect(debugRect, SRGBA<uint8_t> { 255, 64, 255 });
    }
#endif

    CheckedPtr renderView = this->renderView();
    if (!renderView) {
        LOG_ERROR("called LocalFrameViewBase::paint with nil renderer");
        return;
    }

    if (!layoutContext().inPaintableState())
        return;

    ASSERT(!needsLayout());
    if (needsLayout()) {
        RELEASE_LOG_FORWARDABLE(Layout, LocalFrameViewNotPaintingLayoutNeeded, host().pageID() ? host().pageID()->toUInt64() : 0, host().frameID() ? host().frameID()->toUInt64() : 0, host().isMainFrame());
        return;
    }

    PaintingState paintingState;
    willPaintContents(context, dirtyRect, paintingState, regionContext);

    // subtreePaintRoot is used to draw only one element (and its descendants).
    RenderObject* renderer = subtreePaintRoot ? subtreePaintRoot->renderer() : nullptr;
    CheckedPtr rootLayer = renderView->layer();

    RenderObject::SetLayoutNeededForbiddenScope forbidSetNeedsLayout(rootLayer->renderer());

    rootLayer->paint(context, dirtyRect, LayoutSize(), m_paintBehavior, renderer, { }, securityOriginPaintPolicy == SecurityOriginPaintPolicy::AnyOrigin ? RenderLayer::SecurityOriginPaintPolicy::AnyOrigin : RenderLayer::SecurityOriginPaintPolicy::AccessibleOriginOnly, regionContext);
    if (auto* scrollableRootLayer = rootLayer->scrollableArea()) {
        if (scrollableRootLayer->containsDirtyOverlayScrollbars() && !regionContext)
            scrollableRootLayer->paintOverlayScrollbars(context, dirtyRect, m_paintBehavior, renderer);
    }

    didPaintContents(context, dirtyRect, paintingState);
}

void LocalFrameViewBase::setPaintBehavior(OptionSet<PaintBehavior> behavior)
{
    m_paintBehavior = behavior;
}

OptionSet<PaintBehavior> LocalFrameViewBase::paintBehavior() const
{
    return m_paintBehavior;
}

bool LocalFrameViewBase::isPainting() const
{
    return m_isPainting;
}

void LocalFrameViewBase::incrementVisuallyNonEmptyCharacterCountSlowCase(const String& inlineText)
{
    if (inlineText.is8Bit())
        m_visuallyNonEmptyCharacterCount += nonWhitespaceLength(inlineText.span8());
    else
        m_visuallyNonEmptyCharacterCount += nonWhitespaceLength(inlineText.span16());
    ++m_textRendererCountForVisuallyNonEmptyCharacters;
}

void LocalFrameViewBase::setTracksRepaints(bool trackRepaints)
{
    if (trackRepaints == m_isTrackingRepaints)
        return;

    // Force layout to flush out any pending repaints.
    if (trackRepaints) {
        if (RefPtr document = this->document())
            document->updateLayout(LayoutOptions::UpdateCompositingLayers);
    }

    host().forEachFrameView([trackRepaints] (LocalFrameViewBase& view) {
        if (CheckedPtr renderView = view.renderView())
            renderView->compositor().setTracksRepaints(trackRepaints);
    });

    resetTrackedRepaints();
    m_isTrackingRepaints = trackRepaints;
}

void LocalFrameViewBase::resetTrackedRepaints()
{
    m_trackedRepaintRects.clear();
    if (CheckedPtr renderView = this->renderView())
        renderView->compositor().resetTrackedRepaintRects();
}

String LocalFrameViewBase::trackedRepaintRectsAsText() const
{
    Ref protectedView { *this };
    RefPtr protectedHost = document() ? document()->host() : nullptr;

    if (RefPtr document = this->document())
        document->updateLayout();

    TextStream ts;
    if (!m_trackedRepaintRects.isEmpty()) {
        ts << "(repaint rects\n"_s;
        for (auto& rect : m_trackedRepaintRects)
            ts << "  (rect "_s << LayoutUnit(rect.x()) << ' ' << LayoutUnit(rect.y()) << ' ' << LayoutUnit(rect.width()) << ' ' << LayoutUnit(rect.height()) << ")\n"_s;
        ts << ")\n"_s;
    }
    return ts.release();
}

void LocalFrameViewBase::incrementVisuallyNonEmptyPixelCount(const IntSize& size)
{
    if (m_visuallyNonEmptyPixelCount > visualPixelThreshold)
        return;

    auto area = size.area<RecordOverflow>() + m_visuallyNonEmptyPixelCount;
    if (area.hasOverflowed()) [[unlikely]]
        m_visuallyNonEmptyPixelCount = std::numeric_limits<decltype(m_visuallyNonEmptyPixelCount)>::max();
    else
        m_visuallyNonEmptyPixelCount = area;
}

void LocalFrameViewBase::incrementVisuallyNonEmptyCharacterCount(const String& inlineText)
{
    if (m_visuallyNonEmptyCharacterCount > visualCharacterThreshold && m_hasReachedSignificantRenderedTextThreshold)
        return;

    incrementVisuallyNonEmptyCharacterCountSlowCase(inlineText);
}

void LocalFrameViewBase::recalculateScrollbarOverlayStyle()
{
    auto style = [this] {
        if (auto clientStyle = host().preferredScrollbarOverlayStyle())
            return *clientStyle;
        auto background = documentBackgroundColor();
        if (background.isVisible()) {
            if (background.lightness() <= .5f)
                return ScrollbarOverlayStyle::Light;
        } else {
            if (useDarkAppearance())
                return ScrollbarOverlayStyle::Light;
        }
        return ScrollbarOverlayStyle::Default;
    }();
    if (scrollbarOverlayStyle() != style) {
        setScrollbarOverlayStyle(style);
        setNeedsCompositingGeometryUpdate();
        // The scroll corner must be repainted to match the new scrollbar appearance.
        invalidateScrollCorner(scrollCornerRect());
    }
}

#if ENABLE(DARK_MODE_CSS)
RenderElement* LocalFrameViewBase::rendererForColorScheme() const
{
    auto* document = this->document();
    auto* documentElement = document ? document->documentElement() : nullptr;
    auto* documentElementRenderer = documentElement ? documentElement->renderer() : nullptr;
    if (documentElementRenderer && documentElementRenderer->style().hasExplicitlySetColorScheme())
        return documentElementRenderer;
    return { };
}
#endif

bool LocalFrameViewBase::useDarkAppearance() const
{
#if ENABLE(DARK_MODE_CSS)
    if (auto* renderer = rendererForColorScheme())
        return renderer->useDarkAppearance();
#endif
    if (RefPtr document = this->document())
        return document->useDarkAppearance(static_cast<const Style::ComputedStyle*>(nullptr));
    return false;
}

OptionSet<StyleColorOptions> LocalFrameViewBase::styleColorOptions() const
{
#if ENABLE(DARK_MODE_CSS)
    if (auto* renderer = rendererForColorScheme())
        return renderer->styleColorOptions();
#endif
    if (RefPtr document = this->document())
        return document->styleColorOptions(static_cast<const Style::ComputedStyle*>(nullptr));
    return { };
}

void LocalFrameViewBase::setNeedsCompositingConfigurationUpdate()
{
    CheckedPtr renderView = this->renderView();
    if (renderView && renderView->usesCompositing()) {
        if (auto* rootLayer = renderView->layer())
            rootLayer->setNeedsCompositingConfigurationUpdate();
        renderView->compositor().scheduleCompositingLayerUpdate();
    }
}

void LocalFrameViewBase::setNeedsCompositingGeometryUpdate()
{
    CheckedPtr renderView = this->renderView();
    if (renderView->usesCompositing()) {
        if (auto* rootLayer = renderView->layer())
            rootLayer->setNeedsCompositingGeometryUpdate();
        renderView->compositor().scheduleCompositingLayerUpdate();
    }
}

void LocalFrameViewBase::setDescendantsNeedUpdateBackingAndHierarchyTraversal()
{
    CheckedPtr renderView = this->renderView();
    if (renderView->usesCompositing()) {
        if (auto* rootLayer = renderView->layer())
            rootLayer->setDescendantsNeedUpdateBackingAndHierarchyTraversal();
        renderView->compositor().scheduleCompositingLayerUpdate();
    }
}

bool LocalFrameViewBase::isTransparent() const
{
    return m_isTransparent;
}

void LocalFrameViewBase::setTransparent(bool isTransparent)
{
    if (m_isTransparent == isTransparent)
        return;

    m_isTransparent = isTransparent;

    // setTransparent can be called in the window between LocalFrameView initialization
    // and switching in the new Document; this means that the RenderView that we
    // retrieve is actually attached to the previous Document, which is going away,
    // and must not update compositing layers.
    if (!isViewForDocumentInFrame())
        return;

    setNeedsLayoutAfterViewConfigurationChange();
    setNeedsCompositingConfigurationUpdate();
}

bool LocalFrameViewBase::hasOpaqueBackground() const
{
    return !m_isTransparent && m_baseBackgroundColor.isOpaque();
}

Color LocalFrameViewBase::baseBackgroundColor() const
{
    return m_baseBackgroundColor;
}

void LocalFrameViewBase::invalidateForBaseBackgroundChange()
{
    recalculateScrollbarOverlayStyle();
    setNeedsLayoutAfterViewConfigurationChange();
    setNeedsCompositingConfigurationUpdate();
}

void LocalFrameViewBase::setBaseBackgroundColor(const Color& backgroundColor)
{
    Color newBaseBackgroundColor = backgroundColor.isValid() ? backgroundColor : Color::white;
    if (m_baseBackgroundColor == newBaseBackgroundColor)
        return;

#if ENABLE(DARK_MODE_CSS)
    m_styleColorOptions = styleColorOptions();
#endif
    m_baseBackgroundColor = newBaseBackgroundColor;

    if (!isViewForDocumentInFrame())
        return;

    invalidateForBaseBackgroundChange();
}

#if ENABLE(DARK_MODE_CSS)
void LocalFrameViewBase::updateBaseBackgroundColorIfNecessary()
{
    auto styleColorOptions = this->styleColorOptions();
    if (m_styleColorOptions == styleColorOptions)
        return;

    m_styleColorOptions = styleColorOptions;
    std::optional<Color> backgroundColor;
    if (m_isTransparent)
        backgroundColor = Color(Color::transparentBlack);

    host().updateBackgroundRecursively(backgroundColor);
}
#endif

bool LocalFrameViewBase::hasExtendedBackgroundRectForPainting() const
{
    CheckedPtr tiledBacking = host().tiledBacking();
    if (!tiledBacking)
        return false;

    return tiledBacking->hasMargins();
}

void LocalFrameViewBase::updateExtendBackgroundIfNecessary()
{
    const auto mode = host().calculateExtendedBackgroundMode();
    if (mode.isEmpty())
        return;

    host().updateTilesForExtendedBackgroundMode(mode);
}

IntRect LocalFrameViewBase::extendedBackgroundRectForPainting() const
{
    CheckedPtr tiledBacking = host().tiledBacking();
    if (!tiledBacking)
        return IntRect();

    CheckedPtr renderView = this->renderView();
    if (!renderView)
        return IntRect();

    LayoutRect extendedRect = renderView->unextendedBackgroundRect();
    if (!tiledBacking->hasMargins())
        return snappedIntRect(extendedRect);

    extendedRect.moveBy(LayoutPoint(-tiledBacking->leftMarginWidth(), -tiledBacking->topMarginHeight()));
    extendedRect.expand(LayoutSize(tiledBacking->leftMarginWidth() + tiledBacking->rightMarginWidth(), tiledBacking->topMarginHeight() + tiledBacking->bottomMarginHeight()));
    return snappedIntRect(extendedRect);
}

Color LocalFrameViewBase::documentBackgroundColor() const
{
    // <https://bugs.webkit.org/show_bug.cgi?id=59540> We blend the background color of
    // the document and the body against the base background color of the frame view.
    // Background images are unfortunately impractical to include.

    // Return invalid Color objects whenever there is insufficient information.
    RefPtr backgroundDocument = [&] {
#if ENABLE(FULLSCREEN_API)
        if (RefPtr page = m_frame->page()) {
            if (auto* fullscreenDocument = page->outermostFullscreenDocument())
                return fullscreenDocument;
        }
#endif
        return this->document();
    }();

    if (!backgroundDocument)
        return Color();

    RefPtr htmlElement = backgroundDocument->documentElement();
    RefPtr bodyElement = backgroundDocument->bodyOrFrameset();

    // Start with invalid colors.
    Color htmlBackgroundColor;
    Color bodyBackgroundColor;
    if (htmlElement && htmlElement->renderer())
        htmlBackgroundColor = htmlElement->renderer()->style().visitedDependentBackgroundColorApplyingColorFilter();
    if (bodyElement && bodyElement->renderer())
        bodyBackgroundColor = bodyElement->renderer()->style().visitedDependentBackgroundColorApplyingColorFilter();

#if ENABLE(FULLSCREEN_API)
    Color fullscreenBackgroundColor = [&] () -> Color {
        RefPtr documentFullscreen = backgroundDocument->fullscreenIfExists();
        if (!documentFullscreen)
            return { };

        RefPtr fullscreenElement = documentFullscreen->fullscreenElement();
        if (!fullscreenElement)
            return { };

        CheckedPtr fullscreenRenderer = fullscreenElement->renderer();
        if (!fullscreenRenderer)
            return { };

        auto fullscreenElementColor = fullscreenRenderer->style().visitedDependentBackgroundColorApplyingColorFilter();

        WeakPtr backdropRenderer = fullscreenRenderer->pseudoElementRenderer(PseudoElementType::Backdrop);
        if (!backdropRenderer)
            return fullscreenElementColor;

        // Do not blend the fullscreenElementColor atop the backdrop color. The backdrop should
        // intentionally be visible underneath (and around) the fullscreen element.
        return backdropRenderer->style().visitedDependentBackgroundColorApplyingColorFilter();
    }();

    // Replace or blend the fullscreen background color with the body background color, if present.
    if (fullscreenBackgroundColor.isValid()) {
        if (!bodyBackgroundColor.isValid())
            bodyBackgroundColor = fullscreenBackgroundColor;
        else
            bodyBackgroundColor = blendSourceOver(bodyBackgroundColor, fullscreenBackgroundColor);
    }
#endif

    if (!bodyBackgroundColor.isValid()) {
        if (!htmlBackgroundColor.isValid())
            return Color();
        return blendSourceOver(baseBackgroundColor(), htmlBackgroundColor);
    }

    if (!htmlBackgroundColor.isValid())
        return blendSourceOver(baseBackgroundColor(), bodyBackgroundColor);

    // We take the aggregate of the base background color
    // the <html> background color, and the <body>
    // background color to find the document color. The
    // addition of the base background color is not
    // technically part of the document background, but it
    // otherwise poses problems when the aggregate is not
    // fully opaque.
    return blendSourceOver(blendSourceOver(baseBackgroundColor(), htmlBackgroundColor), bodyBackgroundColor);
}

bool LocalFrameViewBase::isViewForDocumentInFrame() const
{
    auto* renderView = this->renderView();
    if (!renderView)
        return false;

    return &renderView->frameView() == this;
}

static Vector<Ref<Widget>> collectAndProtectWidgets(const HashSet<SingleThreadWeakRef<Widget>>& set)
{
    return WTF::map(set, [](auto& widget) -> Ref<Widget> {
        return widget.get();
    });
}

void LocalFrameViewBase::applyOverflowToViewport(const RenderElement& renderer, ScrollbarMode& hMode, ScrollbarMode& vMode)
{
    // Handle the overflow:hidden/scroll case for the body/html elements.  WinIE treats
    // overflow:hidden and overflow:scroll on <body> as applying to the document's
    // scrollbars.  The CSS2.1 draft states that HTML UAs should use the <html> or <body> element and XML/XHTML UAs should
    // use the root element.

    // To combat the inability to scroll on a page with overflow:hidden on the root when scaled, disregard hidden when
    // there is a frameScaleFactor that is greater than one on the main frame. Also disregard hidden if there is a
    // header or footer.

    bool overrideHidden = host().isMainFrame() && ((host().frameScaleFactor() > 1) || headerHeight() || footerHeight());

    Overflow overflowX = renderer.style().overflowX();
    Overflow overflowY = renderer.style().overflowY();

    if (CheckedPtr renderSVGRoot = dynamicDowncast<RenderSVGRoot>(renderer)) {
        // FIXME: evaluate if we can allow overflow for these cases too.
        // Overflow is always hidden when stand-alone SVG documents are embedded.
        if (renderSVGRoot->isEmbeddedThroughFrameContainingSVGDocument()) {
            overflowX = Overflow::Hidden;
            overflowY = Overflow::Hidden;
        }
    }

    if (CheckedPtr legacyRenderSVGRoot = dynamicDowncast<LegacyRenderSVGRoot>(renderer)) {
        // FIXME: evaluate if we can allow overflow for these cases too.
        // Overflow is always hidden when stand-alone SVG documents are embedded.
        if (legacyRenderSVGRoot->isEmbeddedThroughFrameContainingSVGDocument()) {
            overflowX = Overflow::Hidden;
            overflowY = Overflow::Hidden;
        }
    }

    switch (overflowX) {
    case Overflow::Hidden:
    case Overflow::Clip:
        if (overrideHidden)
            hMode = ScrollbarMode::Auto;
        else
            hMode = ScrollbarMode::AlwaysOff;
        break;
    case Overflow::Scroll:
        hMode = ScrollbarMode::AlwaysOn;
        break;
    case Overflow::Auto:
        hMode = ScrollbarMode::Auto;
        break;
    default:
        // Don't set it at all.
        ;
    }

    switch (overflowY) {
    case Overflow::Hidden:
    case Overflow::Clip:
        if (overrideHidden)
            vMode = ScrollbarMode::Auto;
        else
            vMode = ScrollbarMode::AlwaysOff;
        break;
    case Overflow::Scroll:
        vMode = ScrollbarMode::AlwaysOn;
        break;
    case Overflow::Auto:
        vMode = ScrollbarMode::Auto;
        break;
    default:
        // Don't set it at all. Values of Overflow::PagedX and Overflow::PagedY are handled by applyPaginationToViewPort().
        ;
    }
}

void LocalFrameViewBase::calculateScrollbarModesForLayout(ScrollbarMode& hMode, ScrollbarMode& vMode, ScrollbarModesCalculationStrategy strategy)
{
    m_viewportRendererType = ViewportRendererType::None;

    if (host().scrollingMode() == ScrollbarMode::AlwaysOff) {
        hMode = ScrollbarMode::AlwaysOff;
        vMode = ScrollbarMode::AlwaysOff;
        return;
    }

    if (m_canHaveScrollbars || strategy == RulesFromWebContentOnly) {
        hMode = ScrollbarMode::Auto;
        vMode = ScrollbarMode::Auto;
    } else {
        hMode = ScrollbarMode::AlwaysOff;
        vMode = ScrollbarMode::AlwaysOff;
    }

    if (layoutContext().subtreeLayoutRoot())
        return;

    RefPtr document = this->document();
    if (!document)
        return;

    RefPtr documentElement = document->documentElement();
    if (!documentElement)
        return;

    RefPtr bodyOrFrameset = document->bodyOrFrameset();
    CheckedPtr rootRenderer = documentElement->renderer();
    if (!bodyOrFrameset || !bodyOrFrameset->renderer()) {
        if (rootRenderer) {
            applyOverflowToViewport(*rootRenderer, hMode, vMode);
            m_viewportRendererType = ViewportRendererType::Document;
        }
        return;
    }

    if (is<HTMLBodyElement>(*bodyOrFrameset) && rootRenderer) {
        // It's sufficient to just check the X overflow,
        // since it's illegal to have visible in only one direction.
        if (rootRenderer->effectiveOverflowX() == Overflow::Visible && is<HTMLHtmlElement>(documentElement)) {
            CheckedPtr bodyRenderer = bodyOrFrameset->renderer();
            if (bodyRenderer) {
                applyOverflowToViewport(*bodyRenderer, hMode, vMode);
                m_viewportRendererType = ViewportRendererType::Body;
            }
        } else {
            applyOverflowToViewport(*rootRenderer, hMode, vMode);
            m_viewportRendererType = ViewportRendererType::Document;
        }
    }
}

void LocalFrameViewBase::invalidateScrollbarsForAllScrollableAreas()
{
    if (!m_scrollableAreas)
        return;

    for (CheckedRef area : *m_scrollableAreas) {
        CheckedPtr<ScrollableArea> scrollableArea(area);
        scrollableArea->invalidateScrollbars();
    }
}

void LocalFrameViewBase::viewportContentsChanged()
{
    if (!host().hasFrameView()) {
        // The frame is being destroyed.
        return;
    }

    host().updateValidationBubbleStateIfNeeded();

    // When the viewport contents changes (scroll, resize, style recalc, layout, ...),
    // check if we should resume animated images.
    host().applyRecursivelyWithVisibleRect([] (LocalFrameViewBase& frameView, const IntRect& visibleRect) {
        frameView.host().resumeVisibleImageAnimations(visibleRect);

        if (auto* renderView = frameView.renderView())
            renderView->updateVisibleViewportRect(visibleRect);
    });
}

ScrollableArea* LocalFrameViewBase::scrollableAreaForNode(ContainerNode& node)
{
    if (node.isDocumentNode())
        return this;

    if (CheckedPtr renderer = node.renderer()) {
        if (auto* renderListBox = dynamicDowncast<RenderListBox>(*renderer))
            return renderListBox;

        if (CheckedPtr layer = renderer->enclosingLayer()) {
            if (CheckedPtr scrollableLayer = layer->enclosingScrollableLayer(IncludeSelfOrNot::IncludeSelf, CrossFrameBoundaries::No))
                return scrollableLayer->scrollableArea();
        }
    }
    return nullptr;
}

void LocalFrameViewBase::didChangeScrollOffset()
{
    host().didChangeScrollOffset();
}

void LocalFrameViewBase::updateLayerPositionsAfterOverflowScroll(RenderLayer& layer)
{
    layoutContext().flushUpdateLayerPositions();
    layer.updateLayerPositionsAfterOverflowScroll();
    scheduleUpdateWidgetPositions();
}

void LocalFrameViewBase::addScrollableAreaForScrollAnchoring(ScrollableArea& scrollableArea)
{
    if (!m_anchoringScrollableAreas)
        m_anchoringScrollableAreas = makeUnique<ScrollableAreaSet>();

    m_anchoringScrollableAreas->add(scrollableArea);
}

void LocalFrameViewBase::removeScrollableAreaForScrollAnchoring(ScrollableArea& scrollableArea)
{
    if (m_anchoringScrollableAreas)
        m_anchoringScrollableAreas->remove(scrollableArea);
}

void LocalFrameViewBase::dequeueScrollableAreaForScrollAnchoringUpdate(ScrollableArea& scrollableArea)
{
    m_scrollableAreasWithScrollAnchoringControllersNeedingUpdate.remove(scrollableArea);
}

void LocalFrameViewBase::queueScrollableAreaForScrollAnchoringUpdate(ScrollableArea& scrollableArea)
{
    m_scrollableAreasWithScrollAnchoringControllersNeedingUpdate.add(scrollableArea);
}

void LocalFrameViewBase::clearScrollAnchorsInScrollableAreas()
{
    clearScrollAnchor();
    if (!m_anchoringScrollableAreas)
        return;

    for (CheckedRef scrollableArea : *m_anchoringScrollableAreas)
        scrollableArea->clearScrollAnchor();
}

void LocalFrameViewBase::updateScrollAnchoringBeforeLayoutForScrollableAreas()
{
    if (CheckedPtr controller = scrollAnchoringController())
        controller->updateBeforeLayout();

    if (!m_anchoringScrollableAreas)
        return;

    for (CheckedRef scrollableArea : *m_anchoringScrollableAreas) {
        if (CheckedPtr controller = scrollableArea->scrollAnchoringController())
            controller->updateBeforeLayout();
    }
}

void LocalFrameViewBase::adjustScrollAnchoringPositionForScrollableAreas()
{
    auto scrollableAreasNeedingUpdate = std::exchange(m_scrollableAreasWithScrollAnchoringControllersNeedingUpdate, { });
    for (auto& scrollableArea : scrollableAreasNeedingUpdate)
        scrollableArea.adjustScrollAnchoringPosition();
}

RenderElement* LocalFrameViewBase::viewportRenderer() const
{
    if (m_viewportRendererType == ViewportRendererType::None)
        return nullptr;

    auto* document = this->document();
    if (!document)
        return nullptr;

    if (m_viewportRendererType == ViewportRendererType::Document) {
        auto* documentElement = document->documentElement();
        if (!documentElement)
            return nullptr;
        return documentElement->renderer();
    }

    if (m_viewportRendererType == ViewportRendererType::Body) {
        auto* body = document->body();
        if (!body)
            return nullptr;
        return body->renderer();
    }

    ASSERT_NOT_REACHED();
    return nullptr;
}

bool LocalFrameViewBase::isScrollable(Scrollability definitionOfScrollable)
{
    // Check for:
    // 1) If there an actual overflow.
    // 2) display:none or visibility:hidden set to self or inherited.
    // 3) overflow{-x,-y}: hidden;
    // 4) scrolling: no;
    if (!didFirstLayout())
        return false;

#if HAVE(RUBBER_BANDING)
    bool requiresActualOverflowToBeConsideredScrollable = !host().isMainFrame() || definitionOfScrollable != Scrollability::ScrollableOrRubberbandable;
#else
    UNUSED_PARAM(definitionOfScrollable);
    bool requiresActualOverflowToBeConsideredScrollable = true;
#endif

    // Covers #1
    if (requiresActualOverflowToBeConsideredScrollable) {
        IntSize totalContentsSize = this->totalContentsSize();
        IntSize visibleContentSize = visibleContentRect(LegacyIOSDocumentVisibleRect).size();
        if (totalContentsSize.height() <= visibleContentSize.height() && totalContentsSize.width() <= visibleContentSize.width())
            return false;
    }

    // Covers #2.
    RefPtr owner = host().ownerElement();
    if (owner && (!owner->renderer() || !owner->renderer()->visibleToHitTesting()))
        return false;

    // Cover #3 and #4.
    ScrollbarMode horizontalMode;
    ScrollbarMode verticalMode;
    calculateScrollbarModesForLayout(horizontalMode, verticalMode, RulesFromWebContentOnly);
    if (horizontalMode == ScrollbarMode::AlwaysOff && verticalMode == ScrollbarMode::AlwaysOff)
        return false;

    return true;
}

void LocalFrameViewBase::addScrollableAreaForAnimatedScroll(ScrollableArea* scrollableArea)
{
    if (!m_scrollableAreasForAnimatedScroll)
        m_scrollableAreasForAnimatedScroll = makeUnique<ScrollableAreaSet>();

    m_scrollableAreasForAnimatedScroll->add(*scrollableArea);
}

void LocalFrameViewBase::removeScrollableAreaForAnimatedScroll(ScrollableArea* scrollableArea)
{
    if (m_scrollableAreasForAnimatedScroll)
        m_scrollableAreasForAnimatedScroll->remove(*scrollableArea);
}

bool LocalFrameViewBase::addScrollableArea(ScrollableArea* scrollableArea)
{
    if (!m_scrollableAreas)
        m_scrollableAreas = makeUnique<ScrollableAreaSet>();

    if (m_scrollableAreas->add(*scrollableArea).isNewEntry) {
        scrollableAreaSetChanged();
        return true;
    }

    return false;
}

bool LocalFrameViewBase::removeScrollableArea(ScrollableArea* scrollableArea)
{
    if (m_scrollableAreas && m_scrollableAreas->remove(*scrollableArea)) {
        scrollableAreaSetChanged();
        return true;
    }
    return false;
}

bool LocalFrameViewBase::containsScrollableArea(ScrollableArea* scrollableArea) const
{
    return m_scrollableAreas && m_scrollableAreas->contains(*scrollableArea);
}

void LocalFrameViewBase::scrollableAreaSetChanged()
{
    if (auto* scrollingCoordinator = host().scrollingNodeRegistry())
        scrollingCoordinator->frameViewEventTrackingRegionsChanged(*this);
}

void LocalFrameViewBase::didAddWidgetToRenderTree(Widget& widget)
{
    ASSERT(!m_widgetsInRenderTree.contains(widget));
    m_widgetsInRenderTree.add(widget);
}

void LocalFrameViewBase::willRemoveWidgetFromRenderTree(Widget& widget)
{
    ASSERT(m_widgetsInRenderTree.contains(widget));
    m_widgetsInRenderTree.remove(widget);
}

void LocalFrameViewBase::updateWidgetPositions()
{
    m_updateWidgetPositionsTimer.stop();
    // updateWidgetPosition() can possibly cause layout to be re-entered (via plug-ins running
    // scripts in response to NPP_SetWindow, for example), so we need to keep the Widgets
    // alive during enumeration.
    for (auto& widget : collectAndProtectWidgets(m_widgetsInRenderTree)) {
        if (RefPtr renderer = RenderWidget::find(widget)) {
            auto ignoreWidgetState = renderer->updateWidgetPosition();
            UNUSED_PARAM(ignoreWidgetState);
        }
    }
}

void LocalFrameViewBase::scheduleUpdateWidgetPositions()
{
    if (!m_updateWidgetPositionsTimer.isActive())
        m_updateWidgetPositionsTimer.startOneShot(0_s);
}

void LocalFrameViewBase::updateWidgetPositionsTimerFired()
{
    updateWidgetPositions();
}

int LocalFrameViewBase::scrollbarGutterWidth(bool isHorizontalWritingMode) const
{
    if (verticalScrollbar() && protect(verticalScrollbar())->isOverlayScrollbar())
        return 0;

    if (!verticalScrollbar() && !(scrollbarGutterStyle().isAuto() || ScrollbarTheme::theme().usesOverlayScrollbars()) && isHorizontalWritingMode)
        return ScrollbarTheme::theme().scrollbarThickness(scrollbarWidthStyle());

    if (!verticalScrollbar())
        return 0;

    return protect(verticalScrollbar())->width();
}

void LocalFrameViewBase::willDestroyRenderTree()
{
    host().detachCustomScrollbars();
    layoutContext().clearSubtreeLayoutRoot();
}

void LocalFrameViewBase::didDestroyRenderTree()
{
    ASSERT(!layoutContext().subtreeLayoutRoot());
    ASSERT(m_widgetsInRenderTree.isEmpty());

    ASSERT(!m_viewportConstrainedObjects || m_viewportConstrainedObjects->isEmptyIgnoringNullReferences());
    ASSERT(!m_slowRepaintObjects || m_slowRepaintObjects->isEmptyIgnoringNullReferences());
}

void LocalFrameViewBase::willRecalcStyle()
{
    CheckedPtr renderView = this->renderView();
    if (!renderView)
        return;

    renderView->compositor().willRecalcStyle();
}

void LocalFrameViewBase::styleAndRenderTreeDidChange()
{
    ScrollView::styleAndRenderTreeDidChange();
    if (!renderView())
        return;

    host().checkAndDispatchDidReachVisuallyNonEmptyState();
}

void LocalFrameViewBase::topContentDirectionDidChange()
{
    m_needsDeferredScrollbarsUpdate = true;
    m_needsDeferredPositionScrollbarLayers = true;
}

RenderReplaced* LocalFrameViewBase::embeddedSVGRoot() const
{
    CheckedPtr renderView = this->renderView();
    if (!renderView)
        return nullptr;

    auto* firstChild = renderView->firstChild();

    // Currently only embedded SVG documents participate in the size-negotiation logic.
    if (auto* svgRoot = dynamicDowncast<LegacyRenderSVGRoot>(firstChild))
        return svgRoot;

    return dynamicDowncast<RenderSVGRoot>(firstChild);
}

LayoutRect LocalFrameViewBase::layoutViewportRectIncludingObscuredInsets() const
{
    auto layoutViewportRect = this->layoutViewportRect();
    if (!host().isMainFrame())
        return layoutViewportRect;

    FloatBoxExtent insets = host().layoutViewportObscuredInsets();
    layoutViewportRect.expand({
        LayoutUnit::fromFloatRound(insets.top()),
        LayoutUnit::fromFloatRound(insets.right()),
        LayoutUnit::fromFloatRound(insets.bottom()),
        LayoutUnit::fromFloatRound(insets.left()),
    });
    return layoutViewportRect;
}

#if PLATFORM(IOS_FAMILY)
bool LocalFrameViewBase::useCustomFixedPositionLayoutRect() const
{
    return !host().settings().visualViewportEnabled() && m_useCustomFixedPositionLayoutRect;
}
#endif

void LocalFrameViewBase::scrollbarStyleDidChange()
{
    if (auto scrollableAreas = this->scrollableAreas()) {
        for (CheckedRef scrollableArea : *scrollableAreas)
            scrollableArea->scrollbarsController().updateScrollbarStyle();
    }
    scrollbarsController().updateScrollbarStyle();
}

void LocalFrameViewBase::scrollbarWidthChanged(ScrollbarWidth width)
{
    scrollbarsController().scrollbarWidthChanged(width);
    m_needsDeferredScrollbarsUpdate = true;
}

}
