/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2007 David Smith (catfish.man@gmail.com)
 * Copyright (C) 2003-2026 Apple Inc. All rights reserved.
 * Copyright (C) 2014-2016 Google Inc. All rights reserved.
 * Copyright (C) Research In Motion Limited 2010. All rights reserved.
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

// RenderBlockFlow's paint half (G5 B4): column rules, floats, the float clip-outs of selection gaps,
// the inline content and the block-level boxes inside it. These are RenderBlockFlow member definitions
// moved here unchanged from rendering/RenderBlockFlow.cpp; RenderBlockFlow.cpp forwards to them through
// IntegratedRenderBlockFlowPaint (end of file), where they are RenderBlockFlow::<name>Implementation.

#include "config.h"
#include "RenderBlockFlow.h"

#include "AXNotificationSink.h"
#include "BlockStepSizing.h"
#include "DocumentEditing.h"
#include "ElementInlines.h"
#include "FloatingObjects.h"
#include "HTMLInputElement.h"
#include "HTMLTextAreaElement.h"
#include "HitTestLocation.h"
#include "InlineContentCache.h"
#include "InlineIteratorBoxInlines.h"
#include "InlineIteratorInlineBox.h"
#include "InlineIteratorLineBoxInlines.h"
#include "InlineIteratorLogicalOrderTraversal.h"
#include "InlineIteratorTextBox.h"
#include "InlineWalker.h"
#include "LayoutIntegrationLineLayout.h"
#include "LayoutRepainter.h"
#include "LegacyInlineTextBox.h"
#include "LegacyLineLayout.h"
#include "LegacyRootInlineBox.h"
#include "LineClampUpdater.h"
#include "LineSelection.h"
#include "Logging.h"
#include "RenderBlockFlowInlines.h"
#include "RenderBlockInlines.h"
#include "RenderBoxInlines.h"
#include "RenderCombineText.h"
#include "RenderCounter.h"
#include "RenderDeprecatedFlexibleBox.h"
#include "RenderElementStyleInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderInline.h"
#include "RenderIterator.h"
#include "RenderLayer.h"
#include "RenderLayerScrollableArea.h"
#include "RenderLayoutState.h"
#include "RenderLineBreak.h"
#include "RenderListItem.h"
#include "RenderMultiColumnFlow.h"
#include "RenderMultiColumnSet.h"
#include "RenderObjectInlines.h"
#include "RenderTableCellInlines.h"
#include "RenderText.h"
#include "RenderTreeBuilder.h"
#include "RenderView.h"
#include "Settings.h"
#include "StyleComputedValueAdapter.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleSelfAlignmentData.h"
#include "TextAutoSizing.h"
#include "TextBoxTrimmer.h"
#include "TextUtil.h"
#include "VisiblePosition.h"
#include <WebCore/RenderBlockFlowStageClients.h>
#include <ranges>
#include <wtf/Scope.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/unicode/CharacterNames.h>

#if PLATFORM(COCOA)
#include <wtf/cocoa/RuntimeApplicationChecksCocoa.h>
#endif


namespace WebCore {

void RenderBlockFlow::paintColumnRulesImplementation(PaintInfo& paintInfo, const LayoutPoint& point)
{
    RenderBlock::paintColumnRules(paintInfo, point);
    
    if (!multiColumnFlow() || paintInfo.context().paintingDisabled())
        return;

    // Iterate over our children and paint the column rules as needed.
    for (auto& columnSet : childrenOfType<RenderMultiColumnSet>(*this)) {
        LayoutPoint childPoint = columnSet.location() + flipForWritingModeForChild(columnSet, point);
        columnSet.paintColumnRules(paintInfo, childPoint);
    }
}

void RenderBlockFlow::paintFloatsImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset, bool preservePhase)
{
    if (!m_floatingObjects)
        return;

    for (auto& floatingObject : m_floatingObjects->set()) {
        if (!floatingObject->renderer())
            continue;
        if (!floatingObject->shouldPaint())
            continue;

        auto floatBoxLocation = flipFloatForWritingModeForChild(*floatingObject, paintOffset + floatingObject->translationOffsetToAncestor());
        if (preservePhase) {
            floatingObject->renderer()->paint(paintInfo, floatBoxLocation);
            continue;
        }
        auto& renderer = *floatingObject->renderer();
        auto paintInfoForFloat = PaintInfo { paintInfo };

        paintInfoForFloat.phase = PaintPhase::BlockBackground;
        renderer.paint(paintInfoForFloat, floatBoxLocation);

        paintInfoForFloat.phase = PaintPhase::ChildBlockBackgrounds;
        renderer.paint(paintInfoForFloat, floatBoxLocation);

        paintInfoForFloat.phase = PaintPhase::Float;
        renderer.paint(paintInfoForFloat, floatBoxLocation);

        paintInfoForFloat.phase = PaintPhase::Foreground;
        renderer.paint(paintInfoForFloat, floatBoxLocation);

        paintInfoForFloat.phase = PaintPhase::Outline;
        renderer.paint(paintInfoForFloat, floatBoxLocation);
    }
}

