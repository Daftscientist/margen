/*
 * Copyright (C) 1997 Martin Jones (mjones@kde.org)
 *           (C) 1997 Torben Weis (weis@kde.org)
 *           (C) 1998 Waldo Bastian (bastian@kde.org)
 *           (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 * Copyright (C) 2003-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2016-2017 Google Inc. All rights reserved.
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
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

// RenderTableCell's paint half (G5 T): the cell's paint entry, drawing its collapsed borders, the
// backgrounds behind it (column group, column, row group, row, cell), its box decorations and mask. These
// are RenderTableCell member definitions moved here unchanged from rendering/RenderTableCell.cpp, which
// keeps the collapsed border values these read. The members RenderTableCell.cpp forwards are defined here
// as RenderTableCell::<name>Implementation and reached through IntegratedRenderTablePaint
// (paint/g5/t/RenderTablePaint.cpp); the ones only paint code calls keep their names.

#include "config.h"
#include "RenderTableCell.h"

#include "BackgroundPainter.h"
#include "BorderPainter.h"
#include "CollapsedBorderValue.h"
#include "ElementInlines.h"
#include "FloatQuad.h"
#include "GraphicsContext.h"
#include "HTMLNames.h"
#include "HTMLTableCellElement.h"
#include "HTMLTableRowElement.h"
#include "LayoutScope.h"
#include "PaintInfo.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderObjectInlines.h"
#include "RenderTableCellInlines.h"
#include "RenderTableCol.h"
#include "RenderTableInlines.h"
#include "RenderTheme.h"
#include "RenderView.h"
#include "Settings.h"
#include "StyleBoxShadow.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleProperties.h"
#include "TransformState.h"
#include <ranges>
#include <wtf/SetForScope.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>

#if ENABLE(MATHML)
#include "MathMLNames.h"
#endif

namespace WebCore {

using namespace HTMLNames;

void RenderTableCell::paintImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    ASSERT(paintInfo.phase != PaintPhase::CollapsedTableBorders);
    RenderBlockFlow::paint(paintInfo, paintOffset);
}

struct CollapsedBorder {
    CollapsedBorderValue borderValue;
    BoxSide side;
    bool shouldPaint;
    LayoutUnit x1;
    LayoutUnit y1;
    LayoutUnit x2;
    LayoutUnit y2;
    BorderStyle style;
};

class CollapsedBorders {
public:
    CollapsedBorders()
        : m_count(0)
    {
    }
    
    void NODELETE addBorder(const CollapsedBorderValue& borderValue, BoxSide borderSide, bool shouldPaint,
        LayoutUnit x1, LayoutUnit y1, LayoutUnit x2, LayoutUnit y2, BorderStyle borderStyle)
    {
        if (borderValue.exists() && shouldPaint) {
            m_borders[m_count].borderValue = borderValue;
            m_borders[m_count].side = borderSide;
            m_borders[m_count].shouldPaint = shouldPaint;
            m_borders[m_count].x1 = x1;
            m_borders[m_count].x2 = x2;
            m_borders[m_count].y1 = y1;
            m_borders[m_count].y2 = y2;
            m_borders[m_count].style = borderStyle;
            m_count++;
        }
    }

    CollapsedBorder* NODELETE nextBorder()
    {
        for (unsigned i = 0; i < m_count; i++) {
            if (m_borders[i].borderValue.exists() && m_borders[i].shouldPaint) {
                m_borders[i].shouldPaint = false;
                return &m_borders[i];
            }
        }
        
        return 0;
    }
    
    std::array<CollapsedBorder, 4> m_borders;
    unsigned m_count;
};

void RenderTableCell::paintCollapsedBorders(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    ASSERT(paintInfo.phase == PaintPhase::CollapsedTableBorders);

    if (!paintInfo.shouldPaintWithinRoot(*this) || style().usedVisibility() != Visibility::Visible)
        return;

    LayoutRect localRepaintRect = paintInfo.rect;
    LayoutRect paintRect = LayoutRect(paintOffset + location(), borderBoxSize());
    if (paintRect.y() - table()->outerBorderTop() >= localRepaintRect.maxY())
        return;

    if (paintRect.maxY() + table()->outerBorderBottom() <= localRepaintRect.y())
        return;

    GraphicsContext& graphicsContext = paintInfo.context();
    if (!table()->currentBorderValue() || graphicsContext.paintingDisabled())
        return;

    WritingMode writingMode = tableWritingMode();
    CollapsedBorderValue leftVal = cachedCollapsedLeftBorder(writingMode);
    CollapsedBorderValue rightVal = cachedCollapsedRightBorder(writingMode);
    CollapsedBorderValue topVal = cachedCollapsedTopBorder(writingMode);
    CollapsedBorderValue bottomVal = cachedCollapsedBottomBorder(writingMode);

    // Adjust our x/y/width/height so that we paint the collapsed borders at the correct location.
    LayoutUnit topWidth = topVal.width();
    LayoutUnit bottomWidth = bottomVal.width();
    LayoutUnit leftWidth = leftVal.width();
    LayoutUnit rightWidth = rightVal.width();

    float deviceScaleFactor = protect(document())->deviceScaleFactor();
    LayoutUnit leftHalfCollapsedBorder = CollapsedBorderValue::adjustedCollapsedBorderWidth(leftWidth , deviceScaleFactor, false);
    LayoutUnit topHalfCollapsedBorder = CollapsedBorderValue::adjustedCollapsedBorderWidth(topWidth, deviceScaleFactor, false);
    LayoutUnit rightHalfCollapsedBorder = CollapsedBorderValue::adjustedCollapsedBorderWidth(rightWidth, deviceScaleFactor, true);
    LayoutUnit bottomHalfCollapsedBorder = CollapsedBorderValue::adjustedCollapsedBorderWidth(bottomWidth, deviceScaleFactor, true);
    
    LayoutRect borderRect = LayoutRect(paintRect.x() - leftHalfCollapsedBorder,
        paintRect.y() - topHalfCollapsedBorder,
        paintRect.width() + leftHalfCollapsedBorder + rightHalfCollapsedBorder,
        paintRect.height() + topHalfCollapsedBorder + bottomHalfCollapsedBorder);

    BorderStyle topStyle = collapsedBorderStyle(topVal.style());
    BorderStyle bottomStyle = collapsedBorderStyle(bottomVal.style());
    BorderStyle leftStyle = collapsedBorderStyle(leftVal.style());
    BorderStyle rightStyle = collapsedBorderStyle(rightVal.style());
    
    bool renderTop = topStyle > BorderStyle::Hidden && !topVal.isTransparent() && floorToDevicePixel(topWidth, deviceScaleFactor);
    bool renderBottom = bottomStyle > BorderStyle::Hidden && !bottomVal.isTransparent() && floorToDevicePixel(bottomWidth, deviceScaleFactor);
    bool renderLeft = leftStyle > BorderStyle::Hidden && !leftVal.isTransparent() && floorToDevicePixel(leftWidth, deviceScaleFactor);
    bool renderRight = rightStyle > BorderStyle::Hidden && !rightVal.isTransparent() && floorToDevicePixel(rightWidth, deviceScaleFactor);

    // We never paint diagonals at the joins.  We simply let the border with the highest
    // precedence paint on top of borders with lower precedence.  
    CollapsedBorders borders;
    borders.addBorder(topVal, BoxSide::Top, renderTop, borderRect.x(), borderRect.y(), borderRect.maxX(), borderRect.y() + topWidth, topStyle);
    borders.addBorder(bottomVal, BoxSide::Bottom, renderBottom, borderRect.x(), borderRect.maxY() - bottomWidth, borderRect.maxX(), borderRect.maxY(), bottomStyle);
    borders.addBorder(leftVal, BoxSide::Left, renderLeft, borderRect.x(), borderRect.y(), borderRect.x() + leftWidth, borderRect.maxY(), leftStyle);
    borders.addBorder(rightVal, BoxSide::Right, renderRight, borderRect.maxX() - rightWidth, borderRect.y(), borderRect.maxX(), borderRect.maxY(), rightStyle);

    bool antialias = BorderPainter::shouldAntialiasLines(graphicsContext);
    
    for (CollapsedBorder* border = borders.nextBorder(); border; border = borders.nextBorder()) {
        if (border->borderValue.isSameIgnoringColor(*table()->currentBorderValue()))
            BorderPainter::drawLineForBoxSide(graphicsContext, protect(document()), LayoutRect(LayoutPoint(border->x1, border->y1), LayoutPoint(border->x2, border->y2)), border->side,
                border->borderValue.color(), border->style, 0, 0, antialias);
    }
}

static LayoutRect NODELETE backgroundRectForRow(const RenderBox& tableRow, const RenderTable& table)
{
    LayoutRect rect = tableRow.borderBoxRectInContainer();
    if (!table.collapseBorders()) {
        // Row border boxes include unwanted hSpacing on both inline ends.
        auto hSpacing = table.hBorderSpacing();
        LayoutUnit vSpacing = 0_lu;
        if (table.writingMode().isHorizontal())
            rect.contract({ vSpacing, hSpacing, vSpacing, hSpacing });
        else
            rect.contract({ hSpacing, vSpacing, hSpacing, vSpacing });
    }
    return rect;
}

static LayoutRect NODELETE backgroundRectForSection(const RenderTableSection& tableSection, const RenderTable& table)
{
    LayoutRect rect = { { }, tableSection.borderBoxSize() };
    if (!table.collapseBorders()) {
        auto hSpacing = table.hBorderSpacing();
        auto vSpacing = table.vBorderSpacing();
        // All sections' size()s include unwanted vSpacing at the block-end
        // position. The first section's size() includes additional unwanted
        // vSpacing at the block-start position. All sections' size()s include
        // unwanted hSpacing on both inline ends.
        auto beforeBlockSpacing = &tableSection == table.topSection() ? vSpacing : 0_lu;
        if (table.writingMode().isHorizontal())
            rect.contract({ beforeBlockSpacing, hSpacing, vSpacing, hSpacing });
        else if (table.writingMode().isBlockFlipped())
            rect.contract({ hSpacing, beforeBlockSpacing, hSpacing, vSpacing });
        else
            rect.contract({ hSpacing, vSpacing, hSpacing, beforeBlockSpacing });
    }
    return rect;
}

void RenderTableCell::paintBackgroundsBehindCell(PaintInfo& paintInfo, LayoutPoint paintOffset, RenderBox* backgroundObject, LayoutPoint backgroundPaintOffset)
{
    ASSERT(backgroundObject);

    if (!paintInfo.shouldPaintWithinRoot(*this))
        return;

    if (style().usedVisibility() != Visibility::Visible)
        return;

    RenderTable* tableElt = table();
    if (!tableElt->collapseBorders() && style().emptyCells() == EmptyCell::Hide && !firstChild())
        return;

    const auto& style = backgroundObject->style();
    auto& bgLayers = style.backgroundLayers();

    auto color = style.visitedDependentBackgroundColor();
    if (!Style::hasImageInAnyLayer(bgLayers) && !color.isVisible())
        return;

    Style::ColorResolver colorResolver { style };
    color = colorResolver.colorApplyingColorFilter(color);

    LayoutPoint adjustedPaintOffset = paintOffset;
    if (backgroundObject != this)
        adjustedPaintOffset.moveBy(location());

    // Background images attached to the row or row group must span the row
    // or row group. Draw them at the backgroundObject's dimensions, but
    // clipped to this cell.
    // FIXME: This should also apply to columns and column groups.
    bool paintBackgroundObject = backgroundObject != this && Style::hasImageInAnyLayer(bgLayers) && !is<RenderTableCol>(backgroundObject);
    // We have to clip here because the background would paint
    // on top of the borders otherwise. This only matters for cells and rows.
    bool shouldClip = paintBackgroundObject || (backgroundObject->hasLayer() && (backgroundObject == this || backgroundObject == parent()) && tableElt->collapseBorders());
    GraphicsContextStateSaver stateSaver(paintInfo.context(), shouldClip);
    if (paintBackgroundObject)
        paintInfo.context().clip({ adjustedPaintOffset, borderBoxSize() });
    else if (shouldClip) {
        LayoutRect clipRect(adjustedPaintOffset.x() + borderLeft(), adjustedPaintOffset.y() + borderTop(),
            borderBoxWidth() - borderLeft() - borderRight(), borderBoxHeight() - borderTop() - borderBottom());
        paintInfo.context().clip(clipRect);
    }
    LayoutRect fillRect;
    if (paintBackgroundObject) {
        if (auto* tableSectionRenderer = dynamicDowncast<RenderTableSection>(backgroundObject))
            fillRect = backgroundRectForSection(*tableSectionRenderer, *tableElt);
        else
            fillRect = backgroundRectForRow(*backgroundObject, *tableElt);
        fillRect.moveBy(backgroundPaintOffset);
    } else
        fillRect = LayoutRect { adjustedPaintOffset, borderBoxSize() };

    // When painting a cell's own background with collapsed borders, inset the
    // fill rect at the table's outer edges to match this cell's collapsed
    // border extent. The cell's allocated width includes space for the maximum
    // collapsed border inner halves across all cells in the same column. If
    // this cell has narrower borders at the table edge, its background should
    // not paint into that extra space. Interior column edges are not adjusted
    // so that cell backgrounds remain continuous across the row.
    if (backgroundObject == this && tableElt->collapseBorders()) {
        bool isFirstColumn = !tableElt->colToEffCol(col());
        bool isLastColumn = tableElt->colToEffCol(col() + colSpan() - 1) == tableElt->numEffCols() - 1;

        LayoutUnit leftInset;
        LayoutUnit rightInset;

        if (isFirstColumn || isLastColumn) {
            LayoutUnit cellLeftHalf = isFirstColumn ? borderHalfLeft(false) : 0_lu;
            LayoutUnit cellRightHalf = isLastColumn ? borderHalfRight(false) : 0_lu;
            LayoutUnit maxLeftHalf = cellLeftHalf;
            LayoutUnit maxRightHalf = cellRightHalf;

            for (auto* cell = tableElt->cellAbove(this); cell; cell = tableElt->cellAbove(cell)) {
                if (isFirstColumn)
                    maxLeftHalf = std::max(maxLeftHalf, cell->borderHalfLeft(false));
                if (isLastColumn)
                    maxRightHalf = std::max(maxRightHalf, cell->borderHalfRight(false));
            }
            for (auto* cell = tableElt->cellBelow(this); cell; cell = tableElt->cellBelow(cell)) {
                if (isFirstColumn)
                    maxLeftHalf = std::max(maxLeftHalf, cell->borderHalfLeft(false));
                if (isLastColumn)
                    maxRightHalf = std::max(maxRightHalf, cell->borderHalfRight(false));
            }

            leftInset = maxLeftHalf - cellLeftHalf;
            rightInset = maxRightHalf - cellRightHalf;
        }

        if (leftInset || rightInset) {
            fillRect.shiftXEdgeBy(leftInset);
            fillRect.shiftMaxXEdgeBy(-rightInset);
        }
    }

    auto compositeOp = protect(document())->compositeOperatorForBackgroundColor(color, *this);

    BackgroundPainter painter { *this, paintInfo };

    bool hasBackgroundClipText = false;
    for (auto& backgroundLayer : style.backgroundLayers().usedValues()) {
        if (backgroundLayer.clip() == FillBox::Text || backgroundLayer.clip() == FillBox::BorderAreaText)
            hasBackgroundClipText = true;
    }

    if (backgroundObject != this && !hasBackgroundClipText) {
        painter.setOverrideClip(FillBox::BorderBox);
        painter.setOverrideOrigin(FillBox::BorderBox);
    }
    painter.paintFillLayers(color, bgLayers, style.usedZoomForLength(), fillRect, BleedAvoidance::None, compositeOp, backgroundObject);
}

void RenderTableCell::paintBoxDecorationsImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    if (!paintInfo.shouldPaintWithinRoot(*this))
        return;

    RenderTable* table = this->table();
    if (!table->collapseBorders() && style().emptyCells() == EmptyCell::Hide && !firstChild())
        return;

    LayoutRect paintRect = LayoutRect(paintOffset, borderBoxSize());
    adjustBorderBoxRectForPainting(paintRect);

    BackgroundPainter backgroundPainter { *this, paintInfo };
    backgroundPainter.paintBoxShadow(paintRect, style(), Style::ShadowStyle::Normal);

    // Paint our cell background.
    paintBackgroundsBehindCell(paintInfo, paintOffset, this, paintOffset);

    // For collapsed borders, we expand from inner edge to outer edge for inset shadow painting.
    LayoutRect insetShadowRect = paintRect;
    if (table->collapseBorders())
        insetShadowRect.expand(RectEdges<LayoutUnit> { borderTop(), borderRight(), borderBottom(), borderLeft() });

    backgroundPainter.paintBoxShadow(insetShadowRect, style(), Style::ShadowStyle::Inset);

    if (!style().border().hasBorder() || table->collapseBorders())
        return;

    BorderPainter borderPainter { *this, paintInfo };
    borderPainter.paintBorder(paintRect, style());
}

void RenderTableCell::paintMaskImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    if (style().usedVisibility() != Visibility::Visible || paintInfo.phase != PaintPhase::Mask)
        return;

    RenderTable* tableElt = table();
    if (!tableElt->collapseBorders() && style().emptyCells() == EmptyCell::Hide && !firstChild())
        return;
   
    LayoutRect paintRect = LayoutRect(paintOffset, borderBoxSize());
    adjustBorderBoxRectForPainting(paintRect);

    paintMaskImages(paintInfo, paintRect);
}

} // namespace WebCore
