/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2005 Allan Sandfeld Jensen (kde@carewolf.com)
 *           (C) 2005, 2006 Samuel Weinig (sam.weinig@gmail.com)
 * Copyright (C) 2005-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2010-2018 Google Inc. All rights reserved.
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

#include "config.h"
#include "RenderBoxModelObject.h"
#include "Document.h"
#include "RenderBlock.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderObjectInlines.h"
#include "RenderTable.h"
#include "StyleImage.h"
#include "StyleImageRenderer.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StylePrimitiveNumericTypes+EvaluationMinimum.h"
#include <WebCore/RenderBoxModelStageClients.h>
#include <wtf/RefCounted.h>

namespace WebCore {
static RenderBoxModelLayoutCounters s_counters;
RenderBoxModelLayoutCounters renderBoxModelLayoutCounters() { return s_counters; }

static inline bool NODELETE isOutOfFlowPositionedWithImplicitHeight(const RenderBoxModelObject& child)
{
    return child.isOutOfFlowPositioned() && !child.style().logicalTop().isAuto() && !child.style().logicalBottom().isAuto();
}

RenderBlock* RenderBoxModelObject::containingBlockForAutoHeightDetectionGeneric(const auto& logicalHeight) const
{
    // For percentage heights: The percentage is calculated with respect to the
    // height of the generated box's containing block. If the height of the
    // containing block is not specified explicitly (i.e., it depends on content
    // height), and this element is not absolutely positioned, the used height is
    // calculated as if 'auto' was specified.
    if (!logicalHeight.isPercentOrCalculated() || isOutOfFlowPositioned())
        return nullptr;

    // Anonymous block boxes are ignored when resolving percentage values that
    // would refer to it: the closest non-anonymous ancestor box is used instead.
    auto* ancestor = containingBlock();
    while (ancestor && ancestor->shouldSkipForPercentageResolution())
        ancestor = ancestor->containingBlock();
    if (!ancestor) {
        ASSERT_NOT_REACHED();
        return nullptr;
    }

    // Matching RenderBox::percentageLogicalHeightIsResolvable() by
    // ignoring table cell's attribute value, where it says that table cells
    // violate what the CSS spec says to do with heights. Basically we don't care
    // if the cell specified a height or not.
    if (ancestor->isRenderTableCell())
        return nullptr;

    // Match RenderBox::availableLogicalHeightUsing by special casing the layout
    // view. The available height is taken from the frame.
    if (ancestor->isRenderView())
        return nullptr;

    if (isOutOfFlowPositionedWithImplicitHeight(*ancestor))
        return nullptr;

    return ancestor;
}

static inline LayoutUnit NODELETE resolveWidthForRatio(LayoutUnit height, const LayoutSize& intrinsicRatio)
{
    return height * intrinsicRatio.width() / intrinsicRatio.height();
}

static inline LayoutUnit NODELETE resolveHeightForRatio(LayoutUnit width, const LayoutSize& intrinsicRatio)
{
    return width * intrinsicRatio.height() / intrinsicRatio.width();
}

static inline LayoutSize NODELETE resolveAgainstIntrinsicWidthOrHeightAndRatio(const LayoutSize& size, const LayoutSize& intrinsicRatio, LayoutUnit useWidth, LayoutUnit useHeight)
{
    if (intrinsicRatio.isEmpty()) {
        if (useWidth)
            return LayoutSize(useWidth, size.height());
        return LayoutSize(size.width(), useHeight);
    }

    if (useWidth)
        return LayoutSize(useWidth, resolveHeightForRatio(useWidth, intrinsicRatio));
    return LayoutSize(resolveWidthForRatio(useHeight, intrinsicRatio), useHeight);
}

static inline LayoutSize NODELETE resolveAgainstIntrinsicRatio(const LayoutSize& size, const LayoutSize& intrinsicRatio)
{
    // Two possible solutions: (size.width(), solutionHeight) or (solutionWidth, size.height())
    // "... must be assumed to be the largest dimensions..." = easiest answer: the rect with the largest surface area.

    LayoutUnit solutionWidth = resolveWidthForRatio(size.height(), intrinsicRatio);
    LayoutUnit solutionHeight = resolveHeightForRatio(size.width(), intrinsicRatio);
    if (solutionWidth <= size.width()) {
        if (solutionHeight <= size.height()) {
            // If both solutions fit, choose the one covering the larger area.
            LayoutUnit areaOne = solutionWidth * size.height();
            LayoutUnit areaTwo = size.width() * solutionHeight;
            if (areaOne < areaTwo)
                return LayoutSize(size.width(), solutionHeight);
            return LayoutSize(solutionWidth, size.height());
        }

        // Only the first solution fits.
        return LayoutSize(solutionWidth, size.height());
    }

    // Only the second solution fits, assert that.
    ASSERT(solutionHeight <= size.height());
    return LayoutSize(size.width(), solutionHeight);
}

#if ASSERT_ENABLED
static void verifyDefiniteHeightConsistencyBetweenStyleAndContainingBlockChain(const RenderBlock& containingBlock, bool hasDefiniteHeightByStyleOnly)
{
    // The fast path is more correct than the slow path for these cases.
    auto& logicalHeight = containingBlock.style().logicalHeight();
    if (containingBlock.shouldComputeLogicalHeightFromAspectRatio() || containingBlock.stretchesToViewport() || logicalHeight.isStretch() || logicalHeight.isPercentOrCalculated() || logicalHeight.isIntrinsic())
        return;

    for (auto* ancestor = containingBlock.parent(); ancestor; ancestor = ancestor->parent()) {
        // Only compare post-layout - the slow path's results are unreliable mid-layout.
        if (ancestor->needsLayout())
            return;
    }
    auto containingBlockHasDefiniteHeight = !containingBlock.hasAutoHeightOrContainingBlockWithAutoHeight(RenderBox::UpdatePercentageHeightDescendants::No);
    ASSERT(hasDefiniteHeightByStyleOnly == containingBlockHasDefiniteHeight);
}
#endif

// The containing block of a table cell, row or row group is its parent in the table, not the block that contains it. The
// table gives these parts their height after layout, so a percentage counts only against the height the parent's style
// specifies. Returns nothing when the parent specifies none.
static std::optional<LayoutUnit> specifiedContentHeightOfTableParent(const RenderBox& parent)
{
    ASSERT(parent.isHorizontalWritingMode());
    if (auto fixedHeight = parent.style().logicalHeight().tryFixed())
        return parent.adjustContentBoxLogicalHeightForBoxSizing(LayoutUnit { fixedHeight->resolveZoom(parent.style().usedZoomForLength()) });
    if (CheckedPtr table = dynamicDowncast<RenderTable>(parent); table && table->hasDefiniteLogicalHeightForPercentageResolutionFromStyle())
        return table->contentBoxHeight();
    return { };
}

LayoutSize RenderBoxModelObject::relativePositionOffsetImplementation() const
{
    auto containingBlockSkippingAnonymous = [&] {
        // This is a workaround for anonymous blocks interfering with percentage
        // offset resolution. The proper fix is to not construct anonymous blocks in the
        // first place (see webkit.org/b/307004).
        auto* containingBlock = this->containingBlock();
        while (containingBlock && containingBlock->isAnonymousBlock())
            containingBlock = containingBlock->containingBlock();
        return containingBlock;
    };
    auto* containingBlock = containingBlockSkippingAnonymous();

    auto& style = this->style();
    auto& left = style.left();
    auto& right = style.right();
    auto& top = style.top();
    auto& bottom = style.bottom();

    LayoutSize offset;
    auto topFixed = top.tryFixed();
    auto leftFixed = left.tryFixed();
    if (topFixed && leftFixed && bottom.isAuto() && right.isAuto() && containingBlock->writingMode().isAnyLeftToRight()) {
        offset.expand(leftFixed->resolveZoom(style.usedZoomForLength()), topFixed->resolveZoom(style.usedZoomForLength()));
        return offset;
    }

    // Objects that shrink to avoid floats normally use available line width when computing containing block width. However
    // in the case of relative positioning using percentages, we can't do this. The offset should always be resolved using the
    // available width of the containing block. Therefore we don't use containingBlockLogicalWidthForContent() here, but instead explicitly
    // call availableWidth on our containing block.
    if (!left.isAuto() || !right.isAuto()) {
        auto availableWidth = [&] {
            auto* renderBox = dynamicDowncast<RenderBox>(*this);
            if (!renderBox || !renderBox->isGridItem())
                return containingBlock->contentBoxWidth();
            // For grid items the containing block is the grid area, so offsets should be resolved against that.
            auto containingBlockContentWidth = renderBox->gridAreaContentWidth(containingBlock->writingMode());
            if (!containingBlockContentWidth || !*containingBlockContentWidth) {
                ASSERT_NOT_REACHED();
                return containingBlock->contentBoxWidth();
            }
            return **containingBlockContentWidth;
        };
        if (!left.isAuto()) {
            if (!right.isAuto() && !containingBlock->writingMode().isAnyLeftToRight())
                offset.setWidth(-Style::evaluate<LayoutUnit>(right, !right.isFixed() ? availableWidth() : 0_lu, style.usedZoomForLength()));
            else
                offset.expand(Style::evaluate<LayoutUnit>(left, !left.isFixed() ? availableWidth() : 0_lu, style.usedZoomForLength()), 0_lu);
        } else if (!right.isAuto())
            offset.expand(-Style::evaluate<LayoutUnit>(right, !right.isFixed() ? availableWidth() : 0_lu, style.usedZoomForLength()), 0_lu);
    }

    // If the containing block of a relatively positioned element does not
    // specify a height, a percentage top or bottom offset should be resolved as
    // auto. An exception to this is if the containing block has the WinIE quirk
    // where <html> and <body> assume the size of the viewport. In this case,
    // calculate the percent offset based on this height.
    // See <https://bugs.webkit.org/show_bug.cgi?id=26396>.
    // Another exception is a grid item, as the containing block is the grid area:
    // https://drafts.csswg.org/css-grid/#grid-item-sizing
    if (top.isAuto() && bottom.isAuto())
        return offset;

    auto evaluateVerticalOffsets = [&](bool percentagesAreResolvable, auto&& availableHeight) {
        if (!top.isAuto() && (!top.isPercentOrCalculated() || percentagesAreResolvable)) {
            // FIXME: The computation of the available height is repeated later for "bottom".
            // We could refactor this and move it to some common code for both ifs, however moving it outside of the ifs
            // is not possible as it'd cause performance regressions.
            offset.expand(0_lu, Style::evaluate<LayoutUnit>(top, !top.isFixed() ? availableHeight() : 0_lu, style.usedZoomForLength()));
        } else if (!bottom.isAuto() && (!bottom.isPercentOrCalculated() || percentagesAreResolvable)) {
            // FIXME: Check comment above for "top", it applies here too.
            offset.expand(0_lu, -Style::evaluate<LayoutUnit>(bottom, !bottom.isFixed() ? availableHeight() : 0_lu, style.usedZoomForLength()));
        }
    };

    if (isRenderTableCell() || isRenderTableRow() || isRenderTableSection()) {
        // In a vertical table the height of the parts is their inline size, which is always definite.
        if (CheckedPtr tableParent = dynamicDowncast<RenderBox>(parent()); tableParent && tableParent->isHorizontalWritingMode()) {
            auto specifiedHeight = specifiedContentHeightOfTableParent(*tableParent);
            evaluateVerticalOffsets(!!specifiedHeight, [&] { return *specifiedHeight; });
            return offset;
        }
    }

    auto containingBlockHasDefiniteHeight = containingBlock->hasDefiniteLogicalHeightForPercentageResolutionFromStyle();
#if ASSERT_ENABLED
    verifyDefiniteHeightConsistencyBetweenStyleAndContainingBlockChain(*containingBlock, containingBlockHasDefiniteHeight);
#endif
    auto availableHeight = [&] {
        auto* renderBox = dynamicDowncast<RenderBox>(*this);
        if (!renderBox || !renderBox->isGridItem())
            return containingBlock->contentBoxHeight();
        // For grid items the containing block is the grid area, so offsets should be resolved against that.
        auto containingBlockContentHeight = renderBox->gridAreaContentHeight(containingBlock->style().writingMode());
        if (!containingBlockContentHeight || !*containingBlockContentHeight) {
            ASSERT_NOT_REACHED();
            return containingBlock->contentBoxHeight();
        }
        return **containingBlockContentHeight;
    };
    evaluateVerticalOffsets(containingBlockHasDefiniteHeight, availableHeight);
    return offset;
}

RenderBlock* RenderBoxModelObject::containingBlockForAutoHeightDetectionImplementation(const Style::PreferredSize& logicalHeight) const
{
    return containingBlockForAutoHeightDetectionGeneric(logicalHeight);
}

RenderBlock* RenderBoxModelObject::containingBlockForAutoHeightDetectionImplementation(const Style::MinimumSize& logicalHeight) const
{
    return containingBlockForAutoHeightDetectionGeneric(logicalHeight);
}

RenderBlock* RenderBoxModelObject::containingBlockForAutoHeightDetectionImplementation(const Style::MaximumSize& logicalHeight) const
{
    return containingBlockForAutoHeightDetectionGeneric(logicalHeight);
}

LayoutSize RenderBoxModelObject::calculateImageIntrinsicDimensionsImplementation(Style::Image* image, const LayoutSize& positioningAreaSize, ScaleByUsedZoom scaleByUsedZoom) const
{
    // A generated image without a fixed size, will always return the container size as intrinsic size.
    if (!image->imageHasNaturalDimensions())
        return LayoutSize(positioningAreaSize.width(), positioningAreaSize.height());

    float intrinsicWidth = 0;
    float intrinsicHeight = 0;
    FloatSize intrinsicRatio;
    StyleImageRenderer(*image).computeIntrinsicDimensions(this, intrinsicWidth, intrinsicHeight, intrinsicRatio);

    LayoutSize resolvedSize(intrinsicWidth, intrinsicHeight);
    LayoutSize minimumSize(resolvedSize.width() > 0 ? 1 : 0, resolvedSize.height() > 0 ? 1 : 0);

    if (scaleByUsedZoom == ScaleByUsedZoom::Yes)
        resolvedSize.scale(style().usedZoom());
    resolvedSize.clampToMinimumSize(minimumSize);

    if (!resolvedSize.isEmpty())
        return resolvedSize;

    // If the image has one of either an intrinsic width or an intrinsic height:
    // * and an intrinsic aspect ratio, then the missing dimension is calculated from the given dimension and the ratio.
    // * and no intrinsic aspect ratio, then the missing dimension is assumed to be the size of the rectangle that
    //   establishes the coordinate system for the 'background-position' property.
    if (resolvedSize.width() > 0 || resolvedSize.height() > 0)
        return resolveAgainstIntrinsicWidthOrHeightAndRatio(positioningAreaSize, LayoutSize(intrinsicRatio), resolvedSize.width(), resolvedSize.height());

    // If the image has no intrinsic dimensions and has an intrinsic ratio the dimensions must be assumed to be the
    // largest dimensions at that ratio such that neither dimension exceeds the dimensions of the rectangle that
    // establishes the coordinate system for the 'background-position' property.
    if (!intrinsicRatio.isEmpty())
        return resolveAgainstIntrinsicRatio(positioningAreaSize, LayoutSize(intrinsicRatio));

    // If the image has no intrinsic ratio either, then the dimensions must be assumed to be the rectangle that
    // establishes the coordinate system for the 'background-position' property.
    return positioningAreaSize;
}

void RenderBoxModelObject::removeOutOfFlowBoxesIfNeededOnStyleChangeImplementation(RenderBlock& delegateBlock, const Style::ComputedStyle& oldStyle, const Style::ComputedStyle& newStyle)
{
    auto wasContainingBlockForFixedContent = canContainFixedPositionObjects(&oldStyle);
    auto wasContainingBlockForAbsoluteContent = canContainAbsolutelyPositionedObjects(&oldStyle);
    auto isContainingBlockForFixedContent = canContainFixedPositionObjects(&newStyle);
    auto isContainingBlockForAbsoluteContent = canContainAbsolutelyPositionedObjects(&newStyle);

    // FIXME: If an inline becomes a containing block, but the delegate was already one (or vice-versa),
    // then we don't really need to remove the out-of-flows from the delegate only for them to be re-added
    // to the same spot. We would need to correctly mark for layout instead though.

    if ((wasContainingBlockForFixedContent && !isContainingBlockForFixedContent) || (wasContainingBlockForAbsoluteContent && !isContainingBlockForAbsoluteContent)) {
        // We are no longer the containing block for out-of-flow descendants.
        delegateBlock.removeOutOfFlowBoxes({ }, RenderBlock::ContainingBlockState::NewContainingBlock);
    }

    if (!wasContainingBlockForFixedContent && isContainingBlockForFixedContent) {
        // We are a new containing block for all out-of-flow boxes. Find first ancestor that has our fixed positioned boxes and remove them.
        // They will be inserted into our positioned objects list during their static position layout.
        if (CheckedPtr containingBlock = RenderObject::containingBlockForPositionType(PositionType::Fixed, *this))
            containingBlock->removeOutOfFlowBoxes(&delegateBlock,  RenderBlock::ContainingBlockState::NewContainingBlock);
    }

    if (!wasContainingBlockForAbsoluteContent && isContainingBlockForAbsoluteContent) {
        // We are a new containing block for absolute positioning.
        // Remove our absolutely positioned descendants from their current containing block.
        // They will be inserted into our positioned objects list during layout.
        if (CheckedPtr containingBlock = RenderObject::containingBlockForPositionType(PositionType::Absolute, *this))
            containingBlock->removeOutOfFlowBoxes(&delegateBlock,  RenderBlock::ContainingBlockState::NewContainingBlock);
    }
}

class IntegratedRenderBoxModelLayout final : public RenderBoxModelLayoutClient, public RefCounted<IntegratedRenderBoxModelLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetachRenderer(RenderObject&) final { }
    LayoutSize relativePositionOffset(const RenderBoxModelObject& renderer) final { ++s_counters.operations; return renderer.relativePositionOffsetImplementation(); }
    RenderBlock* containingBlockForAutoHeightDetection(const RenderBoxModelObject& renderer, const Style::PreferredSize& logicalHeight) final { ++s_counters.operations; return renderer.containingBlockForAutoHeightDetectionImplementation(logicalHeight); }
    RenderBlock* containingBlockForAutoHeightDetection(const RenderBoxModelObject& renderer, const Style::MinimumSize& logicalHeight) final { ++s_counters.operations; return renderer.containingBlockForAutoHeightDetectionImplementation(logicalHeight); }
    RenderBlock* containingBlockForAutoHeightDetection(const RenderBoxModelObject& renderer, const Style::MaximumSize& logicalHeight) final { ++s_counters.operations; return renderer.containingBlockForAutoHeightDetectionImplementation(logicalHeight); }
    LayoutSize calculateImageIntrinsicDimensions(const RenderBoxModelObject& renderer, Style::Image* image, const LayoutSize& positioningAreaSize, RenderBoxModelObject::ScaleByUsedZoom scaleByUsedZoom) final { ++s_counters.operations; return renderer.calculateImageIntrinsicDimensionsImplementation(image, positioningAreaSize, scaleByUsedZoom); }
    void removeOutOfFlowBoxesIfNeededOnStyleChange(RenderBoxModelObject& renderer, RenderBlock& delegateBlock, const Style::ComputedStyle& oldStyle, const Style::ComputedStyle& newStyle) final { ++s_counters.operations; return renderer.removeOutOfFlowBoxesIfNeededOnStyleChangeImplementation(delegateBlock, oldStyle, newStyle); }
};
void installRenderBoxModelLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderBoxModelLayoutClient>(adoptRef(*new IntegratedRenderBoxModelLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}
} // namespace WebCore
