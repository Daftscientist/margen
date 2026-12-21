/*
 * Copyright (C) 2006-2023 Apple Inc. All rights reserved.
 * Copyright (C) 2019 Adobe. All rights reserved.
 * Copyright (C) 2014 Google. All rights reserved.
 * Copyright (C) 2020 Igalia S.L.
 *
 * Portions are Copyright (C) 1998 Netscape Communications Corporation.
 *
 * Other contributors:
 *   Robert O'Callahan <roc+@cs.cmu.edu>
 *   David Baron <dbaron@fas.harvard.edu>
 *   Christian Biesinger <cbiesinger@web.de>
 *   Randall Jesup <rjesup@wgate.com>
 *   Roland Mainz <roland.mainz@informatik.med.uni-giessen.de>
 *   Josh Soref <timeless@mac.com>
 *   Boris Zbarsky <bzbarsky@mit.edu>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Alternatively, the contents of this file may be used under the terms
 * of either the Mozilla Public License Version 1.1, found at
 * http://www.mozilla.org/MPL/ (the "MPL") or the GNU General Public
 * License Version 2.0, found at http://www.fsf.org/copyleft/gpl.html
 * (the "GPL"), in which case the provisions of the MPL or the GPL are
 * applicable instead of those above.  If you wish to allow use of your
 * version of this file only under the terms of one of those two
 * licenses (the MPL or the GPL) and not to allow others to use your
 * version of this file under the LGPL, indicate your decision by
 * deletingthe provisions above and replace them with the notice and
 * other provisions required by the MPL or the GPL, as the case may be.
 * If you do not delete the provisions above, a recipient may use your
 * version of this file under any of the LGPL, the MPL or the GPL.
 */

// RenderLayerScrollableArea's layout half (G5 Q): the scroll dimensions and origin, scrollbar presence and steps and the overflow controls' placement.
// These are RenderLayerScrollableArea member definitions moved here unchanged from rendering/RenderLayerScrollableArea.cpp. The members it forwards are defined
// here as RenderLayerScrollableArea::<name>Implementation and reached through IntegratedRenderLayerScrollableAreaLayout; the ones only layout code calls keep
// their names.
// The integrated layout family of Q (IntegratedRenderLayerScrollableAreaLayout) is at the end of this file.

#include "config.h"
#include "RenderLayerScrollableArea.h"

#include "LocalFrameViewBase.h"
#include "DocumentHost.h"
#include "DocumentEditing.h"
#include "DocumentInteraction.h"
#include "FrameViewHost.h"
#include "ScrollingNodeRegistry.h"
#include <WebCore/G4AnchorScrollSnapshots.h>
#include "ContainerNodeInlines.h"
#include "DocumentInlines.h"
#include "RenderEditingNotifications.h"
#include "ElementInlines.h"
#include "ElementInlinesLight.h"
#include "ElementRuleCollector.h"
#include "GraphicsLayer.h"
#include "HTMLBodyElement.h"
#include "HTMLHtmlElement.h"
#include "HitTestResult.h"
#include "LayoutScope.h"
#include "NodeRendererInlines.h"
#include "Logging.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderElementInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderGeometryMap.h"
#include "RenderLayerBacking.h"
#include "RenderLayerCompositor.h"
#include "RenderLayerInlines.h"
#include "RenderObjectInlines.h"
#include "RenderScrollbar.h"
#include "RenderScrollbarPart.h"
#include "RenderTheme.h"
#include "RenderView.h"
#include "ScrollAnchoringController.h"
#include "ScrollAnimator.h"
#include "ScrollbarTheme.h"
#include "ScrollbarUpdateScope.h"
#include "ScrollbarsController.h"
#include "ShadowRoot.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <wtf/SetForScope.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/MakeString.h>
#include <WebCore/RenderLayerScrollableAreaStageClients.h>