void RenderBlockFlow::clipOutFloatingBoxesImplementation(RenderBlock& rootBlock, const PaintInfo* paintInfo, const LayoutPoint& rootBlockPhysicalPosition, const LayoutSize& offsetFromRootBlock)
{
    if (!m_floatingObjects)
        return;

    for (auto& floatingObject : m_floatingObjects->set()) {
        if (!floatingObject->renderer())
            continue;
        LayoutRect floatBox(offsetFromRootBlock.width(), offsetFromRootBlock.height(), floatingObject->renderer()->borderBoxWidth(), floatingObject->renderer()->borderBoxHeight());
        floatBox.move(floatingObject->locationOffsetOfBorderBox());
        rootBlock.flipForWritingMode(floatBox);
        floatBox.move(rootBlockPhysicalPosition.x(), rootBlockPhysicalPosition.y());
        paintInfo->context().clipOut(snappedIntRect(floatBox));
    }
}

void RenderBlockFlow::paintInlineChildrenImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    ASSERT(childrenInline());

    if (!inlineLayout())
        return;

    inlineLayout()->paint(paintInfo, paintOffset);
}

void RenderBlockFlow::paintBlockLevelContentInInlineImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    ASSERT(childrenInline());

    PaintInfo paintInfoForChildren = paintInfoForBlockChildren(paintInfo);

    for (auto walker = InlineWalker(*this); !walker.atEnd(); walker.advance()) {
        auto* child = dynamicDowncast<RenderBox>(walker.current());
        if (!child)
            continue;
        if (!paintChild(*child, paintInfo, paintOffset, paintInfoForChildren, false))
            return;
    }
}

// The two paint steps of RenderBlockFlow::inlineSelectionGaps (rendering/RenderBlockFlow.cpp), which keeps the
// selection-gap geometry: the fill between two selected boxes and the paint-rect test of a line's selection rect.
// The statements are the original ones, with paintInfo a reference here.
static void fillInlineSelectionGap(const PaintInfo& paintInfo, const LayoutRect& gapRect, const Color& color)
{
    paintInfo.context().fillRect(gapRect, color);
}

static bool lineSelectionGapIntersectsPaintRect(const RenderBlockFlow& block, const PaintInfo& paintInfo, const LayoutRect& physicalRect)
{
    return (block.isHorizontalWritingMode() && physicalRect.y() < paintInfo.rect.maxY() && physicalRect.maxY() > paintInfo.rect.y())
        || (!block.isHorizontalWritingMode() && physicalRect.x() < paintInfo.rect.maxX() && physicalRect.maxX() > paintInfo.rect.x());
}

// The integrated paint family: each operation runs the original body.
class IntegratedRenderBlockFlowPaint final : public RenderBlockFlowPaintClient, public RefCounted<IntegratedRenderBlockFlowPaint> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    // The typed handles are shared by the renderers of the context, so a renderer holds no state to release.
    void willDetachRenderer(RenderObject&) final { }

    void paintColumnRules(RenderBlockFlow& renderer, PaintInfo& paintInfo, const LayoutPoint& point) final { renderer.paintColumnRulesImplementation(paintInfo, point); }
    void paintFloats(RenderBlockFlow& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset, bool preservePhase) final { renderer.paintFloatsImplementation(paintInfo, paintOffset, preservePhase); }
    void clipOutFloatingBoxes(RenderBlockFlow& renderer, RenderBlock& rootBlock, const PaintInfo* paintInfo, const LayoutPoint& rootBlockPhysicalPosition, const LayoutSize& offsetFromRootBlock) final { renderer.clipOutFloatingBoxesImplementation(rootBlock, paintInfo, rootBlockPhysicalPosition, offsetFromRootBlock); }
    void paintInlineChildren(RenderBlockFlow& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintInlineChildrenImplementation(paintInfo, paintOffset); }
    void paintBlockLevelContentInInline(RenderBlockFlow& renderer, PaintInfo& paintInfo, const LayoutPoint& paintOffset) final { renderer.paintBlockLevelContentInInlineImplementation(paintInfo, paintOffset); }
    void fillInlineSelectionGap(const PaintInfo& paintInfo, const LayoutRect& gapRect, const Color& color) final { WebCore::fillInlineSelectionGap(paintInfo, gapRect, color); }
    bool lineSelectionGapIntersectsPaintRect(const RenderBlockFlow& block, const PaintInfo& paintInfo, const LayoutRect& physicalRect) final { return WebCore::lineSelectionGapIntersectsPaintRect(block, paintInfo, physicalRect); }
};

void installRenderBlockFlowPaintFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderBlockFlowPaintClient>(adoptRef(*new IntegratedRenderBlockFlowPaint), RenderStageKind::Paint) == RenderStageStatus::Ok);
}

} // namespace WebCore
