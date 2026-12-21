/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 * Copyright (C) 2003-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2006 Andrew Wellington (proton@wiretapped.net)
 * Copyright (C) 2010 Daniel Bates (dbates@intudata.com)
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

// RenderListMarker's paint half (G5 C1): a marker draws generated content as an atomic inline, or its image,
// bullet shape, disclosure triangle or text, with the selection behind it. These are RenderListMarker member
// definitions moved here unchanged from rendering/RenderListMarker.cpp, which forwards paint() to them
// through IntegratedNativeControlPaint (paint/g5/c/NativeControlPaintFamily.cpp), where it is
// RenderListMarker::paintImplementation. The other members are called only from there and keep their names.

#include "config.h"
#include "StyleImageRenderer.h"
#include "RenderListMarker.h"

#include "CSSCounterStyleDescriptors.h"
#include "CSSCounterStyleRegistry.h"
#include "CSSFontSelector.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "FontCascade.h"
#include "FontCascadeInlines.h"
#include "FontCascadeDescription.h"
#include "GraphicsContext.h"
#include "PaintInfoInlines.h"
#include "RenderBlockFlow.h"
#include "RenderBlockInlines.h"
#include "RenderBoxInlines.h"
#include "RenderLayer.h"
#include "RenderListItem.h"
#include "RenderMultiColumnFlow.h"
#include "RenderMultiColumnSpannerPlaceholder.h"
#include "RenderObjectInlines.h"
#include "RenderView.h"
#include "Settings.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleContent.h"
#include "StyleListStyleType.h"
#include "StyleScope.h"
#include "TextUtil.h"
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/MakeString.h>
#include <wtf/unicode/CharacterNames.h>
#include <WebCore/NativeControlStageClients.h>
#include <WebCore/RenderListMarkerText.h>

namespace WebCore {

void RenderListMarker::paintDisclosureMarker(GraphicsContext& context, const FloatRect& markerRect)
{
    auto systemUIFontCascade = disclosureMarkerFontCascade(style(), protect(document()));
    auto textOrigin = FloatPoint { markerRect.x(), markerRect.y() + systemUIFontCascade.metricsOfPrimaryFont().ascent() };
    textOrigin = roundPointToDevicePixels(LayoutPoint(textOrigin), protect(document())->deviceScaleFactor(), writingMode().isLogicalLeftInlineStart());
    context.drawText(systemUIFontCascade, textRunForContent(m_textContent, style()), textOrigin);
}

void RenderListMarker::paintImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    if (style().usedVisibility() != Visibility::Visible)
        return;

    LayoutPoint boxOrigin(paintOffset + location());
    LayoutRect overflowRect(visualOverflowRect());
    overflowRect.moveBy(boxOrigin);
    if (!paintInfo.rect.intersects(overflowRect))
        return;

    if (CheckedPtr container = contentContainer()) {
        if (paintInfo.phase == PaintPhase::Accessibility) {
            paintInfo.accessibilityRegionContext()->takeBounds(*this, LayoutRect(boxOrigin, borderBoxSize()));
            return;
        }

        if (paintInfo.phase == PaintPhase::Foreground && selectionState() != HighlightState::None) {
            LayoutRect selectionRect = localSelectionRect();
            selectionRect.moveBy(boxOrigin);
            paintInfo.context().fillRect(snappedIntRect(selectionRect), m_listItem->selectionBackgroundColor());
        }

        // Paint the generated-content subtree as an atomic inline: paintAsInlineBlock fans out all
        // sub-phases for Foreground and forwards Selection/EventRegion/TextClip to the child's paint().
        container->paintAsInlineBlock(paintInfo, boxOrigin);
        return;
    }

    // The bespoke bullet/text/image painting below only applies to the foreground and accessibility phases.
    if (paintInfo.phase != PaintPhase::Foreground && paintInfo.phase != PaintPhase::Accessibility)
        return;

    LayoutRect box(boxOrigin, borderBoxSize());

    auto markerRect = relativeMarkerRect();
    markerRect.moveBy(boxOrigin);

    if (paintInfo.phase == PaintPhase::Accessibility) {
        paintInfo.accessibilityRegionContext()->takeBounds(*this, markerRect);
        return;
    }

    if (markerRect.isEmpty())
        return;

    GraphicsContext& context = paintInfo.context();

