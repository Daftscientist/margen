/*
 * Copyright (C) 2018 Igalia S.L.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *
 *     * Redistributions of source code must retain the above copyright
 * notice, this list of conditions and the following disclaimer.
 *     * Redistributions in binary form must reproduce the above
 * copyright notice, this list of conditions and the following disclaimer
 * in the documentation and/or other materials provided with the
 * distribution.
 *     * Neither the name of Google Inc. nor the names of its
 * contributors may be used to endorse or promote products derived from
 * this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "GridBaselineAlignment.h"

#include "AncestorSubgridIterator.h"
#include "BaselineAlignmentInlines.h"
#include "NodeRendererInlines.h"
#include "RenderBoxInlines.h"
#include "RenderGrid.h"
#include "RenderStyleConstants.h"

namespace WebCore {

static LogicalBoxAxis alignmentContextAxis(Style::GridTrackSizingDirection alignmentContextType)
{
    return alignmentContextType == Style::GridTrackSizingDirection::Columns ? LogicalBoxAxis::Block : LogicalBoxAxis::Inline;
}

static bool areOppositeDirections(FlowDirection a, FlowDirection b)
{
    switch (a) {
    case FlowDirection::TopToBottom:
        return b == FlowDirection::BottomToTop;
    case FlowDirection::BottomToTop:
        return b == FlowDirection::TopToBottom;
    case FlowDirection::LeftToRight:
        return b == FlowDirection::RightToLeft;
    case FlowDirection::RightToLeft:
        return b == FlowDirection::LeftToRight;
    }
    ASSERT_NOT_REACHED();
    return false;
}

static bool runsAgainstGrid(WritingMode usedWritingMode, WritingMode gridWritingMode, Style::GridTrackSizingDirection alignmentContextType)
{
    auto gridDirection = alignmentContextType == Style::GridTrackSizingDirection::Rows ? gridWritingMode.blockDirection() : gridWritingMode.inlineDirection();
    return areOppositeDirections(usedWritingMode.blockDirection(), gridDirection);
}

bool GridBaselineAlignment::isAlignedToEndEdge(const RenderBox& gridItem, WritingMode gridWritingMode, Style::GridTrackSizingDirection alignmentContextType, ItemPosition position)
{
    ASSERT(isBaselinePosition(position));
    auto usedWritingMode = BaselineAlignment::usedWritingModeForBaselineAlignment(alignmentContextAxis(alignmentContextType), gridWritingMode, gridItem.writingMode());
    return (position == ItemPosition::LastBaseline) != runsAgainstGrid(usedWritingMode, gridWritingMode, alignmentContextType);
}

// The distance from the margin edge at which the baseline-sharing group is aligned to the baseline of the item. That
// is the block-start edge for first baselines and the block-end edge for last baselines, in the writing mode that is
// used for the baseline of the item.
LayoutUnit GridBaselineAlignment::logicalAscentForGridItem(const RenderBox& gridItem, Style::GridTrackSizingDirection alignmentContextType, ItemPosition position) const
{
    ASSERT(position == ItemPosition::Baseline || position == ItemPosition::LastBaseline);
    ASSERT(!gridItem.needsLayout());

    auto hasOrthogonalAncestorSubgrids = [&] {
        for (CheckedRef currentAncestorSubgrid : ancestorSubgridsOfGridItem(gridItem, Style::GridTrackSizingDirection::Rows)) {
            if (currentAncestorSubgrid->isHorizontalWritingMode() != currentAncestorSubgrid->parent()->isHorizontalWritingMode())
                return true;
        }
        return false;
    };

    ExtraMarginsFromSubgrids extraMarginsFromAncestorSubgrids;
    if (alignmentContextType == Style::GridTrackSizingDirection::Rows && !hasOrthogonalAncestorSubgrids())
        extraMarginsFromAncestorSubgrids = GridLayoutFunctions::extraMarginForSubgridAncestors(Style::GridTrackSizingDirection::Rows, gridItem);

    auto usedWritingMode = BaselineAlignment::usedWritingModeForBaselineAlignment(alignmentContextAxis(alignmentContextType), m_writingMode, gridItem.writingMode());

    std::optional<LayoutUnit> baseline;
    if (isParallelToAlignmentAxisForGridItem(gridItem, alignmentContextType))
        baseline = position == ItemPosition::Baseline ? gridItem.firstLineBaseline() : gridItem.lastLineBaseline();
    if (!baseline) {
        auto lineDirection = usedWritingMode.isHorizontal() ? LineDirection::Horizontal : LineDirection::Vertical;
        baseline = BaselineAlignment::synthesizedBaseline(gridItem, BaselineAlignment::dominantBaseline(m_writingMode), usedWritingMode, lineDirection, BaselineSynthesisEdge::BorderBox);
    }

    auto extraStartMargin = runsAgainstGrid(usedWritingMode, m_writingMode, alignmentContextType)
        ? extraMarginsFromAncestorSubgrids.extraTrackEndMargin() : extraMarginsFromAncestorSubgrids.extraTrackStartMargin();
    auto ascent = extraStartMargin + gridItem.marginBefore(usedWritingMode) + *baseline;
    if (position == ItemPosition::Baseline)
        return ascent;

    auto marginBoxSize = usedWritingMode.isHorizontal() ? gridItem.borderBoxHeight() + gridItem.verticalMarginExtent() : gridItem.borderBoxWidth() + gridItem.horizontalMarginExtent();
    return extraMarginsFromAncestorSubgrids.extraTotalMargin() + marginBoxSize - ascent;
}

bool GridBaselineAlignment::isOrthogonalGridItemForBaseline(const RenderBox& gridItem) const
{
    return m_writingMode.isOrthogonal(gridItem.writingMode());
}

bool GridBaselineAlignment::isParallelToAlignmentAxisForGridItem(const RenderBox& gridItem, Style::GridTrackSizingDirection alignmentContextType) const
{
    return alignmentContextType == Style::GridTrackSizingDirection::Rows ? !isOrthogonalGridItemForBaseline(gridItem) : isOrthogonalGridItemForBaseline(gridItem);
}

void GridBaselineAlignment::updateBaselineAlignmentContext(ItemPosition preference, unsigned sharedContext, const RenderBox& gridItem, Style::GridTrackSizingDirection alignmentContextType)
{
    ASSERT(isBaselinePosition(preference));
    ASSERT(!gridItem.needsLayout());

    LayoutUnit ascent = logicalAscentForGridItem(gridItem, alignmentContextType, preference);
    // Find (or create) the baseline alignment-context perpendicular to the alignment axis, then fold this
    // item's ascent into the max ascent of the baseline-sharing group it belongs to.
    auto& contextMap = alignmentContextType == Style::GridTrackSizingDirection::Rows ? m_rowAlignmentContextStates : m_columnAlignmentContextStates;
    auto& context = contextMap.ensure(sharedContext, [&] {
        return AlignmentContext { makeUnique<BaselineAlignmentState>(alignmentContextAxis(alignmentContextType), m_writingMode), { } };
    }).iterator->value;
    auto groupIndex = context.sharedGroups->sharedGroupIndex(gridItem.writingMode(), preference);
    if (groupIndex == context.maxAscents.size())
        context.maxAscents.append(LayoutUnit());
    context.maxAscents[groupIndex] = std::max(context.maxAscents[groupIndex], ascent);
}

LayoutUnit GridBaselineAlignment::baselineOffsetForGridItem(ItemPosition preference, unsigned sharedContext, const RenderBox& gridItem, Style::GridTrackSizingDirection alignmentContextType) const
{
    ASSERT(isBaselinePosition(preference));
    auto& contextMap = alignmentContextType == Style::GridTrackSizingDirection::Rows ? m_rowAlignmentContextStates : m_columnAlignmentContextStates;
    auto it = contextMap.find(sharedContext);
    ASSERT(it != contextMap.end());
    auto& context = it->value;
    auto groupIndex = context.sharedGroups->sharedGroupIndex(gridItem.writingMode(), preference);
    // No recorded ascent means a lone participant (its own ascent is the max), so there is no baseline shim.
    if (groupIndex >= context.maxAscents.size())
        return { };
    return context.maxAscents[groupIndex] - logicalAscentForGridItem(gridItem, alignmentContextType, preference);
}

void GridBaselineAlignment::clear(Style::GridTrackSizingDirection alignmentContextType)
{
    if (alignmentContextType == Style::GridTrackSizingDirection::Rows)
        m_rowAlignmentContextStates.clear();
    else
        m_columnAlignmentContextStates.clear();
}

} // namespace WebCore
