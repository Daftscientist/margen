// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/IntRect.h>
#include <WebCore/ScrollTypes.h>
#include <WebCore/Widget.h>

namespace WebCore {

class GraphicsContext;
class GraphicsLayer;
class RegionContext;
class ScrollView;
class Scrollbar;

// The drawing of scroll views and scrollbars, and their use of compositing layers. The scroll model (ScrollView, Scrollbar,
// ScrollableArea) keeps positions and sizes and asks the painter to draw; the paint stage installs its painter with the frame
// view's paint family (paint/g5/v/ScrollViewPaint.cpp). A process that never paints installs none: painting is then a
// no-op, and no layer can exist.
class ScrollPainter {
public:
    virtual ~ScrollPainter() = default;

    virtual void paintScrollView(ScrollView&, GraphicsContext&, const IntRect& dirtyRect, Widget::SecurityOriginPaintPolicy, RegionContext*) = 0;
    virtual void paintScrollbar(Scrollbar&, GraphicsContext&, const IntRect& damageRect) = 0;
    virtual void paintOverhangAreas(GraphicsContext&, const IntRect& horizontalOverhangRect, const IntRect& verticalOverhangRect, const IntRect& dirtyRect) = 0;
    virtual void paintScrollCornerBackground(GraphicsContext&, const IntRect& cornerRect) = 0;

    // A scrollbar with its own opacity (::-webkit-scrollbar) is drawn between these two.
    virtual void beginScrollbarOpacity(GraphicsContext&, const IntRect& scrollbarRect, float opacity) = 0;
    virtual void endScrollbarOpacity(GraphicsContext&) = 0;

    // Moves and sizes the layer to the scrollbar or the corner it draws.
    virtual void positionScrollbarLayer(GraphicsLayer&, const IntRect& scrollbarRect) = 0;
    virtual void positionScrollCornerLayer(GraphicsLayer&, const IntRect& cornerRect) = 0;
    virtual void setScrollbarLayerNeedsDisplay(GraphicsLayer&) = 0;
    virtual void setScrollbarLayerNeedsDisplayInRect(GraphicsLayer&, const IntRect&) = 0;
    virtual void setScrollCornerLayerNeedsDisplay(GraphicsLayer&) = 0;

    // The painter lives as long as the process.
    static void install(ScrollPainter&);
    static ScrollPainter* installed();
};

} // namespace WebCore
