/*
 * Copyright (C) 1997 Martin Jones (mjones@kde.org)
 *           (C) 1997 Torben Weis (weis@kde.org)
 *           (C) 1998 Waldo Bastian (bastian@kde.org)
 *           (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 * Copyright (C) 2003-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2015 Google Inc. All rights reserved.
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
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

// RenderTableRow's paint half (G5 T): painting a row that has its own layer, and the outline and shadow
// of a row that the section paints. These are RenderTableRow member definitions moved here unchanged from
// rendering/RenderTableRow.cpp. paintImplementation is reached through IntegratedRenderTablePaint
// (paint/g5/t/RenderTablePaint.cpp); the other members keep their names.

#include "config.h"
#include "RenderTableRow.h"

#include "BackgroundPainter.h"
#include "Document.h"
#include "HTMLNames.h"
#include "HitTestResult.h"
#include "PaintInfo.h"
#include "PaintInfoInlines.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderLayoutState.h"
#include "RenderObjectInlines.h"
#include "RenderTableCell.h"
#include "RenderTreeBuilder.h"
#include "RenderView.h"
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

using namespace HTMLNames;

void RenderTableRow::paintOutlineForRowIfNeeded(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    PaintPhase paintPhase = paintInfo.phase;
    if ((paintPhase == PaintPhase::Outline || paintPhase == PaintPhase::SelfOutline) && style().usedVisibility() == Visibility::Visible) {
        auto adjustedPaintOffset = paintOffset + location();
        paintOutline(paintInfo, LayoutRect(adjustedPaintOffset, borderBoxSize()));
    }
}

void RenderTableRow::paintShadowForRowIfNeeded(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    if (paintInfo.phase != PaintPhase::BlockBackground && paintInfo.phase != PaintPhase::ChildBlockBackground)
        return;

    auto adjustedPaintOffset = paintOffset + location();
    LayoutRect rect(adjustedPaintOffset, borderBoxSize());
    adjustBorderBoxRectForPainting(rect);

    BackgroundPainter backgroundPainter { *this, paintInfo };
    backgroundPainter.paintBoxShadow(rect, style(), Style::ShadowStyle::Normal);
}

void RenderTableRow::paintImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    ASSERT(hasSelfPaintingLayer());

    auto adjustedPaintOffset = paintOffset + location();

    if (paintInfo.phase == PaintPhase::Accessibility) {
        if (auto* context = paintInfo.accessibilityRegionContext())
            context->takeBounds(*this, adjustedPaintOffset);
    }

    paintOutlineForRowIfNeeded(paintInfo, paintOffset);
    for (RenderTableCell* cell = firstCell(); cell; cell = cell->nextCell()) {
        // Paint the row background behind the cell.
        if (paintInfo.phase == PaintPhase::BlockBackground || paintInfo.phase == PaintPhase::ChildBlockBackground)
            cell->paintBackgroundsBehindCell(paintInfo, adjustedPaintOffset, this, paintOffset);
        if (!cell->hasSelfPaintingLayer())
            cell->paint(paintInfo, adjustedPaintOffset);
    }

    // When the row has a self-painting layer (position: relative), collapsed
    // borders must be painted here after cell backgrounds. Otherwise the cell
    // background (in this layer) covers the inner half of the border (painted
    // by the table's layer).
    if (CheckedPtr table = this->table(); table && table->collapseBorders() && paintInfo.phase == PaintPhase::ChildBlockBackgrounds)
        table->paintCollapsedBordersForRow(paintInfo, *this, adjustedPaintOffset);
}

} // namespace WebCore
