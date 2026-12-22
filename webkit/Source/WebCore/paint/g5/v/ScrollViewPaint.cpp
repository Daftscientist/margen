/*
 * Copyright (C) 2006-2024 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE. 
 */

// The drawing half of ScrollView and Scrollbar (their bodies moved out of platform/ScrollView.cpp and platform/Scrollbar.cpp),
// reached through ScrollPainter.

#include "config.h"
#include "ScrollPainter.h"

#include "AccessibilityRegionContext.h"
#include "GraphicsContext.h"
#include "GraphicsLayer.h"
#include "ImageAdapter.h"
#include "ScrollView.h"
#include "Scrollbar.h"
#include "ScrollbarInlines.h"
#include "ScrollbarTheme.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

void ScrollView::paintPanScrollIcon(GraphicsContext& context)
{
    static NeverDestroyed<Ref<Image>> panScrollIcon = ImageAdapter::loadPlatformResource("panIcon");
    IntPoint iconGCPoint = m_panScrollIconPoint;
    if (parent())
        iconGCPoint = protect(parent())->windowToContents(iconGCPoint);
    context.drawImage(panScrollIcon.get(), iconGCPoint);
}

void ScrollView::paintImplementation(GraphicsContext& context, const IntRect& rect, SecurityOriginPaintPolicy securityOriginPaintPolicy, RegionContext* regionContext)
{
    if (platformWidget()) {
        Widget::paint(context, rect);
        return;
    }

    if (context.paintingDisabled() && !context.performingPaintInvalidation() && !regionContext)
        return;

    IntRect documentDirtyRect = rect;
    if (!paintsEntireContents()) {
        IntRect visibleAreaWithoutScrollbars(locationOfContents(), visibleContentRect(LegacyIOSDocumentVisibleRect).size());
        documentDirtyRect.intersect(visibleAreaWithoutScrollbars);
    }

    if (!documentDirtyRect.isEmpty()) {
        GraphicsContextStateSaver stateSaver(context);

        IntPoint locationOfContents = this->locationOfContents();
        context.translate(locationOfContents.x(), locationOfContents.y());
        documentDirtyRect.moveBy(-locationOfContents);

        if (!paintsEntireContents()) {
            context.translate(-scrollX(), -scrollY());
            documentDirtyRect.moveBy(scrollPosition());

            context.clip(visibleContentRect(LegacyIOSDocumentVisibleRect));
        }

        paintContents(context, documentDirtyRect, securityOriginPaintPolicy, regionContext);
    }

#if HAVE(RUBBER_BANDING)
    if (!layerForOverhangAreas())
        calculateAndPaintOverhangAreas(context, rect);
#else
    calculateAndPaintOverhangAreas(context, rect);
#endif

    // Now paint the scrollbars.
    if (!m_scrollbarsSuppressed && (m_horizontalScrollbar || m_verticalScrollbar)) {
        GraphicsContextStateSaver stateSaver(context);
        IntRect scrollViewDirtyRect = rect;
        IntRect visibleAreaWithScrollbars(location(), unobscuredContentRectIncludingScrollbars().size());
        scrollViewDirtyRect.intersect(visibleAreaWithScrollbars);
        context.translate(x(), y());
        scrollViewDirtyRect.moveBy(-location());
        context.clip(IntRect(IntPoint(), visibleAreaWithScrollbars.size()));

        paintScrollbars(context, scrollViewDirtyRect);
    }

    // Paint the panScroll Icon
    if (m_drawPanScrollIcon)
        paintPanScrollIcon(context);

    if (auto* axRegionContext = dynamicDowncast<AccessibilityRegionContext>(regionContext))
        axRegionContext->onPaint(*this);
}

void Scrollbar::paintImplementation(GraphicsContext& context, const IntRect& damageRect)
{
    if (context.invalidatingControlTints() && isCustomScrollbar()) {
        styleChanged();
        return;
    }

    if (context.invalidatingControlTints() && theme().supportsControlTints()) {
        invalidate();
        return;
    }

    if (context.paintingDisabled() || !frameRect().intersects(damageRect))
        return;

    if (!theme().paint(*this, context, damageRect))
        Widget::paint(context, damageRect);
}

class IntegratedScrollPainter final : public ScrollPainter {
    void paintScrollView(ScrollView& view, GraphicsContext& context, const IntRect& dirtyRect, Widget::SecurityOriginPaintPolicy policy, RegionContext* regionContext) final
    {
        view.paintImplementation(context, dirtyRect, policy, regionContext);
    }

    void paintScrollbar(Scrollbar& scrollbar, GraphicsContext& context, const IntRect& damageRect) final
    {
        scrollbar.paintImplementation(context, damageRect);
    }

    void paintOverhangAreas(GraphicsContext& context, const IntRect& horizontalOverhangRect, const IntRect& verticalOverhangRect, const IntRect& dirtyRect) final
    {
        context.setFillColor(Color::white);
        if (!horizontalOverhangRect.isEmpty())
            context.fillRect(intersection(horizontalOverhangRect, dirtyRect));

        context.setFillColor(Color::white);
        if (!verticalOverhangRect.isEmpty())
            context.fillRect(intersection(verticalOverhangRect, dirtyRect));
    }

    void beginScrollbarOpacity(GraphicsContext& context, const IntRect& scrollbarRect, float opacity) final
    {
        context.save();
        context.clip(scrollbarRect);
        context.beginTransparencyLayer(opacity);
    }

    void endScrollbarOpacity(GraphicsContext& context) final
    {
        context.endTransparencyLayer();
        context.restore();
    }

    void paintScrollCornerBackground(GraphicsContext& context, const IntRect& cornerRect) final
    {
        context.fillRect(cornerRect, Color::white);
    }

    void positionScrollbarLayer(GraphicsLayer& layer, const IntRect& scrollbarRect) final
    {
        Ref graphicsLayer = layer;
        graphicsLayer->setPosition(scrollbarRect.location());

        if (scrollbarRect.size() == graphicsLayer->size())
            return;

        graphicsLayer->setSize(scrollbarRect.size());

        if (graphicsLayer->usesContentsLayer()) {
            graphicsLayer->setContentsRect(IntRect(0, 0, scrollbarRect.width(), scrollbarRect.height()));
            return;
        }

        graphicsLayer->setDrawsContent(true);
        graphicsLayer->setNeedsDisplay();
    }

    void positionScrollCornerLayer(GraphicsLayer& layer, const IntRect& cornerRect) final
    {
        Ref graphicsLayer = layer;
        graphicsLayer->setDrawsContent(!cornerRect.isEmpty());
        graphicsLayer->setPosition(cornerRect.location());
        if (cornerRect.size() != graphicsLayer->size())
            graphicsLayer->setNeedsDisplay();
        graphicsLayer->setSize(cornerRect.size());
    }

    void setScrollbarLayerNeedsDisplayInRect(GraphicsLayer& layer, const IntRect& rect) final
    {
        protect(layer)->setNeedsDisplayInRect(rect);
    }

    void setScrollbarLayerNeedsDisplay(GraphicsLayer& layer) final
    {
        Ref graphicsLayer = layer;
        graphicsLayer->setNeedsDisplay();
        graphicsLayer->setContentsNeedsDisplay();
    }

    void setScrollCornerLayerNeedsDisplay(GraphicsLayer& layer) final
    {
        Ref { layer }->setNeedsDisplay();
    }
};

void installScrollPainter()
{
    static NeverDestroyed<IntegratedScrollPainter> painter;
    ScrollPainter::install(painter.get());
}

} // namespace WebCore