    if (isImage()) {
        if (RefPtr markerImage = StyleImageRenderer(*protect(m_image)).image(this, markerRect.size(), context))
            context.drawImage(*markerImage, markerRect, { imageOrientation() });
        if (selectionState() != HighlightState::None) {
            LayoutRect selectionRect = localSelectionRect();
            selectionRect.moveBy(boxOrigin);
            context.fillRect(snappedIntRect(selectionRect), m_listItem->selectionBackgroundColor());
        }
        return;
    }

    if (selectionState() != HighlightState::None) {
        LayoutRect selectionRect = localSelectionRect();
        selectionRect.moveBy(boxOrigin);
        context.fillRect(snappedIntRect(selectionRect), m_listItem->selectionBackgroundColor());
    }

    auto color = style().visitedDependentTextFillColorApplyingColorFilter();
    context.setStrokeColor(color);
    context.setStrokeStyle(StrokeStyle::SolidStroke);
    context.setStrokeThickness(1.0f);
    context.setFillColor(color);

    auto listStyleType = style().listStyleType();
    if (listStyleType.isDisc()) {
        context.fillEllipse(markerRect);
        return;
    }
    if (listStyleType.isCircle()) {
        context.strokeEllipse(markerRect);
        return;
    }
    if (listStyleType.isSquare()) {
        context.fillRect(markerRect);
        return;
    }

    if (m_textContent.isEmpty())
        return;

    GraphicsContextStateSaver stateSaver(context, false);
    if (!writingMode().isHorizontal()) {
        markerRect.moveBy(-boxOrigin);
        markerRect = markerRect.transposedRect();
        markerRect.moveBy(FloatPoint(box.x(), box.y() - logicalHeight()));
        stateSaver.save();
        context.translate(markerRect.x(), markerRect.maxY());
        context.rotate(static_cast<float>(deg2rad(90.)));
        context.translate(-markerRect.x(), -markerRect.maxY());
    }

    if (isDisclosureMarker()) {
        paintDisclosureMarker(context, markerRect);
        return;
    }

    auto textOrigin = FloatPoint { markerRect.x(), markerRect.y() + style().fontCascade().metricsOfPrimaryFont().ascent() };
    textOrigin = roundPointToDevicePixels(LayoutPoint(textOrigin), protect(document())->deviceScaleFactor(), writingMode().isLogicalLeftInlineStart());
    context.drawText(style().fontCascade(), textRunForContent(m_textContent, style()), textOrigin);
}

FloatRect RenderListMarker::relativeMarkerRect()
{
    if (isImage())
        return { 0.f, 0.f, StyleImageRenderer(*protect(m_image)).imageSize(this, style().usedZoom()).width(), StyleImageRenderer(*protect(m_image)).imageSize(this, style().usedZoom()).height() };

    FloatRect relativeRect;
    if (widthUsesMetricsOfPrimaryFont()) {
        auto& fontMetrics = style().metricsOfPrimaryFont();
        auto ascent = fontMetrics.ascent();
        auto bulletWidth = (ascent * 2 / 3 + 1) / 2;
        relativeRect = { 1, 3 * (ascent - ascent * 2 / 3) / 2, bulletWidth, bulletWidth };
    } else {
        if (m_textContent.isEmpty())
            return { };

        // Use system-ui font for disclosure triangles
        if (isDisclosureMarker()) {
            auto systemUIFontCascade = disclosureMarkerFontCascade(style(), protect(document()));
            auto& fontMetrics = style().metricsOfPrimaryFont();
            auto& systemUIFontMetrics = systemUIFontCascade.metricsOfPrimaryFont();
            auto width = systemUIFontCascade.width(textRunForContent(m_textContent, style()));
            auto height = systemUIFontMetrics.height();
            // Center vertically within the original font metrics
            auto yOffset = (fontMetrics.height() - height) / 2.0f;
            relativeRect = { 0.f, yOffset, width, height };
        } else {
            auto& font = style().fontCascade();
            relativeRect = { 0.f, 0.f, font.width(textRunForContent(m_textContent, style())), font.metricsOfPrimaryFont().height() };
        }
    }

    if (!writingMode().isHorizontal()) {
        relativeRect = relativeRect.transposedRect();
        relativeRect.setX(borderBoxWidth() - relativeRect.x() - relativeRect.width());
    }

    return relativeRect;
}

} // namespace WebCore