namespace WebCore {

bool RenderLayerScrollableArea::positionOverflowControls(const IntSize& offsetFromRoot)
{
    if (!m_hBar && !m_vBar && !m_layer.canResize())
        return false;

    if (!m_layer.renderBox())
        return false;

    auto rects = overflowControlsRects();
    bool changed = false;

    if (RefPtr vBar = m_vBar) {
        rects.verticalScrollbar.move(offsetFromRoot);
        if (vBar->frameRect() != rects.verticalScrollbar) {
            vBar->setFrameRect(rects.verticalScrollbar);
            changed = true;
        }
    }

    if (RefPtr hBar = m_hBar) {
        rects.horizontalScrollbar.move(offsetFromRoot);
        if (hBar->frameRect() != rects.horizontalScrollbar) {
            hBar->setFrameRect(rects.horizontalScrollbar);
            changed = true;
        }
    }

    if (m_scrollCorner && m_scrollCorner->borderBoxRectInContainer() != rects.scrollCorner) {
        m_scrollCorner->setBorderBoxInContainer(rects.scrollCorner);
        changed = true;
    }

    if (m_resizer && m_resizer->borderBoxRectInContainer() != rects.resizer) {
        m_resizer->setBorderBoxInContainer(rects.resizer);
        changed = true;
    }
    return changed;
}

void RenderLayerScrollableArea::computeScrollDimensionsImplementation()
{
    m_scrollDimensionsDirty = false;

    CheckedPtr box = m_layer.renderBox();

    auto overflowRect = box->layoutOverflowRect();

    m_scrollWidth = roundToInt(overflowRect.width());
    m_scrollHeight = roundToInt(overflowRect.height());

    computeScrollOrigin();
    computeHasCompositedScrollableOverflow(LayoutUpToDate::Yes);
}

void RenderLayerScrollableArea::computeScrollOrigin()
{
    CheckedPtr box = m_layer.renderBox();

    auto overflowRect = box->layoutOverflowRect();
    box->flipForWritingMode(overflowRect);

    int scrollableLeftOverflow = roundToInt(overflowRect.x() - box->borderLeft());
    if (shouldPlaceVerticalScrollbarOnLeft())
        scrollableLeftOverflow -= verticalScrollbarWidth(OverlayScrollbarSizeRelevancy::IgnoreOverlayScrollbarSize, box->writingMode().isHorizontal());

    int scrollableTopOverflow = roundToInt(overflowRect.y() - box->borderTop());
    setScrollOrigin(IntPoint(-scrollableLeftOverflow, -scrollableTopOverflow));

    // Horizontal scrollbar offsets depend on the scroll origin when vertical
    // scrollbars are on the left.
    if (RefPtr hBar = m_hBar)
        hBar->offsetDidChange();
}

void RenderLayerScrollableArea::computeHasCompositedScrollableOverflowImplementation(LayoutUpToDate layoutUpToDate)
{
    bool hasCompositedScrollableOverflow = m_hasCompositedScrollableOverflow;

    switch (layoutUpToDate) {
    case LayoutUpToDate::No:
        // If layout is not up to date, the only thing we can reliably know is that style prevents overflow scrolling.
        if (!canUseCompositedScrolling())
            hasCompositedScrollableOverflow = false;
        break;
    case LayoutUpToDate::Yes:
        hasCompositedScrollableOverflow = canUseCompositedScrolling() && (hasScrollableHorizontalOverflow() || hasScrollableVerticalOverflow());
        break;
    }

    if (hasCompositedScrollableOverflow == m_hasCompositedScrollableOverflow)
        return;

    m_layer.setSelfAndDescendantsNeedPositionUpdate();

    // Whether this layer does composited scrolling affects the configuration of descendant sticky layers. We have to
    // dirty from the enclosing stacking context because overflow scroll doesn't create stacking context so those
    // containing block descendants may not be paint-order descendants, and the compositing dirty bits on RenderLayer act in paint order.
    if (auto* paintParent = m_layer.stackingContext())
        paintParent->setDescendantsNeedUpdateBackingAndHierarchyTraversal();

    m_hasCompositedScrollableOverflow = hasCompositedScrollableOverflow;
    if (m_hasCompositedScrollableOverflow)
        m_layer.compositor().layerGainedCompositedScrollableOverflow(m_layer);
}

void RenderLayerScrollableArea::updateScrollbarPresenceAndState(std::optional<bool> hasHorizontalOverflow, std::optional<bool> hasVerticalOverflow)
{
    auto* box = m_layer.renderBox();
    ASSERT(box);

    enum class ScrollbarState {
        NoScrollbar,
        Enabled,
        Disabled
    };

    auto scrollbarForAxis = [&](ScrollbarOrientation orientation) -> RefPtr<Scrollbar>& {
        return orientation == ScrollbarOrientation::Horizontal ? m_hBar : m_vBar;
    };

    auto stateForScrollbar = [&](ScrollbarOrientation orientation, std::optional<bool> hasOverflow, ScrollbarState nonScrollableState) {
        if (hasOverflow)
            return *hasOverflow ? ScrollbarState::Enabled : nonScrollableState;
        
        // If we don't have information about overflow (because we haven't done layout yet), just return the current state of the scrollbar.
        auto* existingScrollbar = scrollbarForAxis(orientation).get();
        return (existingScrollbar && existingScrollbar->enabled()) ? ScrollbarState::Enabled : nonScrollableState;
    };

    auto stateForScrollbarOnAxis = [&](ScrollbarOrientation orientation, std::optional<bool> hasOverflow) {
        if (box->hasAlwaysPresentScrollbar(orientation))
            return stateForScrollbar(orientation, hasOverflow, ScrollbarState::Disabled);

        if (box->hasAutoScrollbar(orientation))
            return stateForScrollbar(orientation, hasOverflow, ScrollbarState::NoScrollbar);

        return ScrollbarState::NoScrollbar;
    };

    auto horizontalBarState = stateForScrollbarOnAxis(ScrollbarOrientation::Horizontal, hasHorizontalOverflow);
    setHasHorizontalScrollbar(horizontalBarState != ScrollbarState::NoScrollbar);
    if (horizontalBarState != ScrollbarState::NoScrollbar)
        Ref { *m_hBar }->setEnabled(horizontalBarState == ScrollbarState::Enabled);

    auto verticalBarState = stateForScrollbarOnAxis(ScrollbarOrientation::Vertical, hasVerticalOverflow);
    setHasVerticalScrollbar(verticalBarState != ScrollbarState::NoScrollbar);
    if (verticalBarState != ScrollbarState::NoScrollbar)
        Ref { *m_vBar }->setEnabled(verticalBarState == ScrollbarState::Enabled);
}

void RenderLayerScrollableArea::updateScrollbarsAfterStyleChangeImplementation(const Style::ComputedStyle* oldStyle)
{
    // Overflow is a box concept.
    RenderBox* box = m_layer.renderBox();
    if (!box)
        return;

    // List box parts handle the scrollbars by themselves so we have nothing to do.
    if (box->style().usedAppearance() == StyleAppearance::Listbox)
        return;

    bool hadVerticalScrollbar = hasVerticalScrollbar();
    updateScrollbarPresenceAndState();
    bool hasVerticalScrollbar = this->hasVerticalScrollbar();

    if (hadVerticalScrollbar != hasVerticalScrollbar || (hasVerticalScrollbar && oldStyle && oldStyle->shouldPlaceVerticalScrollbarOnLeft() != box->style().shouldPlaceVerticalScrollbarOnLeft()))
        computeScrollOrigin();

    if (!m_scrollDimensionsDirty)
        updateScrollableAreaSet(hasScrollableHorizontalOverflow() || hasScrollableVerticalOverflow());

    const auto scrollbarsHaveDarkAppearance = useDarkAppearanceForScrollbars();
    if (scrollbarsHaveDarkAppearance != m_useDarkAppearanceForScrollbars) {
        m_useDarkAppearanceForScrollbars = scrollbarsHaveDarkAppearance;
        m_layer.setNeedsCompositingGeometryUpdate();
        // The scroll corner must be repainted to match the new scrollbar appearance.
        invalidateScrollCorner(scrollCornerRect());
    }
}

// This is called from layout code (before updateLayerPositions).
std::optional<ScrollbarUpdateScope> RenderLayerScrollableArea::updateScrollInfoAfterLayoutImplementation()
{
    CheckedPtr box = m_layer.renderBox();
    if (!box)
        return { };

    m_scrollDimensionsDirty = true;
    auto originalScrollPosition = scrollPosition();

    computeScrollDimensions();
    m_layer.updateSelfPaintingLayer();

    // FIXME: Ensure that offsets are also updated in case of programmatic style changes.
    // https://bugs.webkit.org/show_bug.cgi?id=135964
    updateSnapOffsets();

    if (!box->isHTMLMarquee() && !isRubberBandInProgress() && !isUserScrollInProgress()) {
        // Layout may cause us to be at an invalid scroll position. In this case we need
        // to pull our scroll offsets back to the max (or push them up to the min).
        auto scrollOffset = this->scrollOffset();
        if (scrollOffset != minimumScrollOffset()) {
            auto clampedScrollOffset = clampScrollOffset(scrollOffset);
            if (clampedScrollOffset != scrollOffset)
                scrollToOffset(clampedScrollOffset);
        }
    }

    // List box parts handle the scrollbars by themselves so we have nothing to do.
    if (box->style().usedAppearance() == StyleAppearance::Listbox)
        return { };

    bool hadHorizontalScrollbar = hasHorizontalScrollbar();
    bool hadVerticalScrollbar = hasVerticalScrollbar();

    bool hasHorizontalOverflow = this->hasHorizontalOverflow();
    bool hasVerticalOverflow = this->hasVerticalOverflow();

    updateScrollbarPresenceAndState(hasHorizontalOverflow, hasVerticalOverflow);

    // Scrollbars with auto behavior may need to lay out again if scrollbars got added or removed.
    EnumSet<ScrollbarOrientation> autoScrollbarChanges;
    if (box->hasAutoScrollbar(ScrollbarOrientation::Horizontal) && (hadHorizontalScrollbar != hasHorizontalScrollbar()))
        autoScrollbarChanges.add(ScrollbarOrientation::Horizontal);

    if (box->hasAutoScrollbar(ScrollbarOrientation::Vertical) && (hadVerticalScrollbar != hasVerticalScrollbar()))
        autoScrollbarChanges.add(ScrollbarOrientation::Vertical);

    if (!autoScrollbarChanges.isEmpty()) {
        if (autoScrollbarChanges.contains(ScrollbarOrientation::Vertical) && shouldPlaceVerticalScrollbarOnLeft())
            computeScrollOrigin();
        m_layer.updateSelfPaintingLayer();
    }

    return ScrollbarUpdateScope { *this, originalScrollPosition, autoScrollbarChanges, hasHorizontalOverflow ? HasHorizontalOverflow::Yes : HasHorizontalOverflow::No, hasVerticalOverflow ? HasVerticalOverflow::Yes : HasVerticalOverflow::No };
}

void RenderLayerScrollableArea::updateScrollbarStepsImplementation()
{
    if (!m_hBar && !m_vBar)
        return;

    CheckedPtr box = m_layer.renderBox();
    ASSERT(box);

    LayoutRect paddedLayerBounds(0_lu, 0_lu, box->paddingBoxWidth(), box->paddingBoxHeight());
    paddedLayerBounds.contract(box->scrollPaddingForViewportRect(paddedLayerBounds));

    // Set up the  page step/line step.
    if (RefPtr hBar = m_hBar) {
        int width = roundToInt(paddedLayerBounds.width());
        hBar->setSteps(Scrollbar::pixelsPerLineStep(width), Scrollbar::pageStep(width));
    }
    if (RefPtr vBar = m_vBar) {
        int height = roundToInt(paddedLayerBounds.height());
        vBar->setSteps(Scrollbar::pixelsPerLineStep(height), Scrollbar::pageStep(height));
    }
}

// The integrated layout family of Q: each operation runs the original body.
class IntegratedRenderLayerScrollableAreaLayout final : public RenderLayerScrollableAreaLayoutClient, public RefCounted<IntegratedRenderLayerScrollableAreaLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void computeScrollDimensions(RenderLayerScrollableArea& renderer) final { renderer.computeScrollDimensionsImplementation(); }
    void computeHasCompositedScrollableOverflow(RenderLayerScrollableArea& renderer, LayoutUpToDate layoutUpToDate) final { renderer.computeHasCompositedScrollableOverflowImplementation(layoutUpToDate); }
    void updateScrollbarsAfterStyleChange(RenderLayerScrollableArea& renderer, const Style::ComputedStyle* oldStyle) final { renderer.updateScrollbarsAfterStyleChangeImplementation(oldStyle); }
    std::optional<ScrollbarUpdateScope> updateScrollInfoAfterLayout(RenderLayerScrollableArea& renderer) final { return renderer.updateScrollInfoAfterLayoutImplementation(); }
    void updateScrollbarSteps(RenderLayerScrollableArea& renderer) final { renderer.updateScrollbarStepsImplementation(); }
};

void installRenderLayerScrollableAreaLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderLayerScrollableAreaLayoutClient>(adoptRef(*new IntegratedRenderLayerScrollableAreaLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}

} // namespace WebCore
