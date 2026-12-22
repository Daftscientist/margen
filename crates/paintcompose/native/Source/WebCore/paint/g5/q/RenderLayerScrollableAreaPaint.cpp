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

// RenderLayerScrollableArea's paint half (G5 Q): the overflow controls, scroll corner, resizer and overlay scrollbars.
// These are RenderLayerScrollableArea member definitions moved here unchanged from rendering/RenderLayerScrollableArea.cpp. The members it forwards are defined
// here as RenderLayerScrollableArea::<name>Implementation and reached through IntegratedRenderLayerScrollableAreaPaint; the ones only paint code calls keep
// their names.
// The integrated paint family of Q (IntegratedRenderLayerScrollableAreaPaint) is at the end of this file.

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

void RenderLayerScrollableArea::paintOverflowControlsImplementation(GraphicsContext& context, OptionSet<PaintBehavior> paintBehavior, const IntPoint& paintOffset, const IntRect& damageRect, bool paintingOverlayControls)
{
    // Don't do anything if we have no overflow.
    auto& renderer = m_layer.renderer();
    if (!renderer.hasNonVisibleOverflow())
        return;

    if (!showsOverflowControls())
        return;

    // Overlay scrollbars paint in a second pass through the layer tree so that they will paint
    // on top of everything else. If this is the normal painting pass, paintingOverlayControls
    // will be false, and we should just tell the root layer that there are overlay scrollbars
    // that need to be painted. That will cause the second pass through the layer tree to run,
    // and we'll paint the scrollbars then. In the meantime, cache tx and ty so that the
    // second pass doesn't need to re-enter the RenderTree to get it right.
    if (hasOverlayScrollbars() && !paintingOverlayControls) {
        m_cachedOverlayScrollbarOffset = paintOffset;

        // It's not necessary to do the second pass if the scrollbars paint into layers.
        if ((m_hBar && layerForHorizontalScrollbar()) || (m_vBar && layerForVerticalScrollbar()))
            return;
        IntRect localDamageRect = damageRect;
        localDamageRect.moveBy(-paintOffset);
        if (!overflowControlsIntersectRect(localDamageRect))
            return;

        CheckedPtr paintingRoot = m_layer.enclosingCompositingLayer();
        if (!paintingRoot)
            paintingRoot = renderer.view().layer();

        if (auto* scrollableArea = paintingRoot->scrollableArea())
            scrollableArea->setContainsDirtyOverlayScrollbars(true);
        return;
    }

    // This check is required to avoid painting custom CSS scrollbars twice.
    if (paintingOverlayControls && !hasOverlayScrollbars())
        return;

    IntPoint adjustedPaintOffset = paintOffset;
    if (paintingOverlayControls)
        adjustedPaintOffset = m_cachedOverlayScrollbarOffset;

    std::optional<RenderLayer::OverflowControlRects> controlRects;

    auto layerForScrollbar = [&](ScrollbarOrientation orientation) -> GraphicsLayer* {
        switch (orientation) {
        case ScrollbarOrientation::Horizontal:
            return layerForHorizontalScrollbar();
        case ScrollbarOrientation::Vertical:
            return layerForVerticalScrollbar();
        }
        return nullptr;
    };

    auto paintScrollBarIfNecessary = [&](RefPtr<Scrollbar> scrollbar, IntRect damageRect) {
        if (!scrollbar)
            return;

        if (layerForScrollbar(scrollbar->orientation()) && !paintBehavior.contains(PaintBehavior::FlattenCompositingLayers))
            return;

        if (!controlRects)
            controlRects = overflowControlsRects();

        auto contentPaintOffset = adjustedPaintOffset + controlRects->scrollbarRect(scrollbar->orientation()).location();
        auto widgetLocation = scrollbar->location();
        auto widgetPaintOffset = contentPaintOffset - widgetLocation;

        auto stateSaver = GraphicsContextStateSaver { context, false };

        if (!widgetPaintOffset.isZero()) {
            stateSaver.save();
            context.translate(widgetPaintOffset);
            damageRect.move(-widgetPaintOffset.width(), -widgetPaintOffset.height());
        }

        bool paintingIntoSnapshot = paintBehavior.contains(PaintBehavior::Snapshotting);
        if (paintingIntoSnapshot)
            scrollbar->setPaintingIntoSnapshot(true);
        scrollbar->paint(context, damageRect);
        if (paintingIntoSnapshot)
            scrollbar->setPaintingIntoSnapshot(false);
    };

    paintScrollBarIfNecessary(m_hBar, damageRect);
    paintScrollBarIfNecessary(m_vBar, damageRect);

    if (layerForScrollCorner() && !paintBehavior.contains(PaintBehavior::FlattenCompositingLayers))
        return;

    if (!controlRects)
        controlRects = overflowControlsRects();

    // We fill our scroll corner with white if we have a scrollbar that doesn't run all the way up to the
    // edge of the box.
    paintScrollCorner(context, adjustedPaintOffset, controlRects->scrollCorner, damageRect);

    // Paint our resizer last, since it sits on top of the scroll corner.
    paintResizer(context, adjustedPaintOffset, controlRects->resizer, damageRect);
}

