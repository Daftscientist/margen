// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "InlineFormattingContextAdapter.h"

#include "BlockFormattingContext.h"
#include "BlockFormattingState.h"
#include "BlockLayoutState.h"
#include "FormattingGeometry.h"
#include "InlineDisplayContent.h"
#include "InlineFormattingConstraints.h"
#include "InlineFormattingContext.h"
#include "InlineLayoutState.h"
#include "LayoutBoxGeometry.h"
#include "LayoutChildIterator.h"
#include "LayoutContainingBlockChainIterator.h"
#include "LayoutContext.h"
#include "LayoutElementBox.h"
#include "LayoutInlineTextBox.h"
#include "LayoutState.h"
#include "PlacedFloats.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "TableWrapperBlockFormattingContext.h"
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/StringView.h>

namespace WebCore {
namespace Layout {

WTF_MAKE_TZONE_ALLOCATED_IMPL(InlineFormattingContextAdapter);

InlineContentLayout::InlineContentLayout() = default;
InlineContentLayout::~InlineContentLayout() = default;

InlineFormattingContextAdapter::InlineFormattingContextAdapter(const ElementBox& formattingContextRoot, LayoutState& layoutState)
    : FormattingContext(formattingContextRoot, layoutState)
{
    ASSERT(formattingContextRoot.establishesInlineFormattingContext());
}

// The nearest containing block that establishes a block formatting context: the context whose floats intrude into the
// lines of a root that does not establish one itself.
static const ElementBox& enclosingBlockFormattingContextRoot(const ElementBox& root)
{
    for (auto& containingBlock : containingBlockChain(root)) {
        if (containingBlock.establishesBlockFormattingContext())
            return containingBlock;
    }
    RELEASE_ASSERT_NOT_REACHED();
}

// Where the border box of `box` is, relative to the border box of its containing block `ancestor`.
static LayoutSize offsetFromAncestor(const Box& box, const ElementBox& ancestor, const LayoutState& layoutState)
{
    auto offset = LayoutSize { };
    for (const Box* current = &box; current != &ancestor; current = &FormattingContext::containingBlock(*current))
        offset += toLayoutSize(BoxGeometry::borderBoxTopLeft(layoutState.geometryForBox(*current)));
    return offset;
}

static BoxGeometry movedBy(const PlacedFloats::Item& item, LayoutSize offset)
{
    auto geometry = item.boxGeometry();
    geometry.setTopLeft(item.absoluteBorderBoxRect().topLeft() + offset);
    return geometry;
}

void InlineFormattingContextAdapter::layoutInFlowContent(const ConstraintsForInFlowContent& constraints)
{
    auto& root = this->root();
    auto& layoutState = this->layoutState();

    updateInlineLevelBoxGeometries(constraints.horizontal().logicalWidth, GeometryMode::Layout);

    // The inline formatting context places floats in its root's coordinates, as it does under the render tree
    // integration, where every block container with inline content is its own float root. A root that establishes a
    // block formatting context keeps its floats in that context; otherwise the floats of the enclosing context are
    // copied in (moved into the root's coordinates) and the floats the lines place are handed back to it afterwards.
    auto establishesBlockFormattingContext = root.establishesBlockFormattingContext();
    auto localFloats = PlacedFloats { root };
    auto& placedFloats = establishesBlockFormattingContext ? layoutState.ensureBlockFormattingState(root).placedFloats() : localFloats;
    CheckedPtr<const ElementBox> outerRoot;
    auto offsetInOuterRoot = LayoutSize { };
    if (!establishesBlockFormattingContext) {
        outerRoot = &enclosingBlockFormattingContextRoot(root);
        offsetInOuterRoot = offsetFromAncestor(root, *outerRoot, layoutState);
        for (auto& item : layoutState.formattingStateForBlockFormattingContext(*outerRoot).placedFloats().list()) {
            auto position = item.isStartPositioned() ? PlacedFloats::Item::Position::Start : PlacedFloats::Item::Position::End;
            auto geometry = movedBy(item, -offsetInOuterRoot);
            placedFloats.add({ position, geometry, BoxGeometry::borderBoxTopLeft(geometry), RefPtr { item.shape() } });
        }
    }

    auto& rootGeometry = layoutState.geometryForBox(root);
    // The root's height is not known yet (it depends on these lines); only its width takes part in placing content
    // (right-to-left and vertical writing modes, which this adapter does not handle yet, need the rest).
    auto inlineConstraints = ConstraintsForInlineContent { constraints, constraints.horizontal().logicalLeft, LayoutSize { rootGeometry.borderBoxWidth(), 0_lu } };
    auto parentBlockLayoutState = BlockLayoutState { placedFloats, { } };
    auto inlineFormattingContext = InlineFormattingContext { root, layoutState, parentBlockLayoutState };
    // Lay the content out from scratch: the item list is kept between layouts, the line geometry is not.
    layoutState.inlineContentCache(root).resetMinimumMaximumContentSizes();

    auto contentLayout = makeUnique<InlineContentLayout>();
    contentLayout->result = inlineFormattingContext.layout(inlineConstraints);
    contentLayout->clearGapBeforeFirstLine = inlineFormattingContext.layoutState().clearGapBeforeFirstLine();
    contentLayout->clearGapAfterLastLine = inlineFormattingContext.layoutState().clearGapAfterLastLine();
    layoutState.setInlineContentLayout(root, WTF::move(contentLayout));

    if (outerRoot) {
        auto& outerFloats = layoutState.formattingStateForBlockFormattingContext(*outerRoot).placedFloats();
        for (auto& item : localFloats.list()) {
            CheckedPtr floatBox = item.layoutBox();
            if (!floatBox)
                continue; // One of the floats copied in above.
            outerFloats.remove(*floatBox);
            auto position = item.isStartPositioned() ? PlacedFloats::Item::Position::Start : PlacedFloats::Item::Position::End;
            outerFloats.add({ *floatBox, position, movedBy(item, offsetInOuterRoot), BoxGeometry::borderBoxTopLeft(item.boxGeometry()), item.placedByLine() });
        }
    }
}

IntrinsicWidthConstraints InlineFormattingContextAdapter::computedIntrinsicWidthConstraints()
{
    auto& root = this->root();
    auto& layoutState = this->layoutState();
    // Measuring measures every atomic inline-level box and float inside twice, so without this the time would double with each
    // inline-block inside another.
    auto* blockFormattingState = root.establishesBlockFormattingContext() ? &layoutState.ensureBlockFormattingState(root) : nullptr;
    if (blockFormattingState) {
        if (auto constraints = blockFormattingState->intrinsicWidthConstraints())
            return *constraints;
    }
    auto noFloats = PlacedFloats { root };
    auto parentBlockLayoutState = BlockLayoutState { noFloats, { } };

    // The line builder reads one geometry per atomic inline-level box, so the minimum and the maximum content widths are
    // measured in two passes, each with the boxes sized for it.
    auto measure = [&](GeometryMode mode) {
        updateInlineLevelBoxGeometries({ }, mode);
        layoutState.inlineContentCache(root).resetMinimumMaximumContentSizes();
        auto inlineFormattingContext = InlineFormattingContext { root, layoutState, parentBlockLayoutState };
        return mode == GeometryMode::MinimumContent ? inlineFormattingContext.minimumContentSize() : inlineFormattingContext.maximumContentSize();
    };
    auto minimum = measure(GeometryMode::MinimumContent);
    auto maximum = measure(GeometryMode::MaximumContent);
    layoutState.inlineContentCache(root).resetMinimumMaximumContentSizes();
    auto constraints = IntrinsicWidthConstraints { minimum, std::max(minimum, maximum) };
    if (blockFormattingState)
        blockFormattingState->setIntrinsicWidthConstraints(constraints);
    return constraints;
}

static const InlineDisplay::Line* lastLineWithInFlowContent(const InlineDisplay::Lines& lines)
{
    // Lines with floats or out-of-flow boxes only do not count towards the content height.
    for (auto index = lines.size(); index--;) {
        if (lines[index].hasContentfulInFlowBox())
            return &lines[index];
    }
    return lines.isEmpty() ? nullptr : &lines.first();
}

LayoutUnit InlineFormattingContextAdapter::usedContentHeight() const
{
    auto& root = this->root();
    auto& layoutState = this->layoutState();
    auto* contentLayout = layoutState.inlineContentLayout(root);
    auto top = std::optional<LayoutUnit> { };
    auto bottom = std::optional<LayoutUnit> { };
    if (contentLayout && contentLayout->result && !contentLayout->result->displayContent.lines.isEmpty()) {
        auto& lines = contentLayout->result->displayContent.lines;
        top = LayoutUnit { lines.first().lineBoxLogicalRect().y() };
        bottom = LayoutUnit { lastLineWithInFlowContent(lines)->lineBoxLogicalRect().maxY() + contentLayout->clearGapBeforeFirstLine + contentLayout->clearGapAfterLastLine };
    }

    // 10.6.7 'Auto' heights for block formatting context roots: the floats of the context extend the height.
    if (root.establishesBlockFormattingContext()) {
        auto& placedFloats = layoutState.formattingStateForBlockFormattingContext(root).placedFloats();
        if (auto floatBottom = placedFloats.lowestPositionOnBlockAxis()) {
            auto contentTop = top.value_or(layoutState.geometryForBox(root).contentBoxTop());
            top = contentTop;
            bottom = std::max(*floatBottom, bottom.value_or(*floatBottom));
        }
    }
    if (!top || !bottom)
        return { };
    return std::max(0_lu, *bottom - *top);
}

// An estimate made before layout: any in-flow child other than collapsible white space may produce a line with content.
static bool mayHaveContentThatMakesALine(const ElementBox& container)
{
    for (auto& child : childrenOfType<Box>(container)) {
        if (!child.isInFlow())
            continue;
        if (auto* textBox = dynamicDowncast<InlineTextBox>(child)) {
            if (!textBox->style().collapseWhiteSpace() || !StringView { textBox->content() }.containsOnly<isASCIIWhitespace<char16_t>>())
                return true;
            continue;
        }
        return true;
    }
    return false;
}

bool InlineFormattingContextAdapter::isEmptyForMarginCollapsing(const ElementBox& root, const LayoutState& layoutState)
{
    ASSERT(root.establishesInlineFormattingContext());
    // CSS 2.2, 9.4.2: line boxes that contain no text, no preserved white space, no inline elements with non-zero
    // margins, padding or borders and no other in-flow content are treated as zero-height line boxes, and as not
    // existing for margin collapsing.
    if (auto* contentLayout = layoutState.inlineContentLayout(root)) {
        if (!contentLayout->result)
            return true;
        for (auto& line : contentLayout->result->displayContent.lines) {
            if (line.hasContentfulInFlowBox())
                return false;
        }
        return true;
    }
    // Not laid out yet (margins are estimated before layout when floats need a position).
    return !mayHaveContentThatMakesALine(root);
}

void InlineFormattingContextAdapter::layoutBoxWithOwnFormattingContext(const ElementBox& box, LayoutState& layoutState)
{
    auto& containingBlock = FormattingContext::containingBlock(box);
    auto containingBlockFormattingContext = LayoutContext::createFormattingContext(containingBlock, layoutState);
    auto geometry = FormattingGeometry { *containingBlockFormattingContext };
    auto& containingBlockGeometry = layoutState.geometryForBox(containingBlock);
    auto horizontalConstraints = HorizontalConstraints { containingBlockGeometry.contentBoxLeft(), containingBlockGeometry.contentBoxWidth() };
    auto& boxGeometry = layoutState.ensureGeometryForBox(box);

    boxGeometry.setBorder(geometry.computedBorder(box));
    boxGeometry.setPadding(geometry.computedPadding(box, horizontalConstraints.logicalWidth));

    auto contentWidthAndMargin = [&]() -> ContentWidthAndMargin {
        if (box.isFloatingPositioned())
            return geometry.floatingContentWidthAndMargin(box, horizontalConstraints, { });
        if (box.isReplacedBox())
            return geometry.inlineReplacedContentWidthAndMargin(box, horizontalConstraints, { }, { });
        // 10.3.9 'Inline-block', non-replaced elements in normal flow: as for floats, auto margins are zero and an
        // auto width is the shrink-to-fit width.
        auto computedMargin = geometry.computedHorizontalMargin(box, horizontalConstraints);
        auto usedMargin = UsedHorizontalMargin { computedMargin.start.value_or(0_lu), computedMargin.end.value_or(0_lu) };
        if (auto width = geometry.computedWidth(box, horizontalConstraints.logicalWidth))
            return { *width, usedMargin };
        auto availableWidth = horizontalConstraints.logicalWidth - usedMargin.start - usedMargin.end - boxGeometry.horizontalBorderAndPadding();
        return { geometry.shrinkToFitWidth(box, availableWidth), usedMargin };
    }();
    auto contentWidth = contentWidthAndMargin.contentWidth;
    // The size of a replaced box has its minimum and maximum applied already (FormattingGeometry::usedReplacedContentSize).
    if (!box.isReplacedBox()) {
        if (auto maxWidth = geometry.computedMaxWidth(box, horizontalConstraints.logicalWidth))
            contentWidth = std::min(contentWidth, *maxWidth);
        if (auto minWidth = geometry.computedMinWidth(box, horizontalConstraints.logicalWidth))
            contentWidth = std::max(contentWidth, *minWidth);
    }
    boxGeometry.setContentBoxWidth(contentWidth);
    boxGeometry.setHorizontalMargin({ contentWidthAndMargin.usedMargin.start, contentWidthAndMargin.usedMargin.end });

    if (box.hasInFlowOrFloatingChild() && layoutState.canLayOutContentOf(box)) {
        // The line builder may ask for the same box again (a line that is built once more after a float took room beside it).
        if (box.establishesBlockFormattingContext())
            layoutState.ensureBlockFormattingState(box).placedFloats().clear();
        auto formattingContext = LayoutContext::createFormattingContext(box, layoutState);
        if (box.isTableWrapperBox())
            downcast<TableWrapperBlockFormattingContext>(*formattingContext).setHorizontalConstraintsIgnoringFloats(horizontalConstraints);
        formattingContext->layoutInFlowContent(geometry.constraintsForInFlowContent(box));
    }

    auto contentHeightAndMargin = [&] {
        if (box.isReplacedBox())
            return geometry.inlineReplacedContentHeightAndMargin(box, horizontalConstraints, { }, { });
        // Floats and inline-blocks alike (10.6.6 'Complicated cases').
        return geometry.complicatedCases(box, horizontalConstraints, { });
    }();
    auto contentHeight = contentHeightAndMargin.contentHeight;
    if (!box.isReplacedBox()) {
        if (auto maxHeight = geometry.computedMaxHeight(box))
            contentHeight = std::min(contentHeight, *maxHeight);
        if (auto minHeight = geometry.computedMinHeight(box))
            contentHeight = std::max(contentHeight, *minHeight);
    }
    boxGeometry.setContentBoxHeight(contentHeight);
    boxGeometry.setVerticalMargin({ contentHeightAndMargin.nonCollapsedMargin.before, contentHeightAndMargin.nonCollapsedMargin.after });

    // Now that the size of the box is known, the out-of-flow descendants it is the block formatting context root of are placed, as
    // BlockFormattingContext does for the roots in its own flow.
    if (box.hasChild() && box.establishesBlockFormattingContext() && layoutState.canLayOutContentOf(box))
        BlockFormattingContext { box, layoutState.ensureBlockFormattingState(box) }.layoutOutOfFlowContent(geometry.constraintsForOutOfFlowContent(box));
}

void InlineFormattingContextAdapter::updateInlineLevelBoxGeometries(LayoutUnit availableWidth, GeometryMode mode)
{
    auto& layoutState = this->layoutState();
    auto geometry = FormattingGeometry { *this };
    auto horizontalConstraints = HorizontalConstraints { 0_lu, availableWidth };

    // The inline-level descendants of the root, down through inline boxes (whose content takes part in these lines),
    // but not into atomic inline-level boxes, floats or out-of-flow boxes (each has its own formatting context).
    Vector<CheckedRef<const ElementBox>> containers { root() };
    while (!containers.isEmpty()) {
        auto container = containers.takeLast();
        for (auto& child : childrenOfType<Box>(container.get())) {
            auto* elementBox = dynamicDowncast<ElementBox>(child);
            if (!elementBox)
                continue; // Text is measured by the line builder.
            auto& boxGeometry = layoutState.ensureGeometryForBox(*elementBox);

            if (elementBox->isLineBreakBox()) {
                boxGeometry.reset();
                continue;
            }

            auto computedMargin = geometry.computedHorizontalMargin(*elementBox, horizontalConstraints);
            auto horizontalMargin = BoxGeometry::HorizontalEdges { computedMargin.start.value_or(0_lu), computedMargin.end.value_or(0_lu) };
            auto border = geometry.computedBorder(*elementBox);
            auto padding = geometry.computedPadding(*elementBox, availableWidth);

            if (elementBox->isInlineBox() && elementBox->isInFlow()) {
                boxGeometry.setHorizontalMargin(horizontalMargin);
                boxGeometry.setBorder(border);
                boxGeometry.setPadding(padding);
                if (mode == GeometryMode::Layout) {
                    auto computedVerticalMargin = geometry.computedVerticalMargin(*elementBox, horizontalConstraints);
                    boxGeometry.setVerticalMargin({ computedVerticalMargin.before.value_or(0_lu), computedVerticalMargin.after.value_or(0_lu) });
                }
                containers.append(*elementBox);
                continue;
            }

            if (mode == GeometryMode::Layout) {
                // Floats and atomic inline-level boxes are laid out when the line builder reaches them
                // (LayoutState::layoutWithFormattingContextForBox, see layoutBoxWithOwnFormattingContext). Out-of-flow
                // boxes are laid out by the block formatting context once the lines are done; the lines need their
                // margins, borders and padding for the static position.
                boxGeometry.setHorizontalMargin(horizontalMargin);
                boxGeometry.setBorder(border);
                boxGeometry.setPadding(padding);
                continue;
            }

            // Intrinsic widths: the line builder reads the box's border box width as its contribution.
            boxGeometry.setHorizontalMargin(horizontalMargin);
            boxGeometry.setBorder(border);
            boxGeometry.setPadding(padding);
            auto isReplacedBox = elementBox->isReplacedBox();
            auto contentWidth = isReplacedBox ? std::nullopt : geometry.computedWidth(*elementBox, availableWidth);
            if (!contentWidth) {
                auto constraints = IntrinsicWidthConstraints { };
                if (isReplacedBox)
                    constraints = geometry.replacedContentIntrinsicWidthConstraints(*elementBox);
                else if (elementBox->hasInFlowOrFloatingChild() && layoutState.canLayOutContentOf(*elementBox))
                    constraints = LayoutContext::createFormattingContext(*elementBox, layoutState)->computedIntrinsicWidthConstraints();
                contentWidth = mode == GeometryMode::MinimumContent ? constraints.minimum : constraints.maximum;
            }
            boxGeometry.setContentBoxWidth(*contentWidth);
            boxGeometry.setContentBoxHeight({ });
        }
    }
}

}
}
