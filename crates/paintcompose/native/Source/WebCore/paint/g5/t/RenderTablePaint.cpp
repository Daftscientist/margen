/*
 * Copyright (C) 1997 Martin Jones (mjones@kde.org)
 *           (C) 1997 Torben Weis (weis@kde.org)
 *           (C) 1998 Waldo Bastian (bastian@kde.org)
 *           (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 * Copyright (C) 2003-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2014-2019 Google Inc. All rights reserved.
 * Copyright (C) 2006 Alexey Proskuryakov (ap@nypop.com)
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

// RenderTable's paint half (G5 T): the table's paint entry points, its box decorations and mask, the
// passes that draw the collapsed borders (for the whole table and for a row that paints itself) and the
// border box used for painting, which leaves out the captions. These are RenderTable member definitions
// moved here unchanged from rendering/RenderTable.cpp. The members RenderTable.cpp forwards are defined
// here as RenderTable::<name>Implementation; the ones only the paint half calls keep their names. The
// integrated paint family of the four table renderers (IntegratedRenderTablePaint) is at the end of this file.

#include "config.h"
#include "RenderTable.h"

#include "AutoTableLayout.h"
#include "BackgroundPainter.h"
#include "BorderPainter.h"
#include "BorderShape.h"
#include "CollapsedBorderValue.h"
#include "Document.h"
#include "FixedTableLayout.h"
#include "HitTestResult.h"
#include "HTMLNames.h"
#include "HTMLTableElement.h"
#include "InlineIteratorInlineBox.h"
#include "LayoutRepainter.h"
#include "LocalFrameViewBase.h"
#include "PaintInfoInlines.h"
#include "RenderBlockFlow.h"
#include "RenderBlockInlines.h"
#include "RenderBoxInlines.h"
#include "RenderChildIterator.h"
#include "RenderDescendantIterator.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderIterator.h"
#include "RenderLayer.h"
#include "RenderLayoutState.h"
#include "RenderObjectInlines.h"
#include "RenderTableCaption.h"
#include "RenderTableCellInlines.h"
#include "RenderTableCol.h"
#include "RenderTableInlines.h"
#include "RenderTableRowInlines.h"
#include "RenderTableSectionInlines.h"
#include "RenderTreeBuilder.h"
#include "RenderView.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StylePrimitiveNumericTypes+EvaluationMinimum.h"
#include "StyleSizing.h"
#include <WebCore/RenderTableStageClients.h>
#include <wtf/SetForScope.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

using namespace HTMLNames;

void RenderTable::paintImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    auto isSkippedContent = [&] {
        if (style().usedContentVisibility() == ContentVisibility::Visible)
            return false;
        // FIXME: Tables can never be skipped content roots. If a table is _inside_ a skipped subtree, we should have bailed out at the skipped root ancestor.
        if (auto* containingBlock = this->containingBlock(); containingBlock && containingBlock->isAnonymousBlock() && !containingBlock->style().isSkippedRootOrSkippedContent())
            return true;
        return false;
    };
    if (isSkippedContent())
        return;

    LayoutPoint adjustedPaintOffset = paintOffset + location();

    PaintPhase paintPhase = paintInfo.phase;

    if (!isDocumentElementRenderer()) {
        LayoutRect overflowBox = visualOverflowRect();
        flipForWritingMode(overflowBox);
        overflowBox.moveBy(adjustedPaintOffset);
        if (!overflowBox.intersects(paintInfo.rect))
            return;
    }

    bool pushedClip = pushContentsClip(paintInfo, adjustedPaintOffset);
    paintObject(paintInfo, adjustedPaintOffset);
    if (pushedClip)
        popContentsClip(paintInfo, paintPhase, adjustedPaintOffset);
}

void RenderTable::paintObjectImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    PaintPhase paintPhase = paintInfo.phase;
    if ((paintPhase == PaintPhase::BlockBackground || paintPhase == PaintPhase::ChildBlockBackground) && hasVisibleBoxDecorations() && style().usedVisibility() == Visibility::Visible)
        paintBoxDecorations(paintInfo, paintOffset);

    if (paintPhase == PaintPhase::Mask) {
        paintMask(paintInfo, paintOffset);
        return;
    }

    if (paintPhase == PaintPhase::Accessibility)
        paintInfo.accessibilityRegionContext()->takeBounds(*this, paintOffset);

    // We're done.  We don't bother painting any children.
    if (paintPhase == PaintPhase::BlockBackground)
        return;
    
    // We don't paint our own background, but we do let the kids paint their backgrounds.
    if (paintPhase == PaintPhase::ChildBlockBackgrounds)
        paintPhase = PaintPhase::ChildBlockBackground;

    PaintInfo info(paintInfo);
    info.phase = paintPhase;
    info.updateSubtreePaintRootForChildren(this);

    for (auto& box : childrenOfType<RenderBox>(*this)) {
        if (!box.hasSelfPaintingLayer() && (box.isRenderTableSection() || box.isRenderTableCaption())) {
            LayoutPoint childPoint = flipForWritingModeForChild(box, paintOffset);
            box.paint(info, childPoint);
        }
    }
    
    if (collapseBorders() && paintPhase == PaintPhase::ChildBlockBackground && style().usedVisibility() == Visibility::Visible) {
        recalcCollapsedBorders();
        // Using our cached sorted styles, we then do individual passes,
        // painting each style of border from lowest precedence to highest precedence.
        info.phase = PaintPhase::CollapsedTableBorders;
        size_t count = m_collapsedBorders.size();
        for (size_t i = 0; i < count; ++i) {
            m_currentBorder = &m_collapsedBorders[i];
            for (RenderTableSection* section = bottomSection(); section; section = sectionAbove(section)) {
                LayoutPoint childPoint = flipForWritingModeForChild(*section, paintOffset);
                section->paint(info, childPoint);
            }
        }
        m_currentBorder = nullptr;
    }

    // Paint outline.
    if ((paintPhase == PaintPhase::Outline || paintPhase == PaintPhase::SelfOutline) && hasOutline() && style().usedVisibility() == Visibility::Visible)
        paintOutline(paintInfo, LayoutRect(paintOffset, borderBoxSize()));
}

void RenderTable::paintCollapsedBordersForRow(PaintInfo& paintInfo, RenderTableRow& row, const LayoutPoint& paintOffset)
{
    ASSERT(collapseBorders());
    recalcCollapsedBorders();

    PaintInfo borderPaintInfo(paintInfo);
    borderPaintInfo.phase = PaintPhase::CollapsedTableBorders;

    for (size_t i = 0; i < m_collapsedBorders.size(); ++i) {
        m_currentBorder = &m_collapsedBorders[i];
        for (CheckedPtr cell = row.firstCell(); cell; cell = cell->nextCell()) {
            if (!cell->hasSelfPaintingLayer()) {
                auto cellPoint = row.flipForWritingModeForChild(*cell, paintOffset);
                cell->paintCollapsedBorders(borderPaintInfo, cellPoint);
            }
        }
    }
    m_currentBorder = nullptr;
}

void RenderTable::adjustBorderBoxRectForPaintingImplementation(LayoutRect& rect)
{
    for (auto& caption : m_captions) {
        LayoutUnit captionLogicalHeight = caption->logicalHeight() + caption->marginBefore() + caption->marginAfter();
        bool captionIsBefore = (caption->style().captionSide() != CaptionSide::Bottom) ^ writingMode().isBlockFlipped();
        if (writingMode().isHorizontal()) {
            rect.setHeight(rect.height() - captionLogicalHeight);
            if (captionIsBefore)
                rect.move(0_lu, captionLogicalHeight);
        } else {
            rect.setWidth(rect.width() - captionLogicalHeight);
            if (captionIsBefore)
                rect.move(captionLogicalHeight, 0_lu);
        }
    }
    
    RenderBlock::adjustBorderBoxRectForPainting(rect);
}

void RenderTable::paintBoxDecorationsImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    if (!paintInfo.shouldPaintWithinRoot(*this))
        return;

    LayoutRect rect(paintOffset, borderBoxSize());
    adjustBorderBoxRectForPainting(rect);

    BackgroundPainter backgroundPainter { *this, paintInfo };

    auto bleedAvoidance = determineBleedAvoidance(paintInfo.context());
    if (!BackgroundPainter::boxShadowShouldBeAppliedToBackground(*this, rect.location(), bleedAvoidance, { }))
        backgroundPainter.paintBoxShadow(rect, style(), Style::ShadowStyle::Normal);

    GraphicsContextStateSaver stateSaver(paintInfo.context(), false);
    if (bleedAvoidance == BleedAvoidance::UseTransparencyLayer) {
        // To avoid the background color bleeding out behind the border, we'll render background and border
        // into a transparency layer, and then clip that in one go (which requires setting up the clip before
        // beginning the layer).
        stateSaver.save();
        auto borderShape = BorderShape::shapeForBorderRect(style(), rect);
        borderShape.clipToOuterShape(paintInfo.context(), style().deviceScaleFactor());
        paintInfo.context().beginTransparencyLayer(1);
    }

    backgroundPainter.paintBackground(rect, bleedAvoidance);
    backgroundPainter.paintBoxShadow(rect, style(), Style::ShadowStyle::Inset);

    if (style().border().hasVisibleBorderDecoration() && !collapseBorders())
        BorderPainter { *this, paintInfo }.paintBorder(rect, style());

    if (bleedAvoidance == BleedAvoidance::UseTransparencyLayer)
        paintInfo.context().endTransparencyLayer();
}

void RenderTable::paintMaskImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    if (style().usedVisibility() != Visibility::Visible || paintInfo.phase != PaintPhase::Mask)
        return;

    LayoutRect rect(paintOffset, borderBoxSize());
    adjustBorderBoxRectForPainting(rect);

    paintMaskImages(paintInfo, rect);
}

// The integrated paint family of the table renderers: each operation runs the original body.
class IntegratedRenderTablePaint final : public RenderTablePaintClient, public RefCounted<IntegratedRenderTablePaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void paint(RenderTable& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }
    void paintObject(RenderTable& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintObjectImplementation(paintInfo, paintOffset); }
    void adjustBorderBoxRectForPainting(RenderTable& renderer, LayoutRect& rect) final { renderer.adjustBorderBoxRectForPaintingImplementation(rect); }
    void paintBoxDecorations(RenderTable& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintBoxDecorationsImplementation(paintInfo, paintOffset); }
    void paintMask(RenderTable& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintMaskImplementation(paintInfo, paintOffset); }

    void paint(RenderTableSection& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }
    void paintObject(RenderTableSection& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintObjectImplementation(paintInfo, paintOffset); }

    void paint(RenderTableRow& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }

    void paint(RenderTableCell& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintImplementation(paintInfo, paintOffset); }
    void paintBoxDecorations(RenderTableCell& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintBoxDecorationsImplementation(paintInfo, paintOffset); }
    void paintMask(RenderTableCell& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintMaskImplementation(paintInfo, paintOffset); }
};

void installRenderTablePaintFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderTablePaintClient>(adoptRef(*new IntegratedRenderTablePaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}

} // namespace WebCore
