/*
 * Copyright (C) 2024-2025 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "G4AnchorScrollSnapshots.h"
#include "Document.h"
#include "Element.h"
#include "FrameViewHost.h"
#include "LayerTreeCompositor.h"
#include "LocalFrameViewBase.h"
#include "PositionedLayoutConstraints.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderLayer.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "StyleComputedStyle+GettersInlines.h"

#include <WebCore/G4AnchorGeometry.h>
namespace WebCore {

AnchorScrollSnapshot::AnchorScrollSnapshot(const RenderBox& scroller, LayoutPoint snapshot)
    : m_scroller(scroller)
    , m_scrollSnapshot(snapshot)
{ }

AnchorScrollSnapshot::AnchorScrollSnapshot(LayoutPoint snapshot)
    : m_scroller(nullptr)
    , m_scrollSnapshot(snapshot)
{ }

LayoutSize AnchorScrollSnapshot::adjustmentForCurrentScrollPosition() const
{
    if (m_scroller)
        return m_scrollSnapshot - m_scroller->scrollPosition();
    return { };
}

AnchorStickySnapshot::AnchorStickySnapshot(const RenderBoxModelObject& sticky, LayoutSize snapshot)
    : m_sticky(sticky)
    , m_stickySnapshot(snapshot)
{ }

LayoutSize AnchorStickySnapshot::adjustmentForCurrentScrollPosition() const
{
    if (m_sticky && m_sticky->isStickilyPositioned())
        return m_sticky->stickyPositionOffset() - m_stickySnapshot;
    // If the box is no longer sticky positioned, just compensate for the snapshotted value against zero.
    return -m_stickySnapshot;
}

bool AnchorScrollAdjuster::isEmpty() const
{
    return !m_scrollSnapshots.size() && !m_hasChainedAnchor && !m_stickySnapshots.size();
}

AnchorScrollAdjuster::AnchorScrollAdjuster(RenderBox& anchored, const RenderBoxModelObject& defaultAnchor)
    : m_anchored(anchored)
{
    auto& style = anchored.style();

    auto compensatedAxes = style.anchorFunctionScrollCompensatedAxes();
    m_needsXAdjustment = compensatedAxes.contains(BoxAxis::Horizontal);
    m_needsYAdjustment = compensatedAxes.contains(BoxAxis::Vertical);

    auto containingWritingMode = anchored.container()->style().writingMode();
    if (auto positionAreaValue = style.positionArea().tryValue()) {
        if (positionAreaValue->coordMatchedTrackForAxis(BoxAxis::Horizontal, containingWritingMode, style.writingMode()) != Style::PositionAreaTrack::SpanAll)
            m_needsXAdjustment |= true;
        else {
            if (containingWritingMode.isHorizontal()) {
                auto alignment = style.justifySelf();
                m_needsXAdjustment |= alignment.isAuto() || alignment.isNormal() || alignment.isAnchorCenter();
            } else {
                auto alignment = style.alignSelf();
                m_needsXAdjustment |= alignment.isAuto() || alignment.isNormal() || alignment.isAnchorCenter();
            }
        }
        if (positionAreaValue->coordMatchedTrackForAxis(BoxAxis::Vertical, containingWritingMode, style.writingMode()) != Style::PositionAreaTrack::SpanAll)
            m_needsYAdjustment |= true;
        else {
            if (containingWritingMode.isHorizontal()) {
                auto alignment = style.alignSelf();
                m_needsYAdjustment |= alignment.isAuto() || alignment.isNormal() || alignment.isAnchorCenter();
            } else {
                auto alignment = style.justifySelf();
                m_needsYAdjustment |= alignment.isAuto() || alignment.isNormal() || alignment.isAnchorCenter();
            }
        }
    }

    if (!m_needsXAdjustment) {
        m_needsXAdjustment = containingWritingMode.isHorizontal()
            ? style.justifySelf().isAnchorCenter()
            : style.alignSelf().isAnchorCenter();
    }
    if (!m_needsYAdjustment) {
        m_needsYAdjustment = containingWritingMode.isHorizontal()
            ? style.alignSelf().isAnchorCenter()
            : style.justifySelf().isAnchorCenter();
    }

    m_isHidden = style.isForceHidden();

    if (auto anchorBox = dynamicDowncast<RenderBox>(defaultAnchor)) {
        if (CheckedPtr chainedAnchor = G4AnchorGeometry::defaultAnchorForBox(*anchorBox))
            m_hasChainedAnchor = true;
    }
}

RenderBox* AnchorScrollAdjuster::anchored() const
{
    return m_anchored.ptr();
}

bool AnchorScrollAdjuster::recaptureDiffers(const AnchorScrollAdjuster& other) const
{
    bool same = m_anchored.ptr() == other.m_anchored.ptr()
        && m_scrollSnapshots == other.m_scrollSnapshots
        && m_stickySnapshots == other.m_stickySnapshots;
    return !same;
}

void AnchorScrollAdjuster::addScrollSnapshot(const RenderBox& scroller)
{
    ASSERT(scroller.hasPotentiallyScrollableOverflow() && !is<RenderView>(scroller));
    m_scrollSnapshots.constructAndAppend(scroller, scroller.constrainedScrollPosition());
}

void AnchorScrollAdjuster::addViewportSnapshot(const RenderView& renderView, AnchorScrollAdjuster::Direction direction)
{
    CheckedPtr view = renderView.document().frameView();
    if (!view)
        return;
    auto position = view->constrainedScrollPosition(ScrollPosition(view->host().scrollPositionRespectingCustomFixedPosition()));
    m_scrollSnapshots.insert(0, AnchorScrollSnapshot { position });
    m_adjustmentForViewport = direction;
}

LayoutSize AnchorScrollAdjuster::adjustmentForViewport(const RenderView& renderView) const
{
    if (m_adjustmentForViewport) {
        // Viewport snapshot is stored in the first slot.
        ASSERT(m_scrollSnapshots.size() && !m_scrollSnapshots.first().m_scroller);
        CheckedPtr view = renderView.document().frameView();
        if (!view)
            return { };
        auto adjustment = m_scrollSnapshots.first().m_scrollSnapshot
            - view->constrainedScrollPosition(IntPoint(view->host().scrollPositionRespectingCustomFixedPosition()));
        adjustment.scale(m_adjustmentForViewport);
        return adjustment;
    }
    return { };
}

void AnchorScrollAdjuster::addStickySnapshot(const RenderBoxModelObject& sticky)
{
    ASSERT(sticky.isStickilyPositioned());
    m_stickySnapshots.constructAndAppend(sticky, sticky.stickyPositionOffset());
}

LayoutSize AnchorScrollAdjuster::accumulateAdjustments(const RenderView& renderView, const RenderBox& anchored) const
{
    ASSERT(m_anchored.ptr() == &anchored);
    LayoutSize scrollAdjustment;

    if (m_hasChainedAnchor) {
        if (CheckedPtr defaultAnchor = G4AnchorGeometry::defaultAnchorForBox(anchored)) {
            auto defaultAnchorBox = dynamicDowncast<RenderBox>(defaultAnchor.get());
            ASSERT(defaultAnchorBox); // We shouldn't exist if there's no default anchor.
            if (defaultAnchorBox) {
                // The anchor may itself be scroll-compensated. Recurse if needed.
                if (auto chainedAdjuster = renderView.layoutContext().anchorScrollAdjusterFor(*defaultAnchorBox))
                    scrollAdjustment += chainedAdjuster->accumulateAdjustments(renderView, *defaultAnchorBox);
            }
        }
    }

    for (auto snapshot : m_scrollSnapshots)
        scrollAdjustment += snapshot.adjustmentForCurrentScrollPosition();
    scrollAdjustment += adjustmentForViewport(renderView);

    for (auto snapshot : m_stickySnapshots)
        scrollAdjustment += snapshot.adjustmentForCurrentScrollPosition();

    if (!m_needsXAdjustment)
        scrollAdjustment.setWidth(0);
    if (!m_needsYAdjustment)
        scrollAdjustment.setHeight(0);
    return scrollAdjustment;
}

void AnchorScrollAdjuster::setFallbackLimits(const RenderBox& anchored)
{
    auto xConstraints = PositionedLayoutConstraints { anchored, anchored.writingMode().isHorizontal() ? LogicalBoxAxis::Inline : LogicalBoxAxis::Block };
    auto yConstraints = PositionedLayoutConstraints { anchored, anchored.writingMode().isHorizontal() ? LogicalBoxAxis::Block : LogicalBoxAxis::Inline };
    auto xLimits = xConstraints.originalContainingRange();
    auto yLimits = yConstraints.originalContainingRange();

    auto marginRect = anchored.marginBoxRect();
    marginRect.moveBy(anchored.location());
    m_fallbackLimits.m_min.setWidth(xLimits.min() - marginRect.x());
    m_fallbackLimits.m_min.setHeight(yLimits.min() - marginRect.y());
    m_fallbackLimits.m_max.setWidth(xLimits.max() - marginRect.maxX());
    m_fallbackLimits.m_max.setHeight(yLimits.max() - marginRect.maxY());

    m_hasFallback = true;
}

bool AnchorScrollAdjuster::invalidateForScroller(const RenderBox& scroller)
{
    bool anchoredNeedsInvalidation = false;
    for (auto snapshot : m_scrollSnapshots) {
        if (snapshot.m_scroller.get() == &scroller) {
            anchoredNeedsInvalidation = true;
            break;
        }
    }
    if (anchoredNeedsInvalidation) {
        m_anchored->setNeedsLayout();
        ASSERT(m_anchored->element());
        if (CheckedPtr element = m_anchored->element())
            element->invalidateForAnchorRectChange();
    }
    return anchoredNeedsInvalidation;
}

void AnchorScrollAdjuster::removeMatchingSnapshots(const AnchorScrollAdjuster& containerAdjuster)
{
    if (m_adjustmentForViewport != containerAdjuster.m_adjustmentForViewport)
        return;
    if (containerAdjuster.m_adjustmentForViewport) {
        ASSERT(!containerAdjuster.m_scrollSnapshots.first().m_scroller && !m_scrollSnapshots.first().m_scroller);
        m_adjustmentForViewport = 0;
    }
    for (auto containerSnapshot : containerAdjuster.m_scrollSnapshots) {
        m_scrollSnapshots.removeFirstMatching([containerSnapshot](const auto& selfSnapshot) {
            return selfSnapshot.m_scroller.get() == containerSnapshot.m_scroller.get();
        });
    }
}

static void clearAnchorScrollSnapshots(RenderBox& anchored, bool clearAnchorScrollAdjustment = true)
{
    if (!anchored.layer()->anchorScrollAdjustment())
        return;
    anchored.layoutContext().unregisterAnchorScrollAdjusterFor(anchored, clearAnchorScrollAdjustment);
}

static bool isFixedForAnchorScroll(const RenderBoxModelObject& box)
{
    return box.layer() && box.layer()->behavesAsFixed();
}

void G4AnchorScrollSnapshots::captureScrollSnapshots(RenderBox& anchored, bool invalidateStyleForScrollPositionChanges)
{
    if (!anchored.layer())
        return;

    CheckedPtr defaultAnchor = G4AnchorGeometry::defaultAnchorForBox(anchored);
    if (!defaultAnchor)
        return clearAnchorScrollSnapshots(anchored);

    AnchorScrollAdjuster adjuster(anchored, *defaultAnchor);
    if (!adjuster.mayNeedAdjustment()) // Note: We sometimes hit this path during interleaved layout because style bits aren't set yet.
        return clearAnchorScrollSnapshots(anchored);

    CheckedPtr containingBlock = anchored.containingBlock();
    ASSERT(defaultAnchor->isDescendantOf(containingBlock.get()));

    bool isFixedAnchor = isFixedForAnchorScroll(*defaultAnchor);
    if (defaultAnchor->isStickilyPositioned())
        adjuster.addStickySnapshot(*defaultAnchor);
    for (CheckedPtr ancestor = defaultAnchor->container(); ancestor && ancestor != containingBlock; ancestor = ancestor->container()) {
        if (auto* box = dynamicDowncast<RenderBox>(ancestor.get())) {
            if (box->hasPotentiallyScrollableOverflow())
                adjuster.addScrollSnapshot(*box);
            if (isFixedForAnchorScroll(*box))
                isFixedAnchor = true;
            if (box->isStickilyPositioned())
                adjuster.addStickySnapshot(*box);
        }
    }

    bool clearAdjustmentIfEmpty = true;
    bool isFixedAnchored = isFixedForAnchorScroll(anchored);
    if (isFixedAnchored != isFixedAnchor && !isFixedForAnchorScroll(*containingBlock)) {
        auto direction = isFixedAnchored ? AnchorScrollAdjuster::Direction::Normal : AnchorScrollAdjuster::Direction::Reverse;
        adjuster.addViewportSnapshot(anchored.view(), direction);
        // Check if we're already nested in a scroll-adjusted container, and if so unwind any shared scroll adjustments.
        for (CheckedPtr ancestor = anchored.parent(); ancestor && ancestor != containingBlock; ancestor = ancestor->parent()) {
            auto* box = dynamicDowncast<RenderBox>(ancestor.get());
            if (!box || !box->layer() || !box->layer()->anchorScrollAdjustment())
                continue;
            if (auto* ancestorAdjuster = box->layoutContext().anchorScrollAdjusterFor(*box)) {
                adjuster.removeMatchingSnapshots(*ancestorAdjuster);
                // We use the presence of the adjustment on fixedpos as a compositing signal.
                anchored.layer()->setAnchorScrollAdjustment({ });
                clearAdjustmentIfEmpty = false;
            }
        }
    }

    if (adjuster.isEmpty())
        return clearAnchorScrollSnapshots(anchored, clearAdjustmentIfEmpty);

    if (!anchored.style().positionTryFallbacks().isNone()
        || anchored.style().positionVisibility().contains(Style::PositionVisibilityValue::NoOverflow))
        adjuster.setFallbackLimits(anchored);

    auto captureDiff = anchored.layoutContext().registerAnchorScrollAdjuster(WTF::move(adjuster));
    if (invalidateStyleForScrollPositionChanges && AnchorScrollAdjuster::SnapshotsDiffer == captureDiff && anchored.style().usesAnchorFunctions()) {
        // Scroll positions changed since the last capture, which means anchor() resolution needs updating.
        if (CheckedPtr element = anchored.element())
            element->invalidateForAnchorRectChange();
    }
    protect(anchored)->layer()->setAnchorScrollAdjustment({ });
}

void G4AnchorScrollSnapshots::updateScrollAdjustments(RenderView& renderView)
{
    // https://drafts.csswg.org/css-anchor-position-1/#scroll
    auto& layoutContext = renderView.layoutContext();
    bool needsRecompositing = false;

    for (auto adjuster : layoutContext.anchorScrollAdjusters()) {
        CheckedPtr anchored = adjuster.anchored();
        if (!anchored || !anchored->layer()) {
            ASSERT_NOT_REACHED(); // RenderBox failed to clean up.
            continue;
        }

        LayoutSize scrollOffset = adjuster.accumulateAdjustments(renderView, *anchored);
        if (!anchored->layer()->setAnchorScrollAdjustment(scrollOffset))
            continue;

        bool shouldBeHidden = false;
        bool needsInvalidation = false;
        if (adjuster.hasFallbackLimits()) {
            if (adjuster.exceedsFallbackLimits(scrollOffset)) {
                if (!anchored->style().positionTryFallbacks().isNone()) {
                    anchored->setNeedsLayout();
                    needsInvalidation = true;
                } else
                    shouldBeHidden = anchored->style().positionVisibility().contains(Style::PositionVisibilityValue::NoOverflow);
            }
        }
        if (!shouldBeHidden && (anchored->style().positionVisibility().contains(Style::PositionVisibilityValue::AnchorsVisible) || anchored->style().positionVisibility().contains(Style::PositionVisibilityValue::AnchorVisible)))
            shouldBeHidden = G4AnchorGeometry::isDefaultAnchorInvisibleOrClippedByInterveningBoxes(*anchored);

        if (needsInvalidation || shouldBeHidden != adjuster.isHidden()) {
            ASSERT(anchored->element());
            if (CheckedPtr element = anchored->element())
                element->invalidateForAnchorRectChange(); // FIXME: Optimize this.
        } else
            needsRecompositing = true;
    };

    if (needsRecompositing && !layoutContext.isInLayout())
        if (auto* compositor = renderView.layerTreeCompositor())
            compositor->scheduleCompositingLayerUpdate();
}



} // namespace WebCore
