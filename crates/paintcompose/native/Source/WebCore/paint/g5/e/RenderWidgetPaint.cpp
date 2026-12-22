/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 * Copyright (C) 2000 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2004-2022 Apple Inc. All rights reserved.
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
 *
 */

// RenderWidget's paint half (G5 E): painting a widget and its overflow controls.
// These are RenderWidget member definitions moved here unchanged from rendering/RenderWidget.cpp. The members it forwards are defined
// here as RenderWidget::<name>Implementation and reached through IntegratedRenderReplacedPaint; the ones only paint code calls keep
// their names.

#include "config.h"
#include "RenderWidget.h"

#include "AXNotificationSink.h"
#include "BackgroundPainter.h"
#include "DocumentSecurityOrigin.h"
#include "FloatRoundedRect.h"
#include "HTMLFrameOwnerElement.h"
#include "HitTestResult.h"
#include "LocalFrameViewBase.h"
#include "PaintInfo.h"
#include "RenderBox.h"
#include "RenderBoxInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderElementInlines.h"
#include "RenderLayer.h"
#include "RenderLayerBacking.h"
#include "RenderLayerScrollableArea.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "RenderWidgetInlines.h"
#include "SecurityOrigin.h"
#include <wtf/Ref.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <WebCore/RenderReplacedStageClients.h>

namespace WebCore {

void RenderWidget::paintContents(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    ASSERT(!isSkippedContentRoot(*this));

    if (paintInfo.requireSecurityOriginAccessForWidgets) {
        bool shouldAllow = viewHost().frameOwnerContentIsSameOriginDomain(protect(frameOwnerElement()), document());

        if (!shouldAllow)
            return;
    }

    auto contentPaintOffset = paintOffset + location() + contentBoxRect().location();
    auto snappedPaintOffset = roundPointToDevicePixels(contentPaintOffset, protect(document())->deviceScaleFactor());

    // Tell the widget to paint now. This is the only time the widget is allowed
    // to paint itself. That way it will composite properly with z-indexed layers.
    LayoutRect paintRect = paintInfo.rect;

    OptionSet<PaintBehavior> oldBehavior = PaintBehavior::Normal;
    if (paintInfo.paintBehavior & PaintBehavior::DefaultAsynchronousImageDecode) {
        if (RefPtr frameView = dynamicDowncast<LocalFrameViewBase>(m_widget)) {
            oldBehavior = frameView->paintBehavior();
            frameView->setPaintBehavior(oldBehavior | PaintBehavior::DefaultAsynchronousImageDecode);
        }
    }

    auto widgetLocation = protect(m_widget)->frameRect().location();
    auto widgetPaintOffset = snappedPaintOffset - widgetLocation;
    // When painting widgets into compositing layers, tx and ty are relative to the enclosing compositing layer,
    // not the root. In this case, shift the CTM and adjust the paintRect to be root-relative to fix plug-in drawing.
    if (!widgetPaintOffset.isZero()) {
        paintInfo.context().translate(widgetPaintOffset);
        paintRect.move(-widgetPaintOffset.width(), -widgetPaintOffset.height());
    }

    if (paintInfo.regionContext) {
        AffineTransform transform;
        transform.translate(snappedPaintOffset);
        paintInfo.regionContext->pushTransform(transform);
    }

    // FIXME: Remove repaintrect enclosing/integral snapping when RenderWidget becomes device pixel snapped.
    protect(m_widget)->paint(paintInfo.context(), enclosingIntRect(paintRect), paintInfo.requireSecurityOriginAccessForWidgets ? Widget::SecurityOriginPaintPolicy::AccessibleOriginOnly : Widget::SecurityOriginPaintPolicy::AnyOrigin, paintInfo.regionContext);

    if (paintInfo.regionContext)
        paintInfo.regionContext->popTransform();

    if (!widgetPaintOffset.isZero())
        paintInfo.context().translate(-widgetPaintOffset);

    if (RefPtr frameView = dynamicDowncast<LocalFrameViewBase>(m_widget)) {
        bool runOverlapTests = !frameView->host().useSlowRepaintsIfNotOverlapped();
        if (paintInfo.overlapTestRequests && runOverlapTests) {
            ASSERT(!paintInfo.overlapTestRequests->contains(this) || (paintInfo.overlapTestRequests->get(this) == protect(m_widget)->frameRect()));
            paintInfo.overlapTestRequests->set(this, protect(m_widget)->frameRect());
        }
        if (paintInfo.paintBehavior & PaintBehavior::DefaultAsynchronousImageDecode)
            frameView->setPaintBehavior(oldBehavior);
    }
}

void RenderWidget::paintImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    if (!shouldPaint(paintInfo, paintOffset))
        return;

    if (paintInfo.context().detectingContentfulPaint())
        return;

    LayoutPoint adjustedPaintOffset = paintOffset + location();

    if (hasVisibleBoxDecorations() && (paintInfo.phase == PaintPhase::Foreground || paintInfo.phase == PaintPhase::Selection))
        paintBoxDecorations(paintInfo, adjustedPaintOffset);

    if (paintInfo.phase == PaintPhase::Mask) {
        paintMask(paintInfo, adjustedPaintOffset);
        return;
    }

    if ((paintInfo.phase == PaintPhase::Outline || paintInfo.phase == PaintPhase::SelfOutline) && hasOutline())
        paintOutline(paintInfo, LayoutRect(adjustedPaintOffset, borderBoxSize()));

    // FIXME: Shouldn't check if the frame view needs layout during event region painting. This is a workaround
    // for the fact that non-composited frames depend on their enclosing compositing layer to perform an event
    // region update on their behalf. See <https://webkit.org/b/210311> for more details.
    RefPtr frameView = dynamicDowncast<LocalFrameViewBase>(m_widget.get());
    bool needsEventRegionContentPaint = paintInfo.phase == PaintPhase::EventRegion && frameView && !frameView->needsLayout();
    if (paintInfo.phase != PaintPhase::Foreground && !needsEventRegionContentPaint)
        return;

    if (style().border().hasBorderRadius()) {
        LayoutRect borderRect = LayoutRect(adjustedPaintOffset, borderBoxSize());

        if (borderRect.isEmpty())
            return;

        // Push a clip if we have a border radius, since we want to round the foreground content that gets painted.
        paintInfo.context().save();
        clipToContentBoxShape(paintInfo.context(), adjustedPaintOffset, protect(document())->deviceScaleFactor());
    }

    if (m_widget && !isSkippedContentRoot(*this))
        paintContents(paintInfo, paintOffset);

    if (style().border().hasBorderRadius())
        paintInfo.context().restore();

    if (paintInfo.phase == PaintPhase::EventRegion || paintInfo.phase == PaintPhase::Accessibility)
        return;

    // Paint a partially transparent wash over selected widgets.
    if (isSelected() && !protect(document())->printing()) {
        LayoutRect rect = localSelectionRect();
        rect.moveBy(adjustedPaintOffset);
        paintInfo.context().fillRect(snappedIntRect(rect), selectionBackgroundColor());
    }

    if (hasLayer() && layer()->canResize()) {
        ASSERT(layer()->scrollableArea());
        auto controlsRects = layer()->scrollableArea()->overflowControlsRects();
        layer()->scrollableArea()->paintResizer(paintInfo.context(), roundedIntPoint(adjustedPaintOffset), controlsRects.resizer, paintInfo.rect);
    }
}

} // namespace WebCore