void RenderLayerScrollableArea::paintScrollCornerImplementation(GraphicsContext& context, const IntPoint& paintOffset, const IntRect& scrollCornerRect, const IntRect& damageRect)
{
    IntRect absRect = scrollCornerRect;
    absRect.moveBy(paintOffset);
    if (!absRect.intersects(damageRect))
        return;

    if (context.invalidatingControlTints()) {
        updateScrollCornerStyle();
        return;
    }

    if (m_scrollCorner) {
        m_scrollCorner->paintIntoRect(context, paintOffset, absRect);
        return;
    }

    // We don't want to paint a corner if we have overlay scrollbars, since we need
    // to see what is behind it.
    if (!hasOverlayScrollbars())
        ScrollbarTheme::theme().paintScrollCorner(*this, context, absRect);
}

void RenderLayerScrollableArea::paintResizerImplementation(GraphicsContext& context, const LayoutPoint& paintOffset, const IntRect& resizerRect, const LayoutRect& damageRect)
{
    auto& renderer = m_layer.renderer();
    if (renderer.style().resize() == Style::Resize::None)
        return;

    LayoutRect resizerAbsRect = resizerRect;
    resizerAbsRect.moveBy(paintOffset);
    if (!resizerAbsRect.intersects(damageRect))
        return;

    if (context.invalidatingControlTints()) {
        updateResizerStyle();
        return;
    }

    if (m_resizer) {
        m_resizer->paintIntoRect(context, paintOffset, resizerAbsRect);
        return;
    }

    renderer.theme().paintPlatformResizer(renderer, context, resizerAbsRect);

    // Draw a frame around the resizer if there are any scrollbars present.
    if (!hasOverlayScrollbars() && (m_vBar || m_hBar) && renderer.style().scrollbarWidth() != Style::ScrollbarWidth::None)
        renderer.theme().paintPlatformResizerFrame(renderer, context, resizerAbsRect);
}

void RenderLayerScrollableArea::paintOverlayScrollbars(GraphicsContext& context, const LayoutRect& damageRect, OptionSet<PaintBehavior> paintBehavior, RenderObject* subtreePaintRoot)
{
    if (!m_containsDirtyOverlayScrollbars)
        return;

    RenderLayer::LayerPaintingInfo paintingInfo(&m_layer, enclosingIntRect(damageRect), paintBehavior, LayoutSize(), subtreePaintRoot);
    m_layer.paintLayer(context, paintingInfo, RenderLayer::PaintLayerFlag::PaintingOverlayScrollbars);

    m_containsDirtyOverlayScrollbars = false;
}

// The integrated paint family of Q: each operation runs the original body.
class IntegratedRenderLayerScrollableAreaPaint final : public RenderLayerScrollableAreaPaintClient, public RefCounted<IntegratedRenderLayerScrollableAreaPaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void paintOverflowControls(RenderLayerScrollableArea& renderer, GraphicsContext& context, OptionSet<PaintBehavior> paintBehavior, const IntPoint& paintOffset, const IntRect& damageRect, bool paintingOverlayControls) final { renderer.paintOverflowControlsImplementation(context, paintBehavior, paintOffset, damageRect, paintingOverlayControls); }
    void paintScrollCorner(RenderLayerScrollableArea& renderer, GraphicsContext& context, const IntPoint& paintOffset, const IntRect& scrollCornerRect, const IntRect& damageRect) final { renderer.paintScrollCornerImplementation(context, paintOffset, scrollCornerRect, damageRect); }
    void paintResizer(RenderLayerScrollableArea& renderer, GraphicsContext& context, const LayoutPoint& paintOffset, const IntRect& resizerRect, const LayoutRect& damageRect) final { renderer.paintResizerImplementation(context, paintOffset, resizerRect, damageRect); }
};

void installRenderLayerScrollableAreaPaintFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderLayerScrollableAreaPaintClient>(adoptRef(*new IntegratedRenderLayerScrollableAreaPaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}

} // namespace WebCore
