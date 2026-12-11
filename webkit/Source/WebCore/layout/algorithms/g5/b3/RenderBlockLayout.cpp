/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2007 David Smith (catfish.man@gmail.com)
 * Copyright (C) 2003-2025 Apple Inc. All rights reserved.
 * Copyright (C) Research In Motion Limited 2010. All rights reserved.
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

#include "config.h"

#include "RenderBlock.h"

#include "AXNotificationSink.h"
#include "AnchorPositionEvaluator.h"
#include "BorderShape.h"
#include "ContainerNodeInlines.h"
#include "DocumentEditing.h"
#include "Element.h"
#include "ElementInlines.h"
#include "FloatQuad.h"
#include "FontCascadeInlines.h"
#include "HTMLNames.h"
#include "HTMLTextFormControlElement.h"
#include "HitTestLocation.h"
#include "HitTestResult.h"
#include "LayoutRepainter.h"
#include "LayoutScope.h"
#include "LocalFrameViewBase.h"
#include "Logging.h"
#include "LogicalSelectionOffsetCachesInlines.h"
#include "NodeRendererInlines.h"
#include "PositionedLayoutConstraints.h"
#include "RelayoutScopeForScrollbarChange.h"
#include "RenderBlockFlow.h"
#include "RenderBlockInlines.h"
#include "RenderBoxFragmentInfo.h"
#include "RenderBoxInlines.h"
#include "RenderButton.h"
#include "RenderChildIterator.h"
#include "RenderCombineText.h"
#include "RenderDeprecatedFlexibleBox.h"
#include "RenderElementStyleInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderFragmentedFlow.h"
#include "RenderGrid.h"
#include "RenderInline.h"
#include "RenderIterator.h"
#include "RenderLayer.h"
#include "RenderLayerScrollableArea.h"
#include "RenderLayoutState.h"
#include "RenderListMarker.h"
#include "RenderMenuList.h"
#include "RenderObjectInlines.h"
#include "RenderTableCell.h"
#include "RenderTextControl.h"
#include "RenderTextFragment.h"
#include "RenderView.h"
#include "ScrollbarUpdateScope.h"
#include "Settings.h"
#include "ShadowRoot.h"
#include "ShapeOutsideInfo.h"
#include "StyleComputedValueAdapter.h"
#include "StyleContainmentCheckerInlines.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StylePrimitiveNumericTypes+EvaluationMinimum.h"
#include "TransformState.h"
#include "VisibleSelection.h"
#include <WebCore/G4AnchorScrollSnapshots.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/SetForScope.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/TextStream.h>

#include <WebCore/RenderBlockStageClients.h>
#if USE(THEME_ADWAITA)
#include "StyleThemeAdwaita.h"
#endif
namespace WebCore {
using namespace HTMLNames;
using namespace WTF::Unicode;
using TrackedDescendantsMap = SingleThreadWeakHashMap<const RenderBlock, std::unique_ptr<TrackedRendererListHashSet>>;
using TrackedContainerMap = SingleThreadWeakHashMap<const RenderBox, SingleThreadWeakHashSet<const RenderBlock>>;







class OutOfFlowDescendantsMap {
public:
    void addDescendant(const RenderBlock& containingBlock, RenderBox& outOfFlowDescendant)
    {
        // Protect against double insert where a descendant would end up with multiple containing blocks.
        auto previousContainingBlock = m_containerMap.get(outOfFlowDescendant);
        if (previousContainingBlock && previousContainingBlock != &containingBlock) {
            if (auto* descendants = m_descendantsMap.get(*previousContainingBlock))
                descendants->remove(outOfFlowDescendant);
        }

        auto& descendants = m_descendantsMap.ensure(containingBlock, [] {
            return makeUnique<TrackedRendererListHashSet>();
        }).iterator->value;

        auto isNewEntry = false;
        if (!is<RenderView>(containingBlock) || descendants->isEmptyIgnoringNullReferences())
            isNewEntry = descendants->add(outOfFlowDescendant).isNewEntry;
        else if (outOfFlowDescendant.isFixedPositioned() || isInTopLayerOrBackdrop(outOfFlowDescendant.style(), outOfFlowDescendant.element()))
            isNewEntry = descendants->appendOrMoveToLast(outOfFlowDescendant).isNewEntry;
        else {
            auto ensureLayoutDependentBoxPosition = [&] {
                // RenderView is a special containing block as it may hold both absolute and fixed positioned containing blocks.
                // When a fixed positioned box is also a descendant of an absolute positioned box anchored to the RenderView,
                // we have to make sure that the absolute positioned box is inserted before the fixed box to follow
                // block layout dependency.
                for (auto it = descendants->begin(); it != descendants->end(); ++it) {
                    if (it->isFixedPositioned()) {
                        isNewEntry = descendants->insertBefore(it, outOfFlowDescendant).isNewEntry;
                        return;
                    }
                }
                isNewEntry = descendants->appendOrMoveToLast(outOfFlowDescendant).isNewEntry;
            };
            ensureLayoutDependentBoxPosition();
        }

        if (!isNewEntry) {
            ASSERT(m_containerMap.contains(outOfFlowDescendant));
            return;
        }
        m_containerMap.set(outOfFlowDescendant, containingBlock);
    }

    void removeDescendant(const RenderBox& outOfFlowDescendant)
    {
        auto containingBlock = m_containerMap.take(outOfFlowDescendant);
        if (!containingBlock)
            return;

        auto descendantsIterator = m_descendantsMap.find(*containingBlock.get());
        ASSERT(descendantsIterator != m_descendantsMap.end());
        if (descendantsIterator == m_descendantsMap.end())
            return;

        auto& descendants = descendantsIterator->value;
        ASSERT(descendants->contains(const_cast<RenderBox&>(outOfFlowDescendant)));

        descendants->remove(const_cast<RenderBox&>(outOfFlowDescendant));
        if (descendants->isEmptyIgnoringNullReferences())
            m_descendantsMap.remove(descendantsIterator);
    }
    
    void removeContainingBlock(const RenderBlock& containingBlock)
    {
        auto descendants = m_descendantsMap.take(containingBlock);
        if (!descendants)
            return;

        for (auto& renderer : *descendants)
            m_containerMap.remove(renderer);
    }
    
    TrackedRendererListHashSet* NODELETE positionedRenderers(const RenderBlock& containingBlock) const
    {
        return m_descendantsMap.get(containingBlock);
    }

private:
    using DescendantsMap = SingleThreadWeakHashMap<const RenderBlock, std::unique_ptr<TrackedRendererListHashSet>>;
    using ContainerMap = SingleThreadWeakHashMap<const RenderBox, SingleThreadWeakPtr<const RenderBlock>>;
    
    DescendantsMap m_descendantsMap;
    ContainerMap m_containerMap;
};

// State is owned by the layout family of one services context, never by a
// renderer or by the registry. Weak registry entries only find that context.
class BlockTrackingState : public RefCounted<BlockTrackingState>, public CanMakeWeakPtr<BlockTrackingState> {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(BlockTrackingState);
public:
    std::unique_ptr<TrackedDescendantsMap> percentHeightDescendantsMap;
    std::unique_ptr<TrackedContainerMap> percentHeightContainerMap;
    OutOfFlowDescendantsMap outOfFlowDescendants;
};
struct BlockTrackingEntry {
    WeakPtr<RenderStageServices> services;
    WeakPtr<BlockTrackingState> state;
};
static Vector<BlockTrackingEntry>& blockTrackingEntries()
{
    static NeverDestroyed<Vector<BlockTrackingEntry>> entries;
    return entries;
}
static BlockTrackingState& blockTrackingState(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    for (auto& entry : blockTrackingEntries()) {
        if (entry.services.get() == services && entry.state)
            return *entry.state;
    }
    RELEASE_ASSERT_NOT_REACHED();
}
static OutOfFlowDescendantsMap& NODELETE outOfFlowDescendantsMap(const RenderObject& renderer)
{
    return blockTrackingState(renderer).outOfFlowDescendants;
}


static void insertIntoTrackedRendererMaps(const RenderBlock& container, RenderBox& descendant)
{
    auto& state = blockTrackingState(container);
    auto& percentHeightDescendantsMap = state.percentHeightDescendantsMap;
    auto& percentHeightContainerMap = state.percentHeightContainerMap;
    if (!percentHeightDescendantsMap) {
        percentHeightDescendantsMap = makeUnique<TrackedDescendantsMap>();
        percentHeightContainerMap = makeUnique<TrackedContainerMap>();
    }
    
    auto& descendantSet = percentHeightDescendantsMap->ensure(container, [] {
        return makeUnique<TrackedRendererListHashSet>();
    }).iterator->value;

    bool added = descendantSet->add(descendant).isNewEntry;
    if (!added) {
#if ASSERT_ENABLED
        auto it = percentHeightContainerMap->find(descendant);
        ASSERT(it != percentHeightContainerMap->end());
        ASSERT(it->value.contains(container));
#endif
        return;
    }
    
    auto& containerSet = percentHeightContainerMap->add(descendant, SingleThreadWeakHashSet<const RenderBlock>()).iterator->value;
    ASSERT(!containerSet.contains(container));
    containerSet.add(container);
}

static void removeFromTrackedRendererMaps(RenderBox& descendant)
{
    auto& state = blockTrackingState(descendant);
    auto& percentHeightDescendantsMap = state.percentHeightDescendantsMap;
    auto& percentHeightContainerMap = state.percentHeightContainerMap;
    if (!percentHeightDescendantsMap)
        return;
    
    auto containerSet = percentHeightContainerMap->take(descendant);
    for (auto& container : containerSet) {
        // FIXME: Disabling this assert temporarily until we fix the layout
        // bugs associated with positioned objects not properly cleared from
        // their ancestor chain before being moved. See webkit bug 93766.
        // ASSERT(descendant->isDescendantOf(container));
        auto descendantsMapIterator = percentHeightDescendantsMap->find(container);
        ASSERT(descendantsMapIterator != percentHeightDescendantsMap->end());
        if (descendantsMapIterator == percentHeightDescendantsMap->end())
            continue;
        auto& descendantSet = descendantsMapIterator->value;
        ASSERT(descendantSet->contains(descendant));
        descendantSet->remove(descendant);
        if (descendantSet->isEmptyIgnoringNullReferences())
            percentHeightDescendantsMap->remove(descendantsMapIterator);
    }
}



static bool canComputeFragmentRangeForBox(const RenderBlock& parentBlock, const RenderBox& childBox, const RenderFragmentedFlow& enclosingFragmentedFlow)
{
    if (!enclosingFragmentedFlow.hasFragments())
        return false;

    if (!childBox.canHaveOutsideFragmentRange())
        return false;

    return enclosingFragmentedFlow.hasCachedFragmentRangeForBox(parentBlock);
}

static inline void markRendererAndParentForLayout(RenderBox& renderer)
{
    renderer.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
    if (renderer.shouldInvalidateContentWidths())
        renderer.invalidateContentLogicalWidths(MarkingBehavior::MarkOnlyThis);
    auto* parentBlock = RenderObject::containingBlockForPositionType(PositionType::Static, renderer);
    if (!parentBlock) {
        ASSERT_NOT_REACHED();
        return;
    }
    // Parent has to be mark for layout to run static positioning on the out-of-flow content.
    parentBlock->setChildNeedsLayout();
}

static bool canContainDescendantScrollbarChanges(const RenderBlock& renderBlock, const LocalFrameViewLayoutContext& layoutContext)
{
    return layoutContext.subtreeScrollbarChangesState().has_value() && renderBlock.style().logicalWidth().isFixed();
}

static EnumSet<LogicalBoxAxis> sizesAffectedByScrollbarsForSubtreeRoot(const RenderBlock& renderBlock, const LocalFrameViewLayoutContext& layoutContext)
{
    if (renderBlock.isRenderView())
        return { };

    // FIXME: This list contains content that should be supported
    // but need additional invesigation to get working correctly.
    auto isSupportedForDescendantTracking = [&] {
        if (renderBlock.writingMode().computedTextDirection() == TextDirection::RTL)
            return false;
        return true;
    };
    if (!isSupportedForDescendantTracking())
        return { };

    if (layoutContext.subtreeScrollbarChangesState())
        return { };

    auto& style = renderBlock.style();
    auto& computedLogicalWidth = style.logicalWidth();
    if (computedLogicalWidth.isFixed())
        return { };

    if (computedLogicalWidth.isIntrinsic() || computedLogicalWidth.isMinIntrinsic())
        return LogicalBoxAxis::Inline;

    if (renderBlock.sizesLogicalWidthToFitContent())
        return LogicalBoxAxis::Inline;

    return { };
}

static inline bool NODELETE isDelayingUpdateScrollInfoAfterLayout(const RenderBlock& renderer)
{
    auto* transaction = renderer.view().frameView().layoutContext().updateScrollInfoAfterLayoutTransactionIfExists();
    // FIXME: https://bugs.webkit.org/show_bug.cgi?id=97937
    // Workaround for now. We cannot delay the scroll info for overflow
    // for items with opposite writing directions, as the contents needs
    // to overflow in that direction
    return transaction && transaction->nestedCount && !renderer.writingMode().isBlockFlipped();
};

bool RenderBlock::childrenPreventSelfCollapsingImplementation() const
{
    // Whether or not we collapse is dependent on whether all our normal flow children
    // are also self-collapsing.
    for (RenderBox* child = firstChildBox(); child; child = child->nextSiblingBox()) {
        if (child->isFloatingOrOutOfFlowPositioned())
            continue;
        if (!child->isSelfCollapsingBlock())
            return true;
    }
    return false;
}

bool RenderBlock::isSelfCollapsingBlockImplementation() const
{
    // We are not self-collapsing if we
    // (a) have a non-zero height according to layout (an optimization to avoid wasting time)
    // (b) are a table,
    // (c) have border/padding,
    // (d) have a min-height
    // (e) have specified that one of our margins can't collapse using a CSS extension

    if (isOutOfFlowPositioned())
        return false;

    auto minHeightIsPositive = [&] {
        return WTF::switchOn(style().logicalMinHeight(),
            [](const Style::MinimumSize::Fixed& fixedValue) {
                return fixedValue.isPositive();
            },
            [&](const Style::MinimumSize::Percentage& percentageValue) {
                return percentageValue.isPositive();
            },
            [&](const Style::PreferredSize::Calc&) {
                return true;
            },
            [](const CSS::Keyword::Stretch&) {
                return true;
            },
            [](const CSS::Keyword::WebkitFillAvailable&) {
                return true;
            },
            [](const auto&) {
                return false;
            }
        );
    };

    auto heightIsZeroOrAuto = [&] {
        auto handleNonZeroPercentageOrCalc = [&] {
            // While in quirks mode there's always a fixed height ancestor to resolve percent value against (ICB),
            // in standards mode we can only use the containing block.
            if (document().inQuirksMode())
                return false;
            CheckedPtr containingBlock = this->containingBlock();
            if (!containingBlock) {
                ASSERT_NOT_REACHED();
                return false;
            }
            return is<RenderView>(*containingBlock) || !containingBlock->style().logicalHeight().isFixed();
        };

        return WTF::switchOn(style().logicalHeight(),
            [&](const Style::PreferredSize::Fixed& fixedValue) {
                return fixedValue.isZero();
            },
            [&](const Style::PreferredSize::Percentage& percentageValue) {
                if (percentageValue.isZero())
                    return true;
                return handleNonZeroPercentageOrCalc();
            },
            [&](const Style::PreferredSize::Calc&) {
                return handleNonZeroPercentageOrCalc();
            },
            [](const CSS::Keyword::Auto&) {
                return true;
            },
// FIXME(GCC): Can be removed on Aug 9th, 2026 or later.
#if COMPILER(GCC) && (__GNUC__ < 13)
            [](auto const&) {
                return false;
            }
#else
            [](CSS::SpecificKeyword auto const&) {
                return false;
            }
#endif
        );
    };

    if (logicalHeight() > 0 || isRenderTable() || borderAndPaddingLogicalHeight() || minHeightIsPositive())
        return false;

    if (heightIsZeroOrAuto()) {
        // If the height is 0 or auto, then whether or not we are a self-collapsing block depends
        // on whether we have content that is all self-collapsing or not.
        return !createsNewFormattingContext() && !childrenPreventSelfCollapsing();
    }

    return false;
}

void RenderBlock::beginUpdateScrollInfoAfterLayoutTransactionImplementation()
{
    ++view().frameView().layoutContext().updateScrollInfoAfterLayoutTransaction().nestedCount;
}

void RenderBlock::endAndCommitUpdateScrollInfoAfterLayoutTransactionImplementation()
{
    auto* transaction = view().frameView().layoutContext().updateScrollInfoAfterLayoutTransactionIfExists();
    ASSERT(transaction);
    if (--transaction->nestedCount)
        return;

    // Calling RenderLayer::updateScrollInfoAfterLayout() may cause its associated block to layout again and
    // updates its scroll info (i.e. call RenderBlock::updateScrollInfoAfterLayout()). We decrement the nestedCount first
    // so that all subsequent calls to RenderBlock::updateScrollInfoAfterLayout() are dispatched immediately.
    // That is, to ensure that such subsequent calls aren't added to |transaction| while we are processing it.
    auto blocksToUpdate = copyToVector(transaction->blocks);
    transaction->blocks.clear();

    for (auto block : blocksToUpdate) {
        if (block->hasControlClip() && block->hasRenderOverflow())
            block->clearLayoutOverflow();
        if (block->hasNonVisibleOverflow())
            RelayoutScopeForScrollbarChange relayoutScope { *block, InOverflowRelayout::No };

        // The scrollbar relayout above may have re-dirtied out-of-flow descendants of ancestor containing blocks
        // (e.g. via prepareFlexItemForPositionedLayout). Process them now since those containing blocks have
        // already completed their own layoutOutOfFlowBoxes pass.
        for (CheckedPtr ancestor = block->parent(); ancestor && ancestor != this; ancestor = ancestor->parent()) {
            CheckedPtr renderBlock = dynamicDowncast<RenderBlock>(*ancestor);
            if (!renderBlock || !renderBlock->outOfFlowChildNeedsLayout())
                continue;
            renderBlock->layoutOutOfFlowBoxes(RelayoutChildren::No);
        }
    }
}

std::optional<ScrollbarUpdateScope> RenderBlock::updateScrollInfoAfterLayoutImplementation()
{
    auto hasNonVisibleOverflow = this->hasNonVisibleOverflow();

    if (isDelayingUpdateScrollInfoAfterLayout(*this)) {
        auto shouldUpdate = hasNonVisibleOverflow || hasControlClip();
        if (shouldUpdate) {
            view().frameView().layoutContext().updateScrollInfoAfterLayoutTransactionIfExists()->blocks.add(*this);
            return { };
        }
    }

    if (hasNonVisibleOverflow && layer())
        return layer()->updateScrollInfoAfterLayout();

    return { };
}

void RenderBlock::relayoutRenderBlockForScrollbarChangeImplementation(RenderBlock& block)
{
    if (block.sizesLogicalWidthToFitContent())
        block.invalidateContentLogicalWidths();
    block.setNeedsLayout(MarkingBehavior::MarkOnlyThis);
    auto scope = LayoutScope { block, InOverflowRelayout::Yes };
    block.layoutBlock(RelayoutChildren::Yes);
}

void RenderBlock::layoutImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;

    auto& layoutContext = this->layoutContext();

    // Table cells call layoutBlock directly, so don't add any logic here. Put code into layoutBlock().
    {
        auto scope = LayoutScope { *this };
        if (auto sizesAffectedForSubtreeRoot = sizesAffectedByScrollbarsForSubtreeRoot(*this, layoutContext)) {
            SubtreeScrollbarChangesStateScope subtreeScrollbarChangesStateScope(layoutContext, *this, sizesAffectedForSubtreeRoot);
            SubtreeScrollbarChangesHandler descendantScrollbarChangesHandler(*this);
            layoutBlock(RelayoutChildren::No);
        } else if (canContainDescendantScrollbarChanges(*this, layoutContext)) {
            SubtreeScrollbarChangesHandler descendantScrollbarChangesHandler(*this);
            layoutBlock(RelayoutChildren::No);
        } else
            layoutBlock(RelayoutChildren::No);
    }

    // It's safe to check for control clip here, since controls can never be table cells.
    // If we have a lightweight clip, there can never be any overflow from children.
    if (hasControlClip() && m_overflow && !isDelayingUpdateScrollInfoAfterLayout(*this))
        clearLayoutOverflow();

    invalidateBackgroundObscurationStatus();
}

void RenderBlock::preparePaginationBeforeBlockLayoutImplementation(RelayoutChildren& relayoutChildren)
{
    // Fragments changing widths can force us to relayout our children.
    if (CheckedPtr fragmentedFlow = enclosingFragmentedFlow())
        fragmentedFlow->logicalWidthChangedInFragmentsForBlock(*this, relayoutChildren);
}

bool RenderBlock::recomputeLogicalWidthImplementation()
{
    LayoutUnit oldWidth = logicalWidth();

    updateLogicalWidth();
    
    bool hasBorderOrPaddingLogicalWidthChanged = this->hasBorderOrPaddingLogicalWidthChanged();
    setShouldForceRelayoutChildren(false);

    return oldWidth != logicalWidth() || hasBorderOrPaddingLogicalWidthChanged;
}

void RenderBlock::layoutBlockImplementation(RelayoutChildren relayoutChildren, LayoutUnit pageLogicalHeight)
{
    UNUSED_PARAM(relayoutChildren);
    UNUSED_PARAM(pageLogicalHeight);
    ASSERT_NOT_REACHED();
}

void RenderBlock::computeInFlowOverflowImplementation(LayoutRect contentArea, OptionSet<ComputeOverflowOptions> options)
{
    clearOverflow();
    addOverflowFromInFlowChildren(options);

    if (hasPotentiallyScrollableOverflow() || isRenderView()) {
        if (!flippedContentBoxRect().contains(contentArea))
            ensureOverflow();
        if (hasRenderOverflow()) {
            m_overflow->addContentOverflow(contentArea);
            addLayoutOverflow(scrollablePaddingAreaOverflowRect());
        }
    }

    // Add visual overflow from box-shadow, border-image-outset and outline.
    addVisualEffectOverflow();

    // Add visual overflow from theme.
    addVisualOverflowFromTheme();
}

void RenderBlock::addOverflowFromOutOfFlowBoxesImplementation()
{
    TrackedRendererListHashSet* outOfFlowDescendants = outOfFlowBoxes();
    if (!outOfFlowDescendants)
        return;

    for (auto& outOfFlowBox : *outOfFlowDescendants) {
        // Fixed positioned elements don't contribute to layout overflow, since they don't scroll with the content.
        if (outOfFlowBox.isAbsolutelyPositioned())
            addOverflowFromContainedBox(outOfFlowBox);
    }
}

void RenderBlock::setLogicalLeftForChildImplementation(RenderBox& child, LayoutUnit logicalLeft, ApplyLayoutDeltaMode applyDelta)
{
    if (isHorizontalWritingMode()) {
        if (applyDelta == ApplyLayoutDelta)
            view().frameView().layoutContext().addLayoutDelta(LayoutSize(child.x() - logicalLeft, 0_lu));
        child.setX(logicalLeft);
    } else {
        if (applyDelta == ApplyLayoutDelta)
            view().frameView().layoutContext().addLayoutDelta(LayoutSize(0_lu, child.y() - logicalLeft));
        child.setY(logicalLeft);
    }
}

void RenderBlock::setLogicalTopForChildImplementation(RenderBox& child, LayoutUnit logicalTop, ApplyLayoutDeltaMode applyDelta)
{
    if (isHorizontalWritingMode()) {
        if (applyDelta == ApplyLayoutDelta)
            view().frameView().layoutContext().addLayoutDelta(LayoutSize(0_lu, child.y() - logicalTop));
        child.setY(logicalTop);
    } else {
        if (applyDelta == ApplyLayoutDelta)
            view().frameView().layoutContext().addLayoutDelta(LayoutSize(child.x() - logicalTop, 0_lu));
        child.setX(logicalTop);
    }
}

void RenderBlock::updateBlockChildDirtyBitsBeforeLayoutImplementation(RelayoutChildren relayoutChildren, RenderBox& child)
{
    if (child.isOutOfFlowPositioned())
        return;

    // FIXME: Technically percentage height objects only need a relayout if their percentage isn't going to be turned into
    // an auto value. Add a method to determine this, so that we can avoid the relayout.
    auto childHasRelativeHeight = [&] {
        auto& style = child.style();
        return style.height().isPercentOrCalculated() || style.minHeight().isPercentOrCalculated() || style.maxHeight().isPercentOrCalculated();
    };
    if (relayoutChildren == RelayoutChildren::Yes || (childHasRelativeHeight() && !isRenderView()))
        child.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);

    // If relayoutChildren is set and the child has percentage padding or an embedded content box, we also need to invalidate the childs pref widths.
    if (relayoutChildren == RelayoutChildren::Yes && child.shouldInvalidateContentWidths())
        child.invalidateContentLogicalWidths(MarkingBehavior::MarkOnlyThis);
}

void RenderBlock::simplifiedNormalFlowLayoutImplementation()
{
    ASSERT(!childrenInline());

    for (auto& box : childrenOfType<RenderBox>(*this)) {
        if (!box.isOutOfFlowPositioned())
            box.layoutIfNeeded();
    }
}

bool RenderBlock::canPerformSimplifiedLayoutImplementation() const
{
    if (selfNeedsLayout() || normalChildNeedsLayout() || outOfFlowChildNeedsStaticPositionLayout())
        return false;
    if (auto wasSkippedDuringLastLayout = wasSkippedDuringLastLayoutDueToContentVisibility(); wasSkippedDuringLastLayout && *wasSkippedDuringLastLayout)
        return false;
    if (layoutContext().isSkippedContentRootForLayout(*this) && (outOfFlowChildNeedsLayout() || canContainFixedPositionObjects()))
        return false;
    if (isSkippedContentRoot(*this) && firstChild() && firstChild()->wasSkippedDuringLastLayoutDueToContentVisibility())
        return false;
    return outOfFlowChildNeedsLayout() || needsSimplifiedNormalFlowLayout();
}

bool RenderBlock::simplifiedLayoutImplementation()
{
    if (!canPerformSimplifiedLayout())
        return false;

    LayoutStateMaintainer statePusher(*this, locationOffset(), isTransformed() || hasReflection() || writingMode().isBlockFlipped());
    bool didOutOfFlowMovement = false;
    if (needsOutOfFlowMovementLayout()) {
        if (!tryLayoutDoingOutOfFlowMovementOnly())
            return false;
        didOutOfFlowMovement = true;
    }

    // Lay out positioned descendants or objects that just need to recompute overflow.
    if (needsSimplifiedNormalFlowLayout())
        simplifiedNormalFlowLayout();

    // Make sure a forced break is applied after the content if we are a flow thread in a simplified layout.
    // This ensures the size information is correctly computed for the last auto-height fragment receiving content.
    if (CheckedPtr fragmentedFlow = dynamicDowncast<RenderFragmentedFlow>(*this))
        fragmentedFlow->applyBreakAfterContent(paddingBoxLogicalBottom());

    // Recompute our overflow information.
    // FIXME: Skip recalculation if we didn't actually relayout our in-flow boxes and don't have cached overflow.
    auto contentArea = hasRenderOverflow() ? m_overflow->contentArea() : flippedContentBoxRect();
    computeInFlowOverflow(contentArea, ComputeOverflowOptions::RecomputeFloats);

    // Lay out our positioned objects if our positioned child bit is set.
    // Also, if an absolute position element inside a relative positioned container moves, and the absolute element has a fixed position
    // child, neither the fixed element nor its container learn of the movement since outOfFlowChildNeedsLayout() is only marked as far as the
    // relative positioned container. So if we can have fixed pos objects in our positioned objects list check if any of them
    // are statically positioned and thus need to move with their absolute ancestors.
    bool canContainFixedPosObjects = canContainFixedPositionObjects();
    if (outOfFlowChildNeedsLayout() || canContainFixedPosObjects)
        layoutOutOfFlowBoxes(RelayoutChildren::No, !outOfFlowChildNeedsLayout() && canContainFixedPosObjects);
    addOverflowFromOutOfFlowBoxes();

    // Transform-origin depends on box size. When simplified layout doesn't change our
    // dimensions, the transform computed in styleChanged() is still valid.
    // However, tryLayoutDoingOutOfFlowMovementOnly() may change our height, requiring a
    // transform update.
    if (didOutOfFlowMovement)
        updateLayerTransform();

    {
        RelayoutScopeForScrollbarChange relayoutScope { *this, InOverflowRelayout::No };
    }
    clearNeedsLayout();
    return true;
}

void RenderBlock::markFixedPositionBoxForLayoutIfNeededImplementation(RenderBox& positionedChild)
{
    if (positionedChild.style().position() != PositionType::Fixed)
        return;

    bool hasStaticBlockPosition = positionedChild.style().hasStaticBlockPosition(isHorizontalWritingMode());
    bool hasStaticInlinePosition = positionedChild.style().hasStaticInlinePosition(isHorizontalWritingMode());
    if (!hasStaticBlockPosition && !hasStaticInlinePosition)
        return;

    auto* parent = positionedChild.parent();
    while (parent && !is<RenderView>(*parent) && parent->style().position() != PositionType::Absolute)
        parent = parent->parent();
    if (!parent || parent->style().position() != PositionType::Absolute)
        return;

    if (hasStaticInlinePosition) {
        LogicalExtentComputedValues computedValues;
        positionedChild.computeLogicalWidth(computedValues);
        LayoutUnit newLeft = computedValues.position;
        if (newLeft != positionedChild.logicalLeft())
            positionedChild.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
    } else if (hasStaticBlockPosition) {
        auto logicalTop = positionedChild.logicalTop();
        if (logicalTop != positionedChild.computeLogicalHeight(positionedChild.logicalHeight(), logicalTop).position)
            positionedChild.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
    }
}

std::pair<LayoutUnit, LayoutUnit> RenderBlock::intrinsicLogicalMarginStartAndEndImplementation(const RenderBox& child) const
{
    // A margin has three types: fixed, percentage, and auto (variable).
    // Auto and percentage margins become 0 when computing min/max width.
    // Fixed margins can be added in as is.
    // For calc() expressions like calc(10% + 100px), the percentage resolves to 0
    // and only the fixed part contributes.
    auto& marginStart = child.style().marginStart(writingMode());
    auto& marginEnd = child.style().marginEnd(writingMode());
    auto startValue = LayoutUnit { };
    auto endValue = LayoutUnit { };
    if (!marginStart.isAuto() && !shouldTrimChildMargin(Style::MarginTrimSide::InlineStart, child))
        startValue = Style::evaluateMinimum<LayoutUnit>(marginStart, 0_lu, child.style().usedZoomForLength());
    if (!marginEnd.isAuto() && !shouldTrimChildMargin(Style::MarginTrimSide::InlineEnd, child))
        endValue = Style::evaluateMinimum<LayoutUnit>(marginEnd, 0_lu, child.style().usedZoomForLength());
    return { startValue, endValue };
}

void RenderBlock::layoutOutOfFlowBoxImplementation(RenderBox& outOfFlowBox, RelayoutChildren relayoutChildren, bool fixedPositionObjectsOnly)
{
    ASSERT(outOfFlowBox.isOutOfFlowPositioned());

    if (layoutContext().isSkippedContentRootForLayout(*this)) {
        outOfFlowBox.clearNeedsLayoutForSkippedContent();
        return;
    }

    estimateFragmentRangeForBoxChild(outOfFlowBox);

    // A fixed position element with an absolute positioned ancestor has no way of knowing if the latter has changed position. So
    // if this is a fixed position element, mark it for layout if it has an abspos ancestor and needs to move with that ancestor, i.e. 
    // it has static position.
    markFixedPositionBoxForLayoutIfNeeded(outOfFlowBox);
    if (fixedPositionObjectsOnly) {
        outOfFlowBox.layoutIfNeeded();
        return;
    }

    auto& outOfFlowBoxStyle = outOfFlowBox.style();
    // When a non-positioned block element moves, it may have positioned children that are implicitly positioned relative to the
    // non-positioned block.  Rather than trying to detect all of these movement cases, we just always lay out positioned
    // objects that are positioned implicitly like this.  Such objects are rare, and so in typical DHTML menu usage (where everything is
    // positioned explicitly) this should not incur a performance penalty.
    auto needsLayout = [&] {
        if (relayoutChildren == RelayoutChildren::Yes)
            return true;
        if (outOfFlowBox.parent() == this)
            return false;
        if (outOfFlowBoxStyle.hasStaticBlockPosition(isHorizontalWritingMode()))
            return true;
        if (outOfFlowBoxStyle.hasStaticInlinePosition(isHorizontalWritingMode())) {
            // FIXME: We could just set the logical left on this out-of-flow box since the box itself does not really need layout (we are just moving an out-of-flow renderer here).
            return outOfFlowBox.logicalLeft() != PositionedLayoutConstraints { outOfFlowBox, LogicalBoxAxis::Inline }.computedInlineStaticDistance();
        }
        return false;
    };
    if (needsLayout())
        outOfFlowBox.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);

    // If relayoutChildren is set and the child has percentage padding or an embedded content box, we also need to invalidate the childs pref widths.
    if (relayoutChildren == RelayoutChildren::Yes && outOfFlowBox.shouldInvalidateContentWidths())
        outOfFlowBox.invalidateContentLogicalWidths(MarkingBehavior::MarkOnlyThis);
    
    outOfFlowBox.markForPaginationRelayoutIfNeeded();
    
    // We don't have to do a full layout.  We just have to update our position. Try that first. If we have shrink-to-fit width
    // and we hit the available width constraint, the layoutIfNeeded() will catch it and do a full layout.
    if (outOfFlowBox.needsOutOfFlowMovementLayoutOnly() && outOfFlowBox.tryLayoutDoingOutOfFlowMovementOnly()) {
        if (Style::AnchorPositionEvaluator::isAnchorPositioned(outOfFlowBoxStyle))
            G4AnchorScrollSnapshots::captureScrollSnapshots(outOfFlowBox);
        outOfFlowBox.clearNeedsLayout();
    }

    // If we are paginated or in a line grid, compute a vertical position for our object now.
    // If it's wrong we'll lay out again.
    LayoutUnit oldLogicalTop;
    auto* layoutState = view().frameView().layoutContext().layoutState();
    bool needsBlockDirectionLocationSetBeforeLayout = outOfFlowBox.needsLayout() && layoutState && layoutState->needsBlockDirectionLocationSetBeforeLayout();
    if (needsBlockDirectionLocationSetBeforeLayout) {
        if (isHorizontalWritingMode() == outOfFlowBox.isHorizontalWritingMode())
            outOfFlowBox.updateLogicalHeight();
        else
            outOfFlowBox.updateLogicalWidth();
        oldLogicalTop = logicalTopForChild(outOfFlowBox);
    }

    outOfFlowBox.layoutIfNeeded();
    
    auto* parent = outOfFlowBox.parent();
    bool layoutChanged = false;
    if (auto* flexibleBox = dynamicDowncast<RenderFlexibleBox>(*parent); flexibleBox && flexibleBox->setStaticPositionForPositionedLayout(outOfFlowBox)) {
        // The static position of an abspos child of a flexbox depends on its size
        // (for example, they can be centered). So we may have to reposition the
        // item after layout.
        // FIXME: We could probably avoid a layout here and just reposition?
        layoutChanged = true;
    }

    // Lay out again if our estimate was wrong.
    if (layoutChanged || (needsBlockDirectionLocationSetBeforeLayout && logicalTopForChild(outOfFlowBox) != oldLogicalTop)) {
        outOfFlowBox.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
        outOfFlowBox.layoutIfNeeded();
    }

    if (updateFragmentRangeForBoxChild(outOfFlowBox)) {
        outOfFlowBox.setNeedsLayout(MarkingBehavior::MarkOnlyThis);
        outOfFlowBox.layoutIfNeeded();
    }
    
    if (layoutState && layoutState->isPaginated()) {
        if (CheckedPtr blockFlow = dynamicDowncast<RenderBlockFlow>(*this))
            blockFlow->adjustSizeContainmentChildForPagination(outOfFlowBox, outOfFlowBox.logicalTop());
    }
}

void RenderBlock::layoutOutOfFlowBoxesImplementation(RelayoutChildren relayoutChildren, bool fixedPositionObjectsOnly)
{
    auto* outOfFlowDescendants = outOfFlowBoxes();
    if (!outOfFlowDescendants)
        return;

    // Do not cache outOfFlowDescendants->end() in a local variable, since |outOfFlowDescendants| can be mutated
    // as it is walked. We always need to fetch the new end() value dynamically.
    for (auto& descendant : *outOfFlowDescendants)
        layoutOutOfFlowBox(descendant, relayoutChildren, fixedPositionObjectsOnly);
    setOutOfFlowChildNeedsLayoutBit(false);
}

void RenderBlock::markOutOfFlowBoxesForLayoutImplementation()
{
    auto* outOfFlowDescendants = outOfFlowBoxes();
    if (!outOfFlowDescendants)
        return;

    for (auto& descendant : *outOfFlowDescendants)
        descendant.setChildNeedsLayout();
}

void RenderBlock::markForPaginationRelayoutIfNeededImplementation()
{
    auto* layoutState = view().frameView().layoutContext().layoutState();
    if (needsLayout() || !layoutState || !layoutState->isPaginated())
        return;

    if (layoutState->pageLogicalHeightChanged() || (layoutState->pageLogicalHeight() && layoutState->pageLogicalOffset(this, logicalTop()) != pageLogicalOffset()))
        setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
}

TrackedRendererListHashSet* RenderBlock::outOfFlowBoxesImplementation() const
{
    return outOfFlowDescendantsMap(*this).positionedRenderers(*this);
}

void RenderBlock::addOutOfFlowBoxImplementation(RenderBox& outOfFlowBox)
{
    ASSERT(outOfFlowBox.isOutOfFlowPositioned());
    ASSERT(!isAnonymousBlock());

    outOfFlowBox.clearGridAreaContentSize();

    if (outOfFlowBox.isRenderFragmentedFlow())
        return;
    // FIXME: Find out if we can do this as part of outOfFlowBox.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis)
    if (outOfFlowBox.needsLayout()) {
        // We should turn this bit on only while in layout.
        ASSERT(outOfFlowChildNeedsLayout() || view().frameView().layoutContext().isInLayout());
        setOutOfFlowChildNeedsLayoutBit(true);
    }
    outOfFlowDescendantsMap(*this).addDescendant(*this, outOfFlowBox);
}

void RenderBlock::removeOutOfFlowBoxImplementation(const RenderBox& rendererToRemove)
{
    outOfFlowDescendantsMap(rendererToRemove).removeDescendant(rendererToRemove);
}

void RenderBlock::removeOutOfFlowBoxesImplementation(const RenderBlock* newContainingBlockCandidate, ContainingBlockState containingBlockState)
{
    auto* outOfFlowDescendants = outOfFlowBoxes();
    if (!outOfFlowDescendants)
        return;

    Vector<CheckedRef<RenderBox>, 16> renderersToRemove;
    if (!newContainingBlockCandidate) {
        // We don't form containing block for these boxes anymore (either through style change or internal render tree shuffle)
        for (auto& renderer : *outOfFlowDescendants) {
            renderersToRemove.append(renderer);

            markRendererAndParentForLayout(renderer);
            auto markNewContainingBlockForLayout = [&] {
                auto isAbsolutePositioned = renderer.isAbsolutelyPositioned();
                // During style change we can't tell which ancestor is going to be the final containing block, so let's just mark the new candidate dirty.
                auto* newContainingBlock = containingBlock();
                for (; newContainingBlock && (isAbsolutePositioned ? !newContainingBlock->canContainAbsolutelyPositionedObjects() : newContainingBlock->canContainFixedPositionObjects()); newContainingBlock = newContainingBlock->containingBlock()) { }
                if (newContainingBlock)
                    newContainingBlock->setNeedsLayout();
            };
            markNewContainingBlockForLayout();
        }
    } else if (containingBlockState == ContainingBlockState::NewContainingBlock) {
        // Some of the positioned boxes are getting transferred over to newContainingBlockCandidate.
        for (auto& renderer : *outOfFlowDescendants) {
            if (!renderer.isDescendantOf(newContainingBlockCandidate))
                continue;
            renderersToRemove.append(renderer);
            markRendererAndParentForLayout(renderer);
        }
    } else
        ASSERT_NOT_REACHED();

    for (auto& renderer : renderersToRemove)
        removeOutOfFlowBox(renderer);
}

void RenderBlock::addPercentHeightDescendantImplementation(RenderBox& descendant)
{
    insertIntoTrackedRendererMaps(*this, descendant);
}

void RenderBlock::removePercentHeightDescendantImplementation(RenderBox& descendant)
{
    // We query the map directly, rather than looking at style's
    // logicalHeight()/logicalMinHeight()/logicalMaxHeight() since those
    // can change with writing mode/directional changes.
    removeFromTrackedRendererMaps(descendant);
}

TrackedRendererListHashSet* RenderBlock::percentHeightDescendantsImplementation() const
{
    auto& percentHeightDescendantsMap = blockTrackingState(*this).percentHeightDescendantsMap;
    return percentHeightDescendantsMap ? percentHeightDescendantsMap->get(*this) : nullptr;
}

bool RenderBlock::hasPercentHeightContainerMap()
{
    for (auto& entry : blockTrackingEntries()) {
        if (entry.state && entry.state->percentHeightContainerMap)
            return true;
    }
    return false;
}

void RenderBlock::clearPercentHeightDescendantsFromImplementation(RenderBox& parent)
{
    auto& percentHeightContainerMap = blockTrackingState(parent).percentHeightContainerMap;
    if (!percentHeightContainerMap)
        return;

    for (RenderObject* child = parent.firstChild(); child; child = child->nextInPreOrder(&parent)) {
        if (CheckedPtr box = dynamicDowncast<RenderBox>(*child))
            removeFromTrackedRendererMaps(*box);
    }
}

bool RenderBlock::willStretchItemImplementation(const RenderBox& item, LogicalBoxAxis containingAxis, StretchingMode mode) const
{
    UNUSED_PARAM(item);
    UNUSED_PARAM(containingAxis);
    UNUSED_PARAM(mode);
    return false;
}

std::pair<LayoutUnit, LayoutUnit> RenderBlock::computeIntrinsicLogicalWidthsImplementation() const
{
    ASSERT(!childrenInline());

    auto minLogicalWidth = LayoutUnit { };
    auto maxLogicalWidth = LayoutUnit { };

    if (shouldApplySizeOrInlineSizeContainment()) {
        if (auto width = explicitIntrinsicInnerLogicalWidth()) {
            minLogicalWidth = width.value();
            maxLogicalWidth = width.value();
        }
    } else if (!shouldApplyInlineSizeContainment())
        std::tie(minLogicalWidth, maxLogicalWidth) = computeBlockIntrinsicLogicalWidths();

    maxLogicalWidth = std::max(minLogicalWidth, maxLogicalWidth);

    auto scrollbarWidth = intrinsicScrollbarLogicalWidthIncludingGutter();
    return { minLogicalWidth + scrollbarWidth, maxLogicalWidth + scrollbarWidth };
}

void RenderBlock::computeIntrinsicLogicalWidthContributionsImplementation()
{
    ASSERT(hasInvalidContentLogicalWidths());

    m_minContentLogicalWidthContribution = 0_lu;
    m_maxContentLogicalWidthContribution = 0_lu;

    auto& styleToUse = style();
    auto logicalWidth = overridingLogicalWidthForFlexBasisComputation().value_or(styleToUse.logicalWidth());
    if (auto fixedLogicalWidth = logicalWidth.tryFixed(); !isRenderTableCell() && fixedLogicalWidth && fixedLogicalWidth->isPositiveOrZero() && !(isDeprecatedFlexItem() && !static_cast<int>(fixedLogicalWidth->resolveZoom(style().usedZoomForLength())))) {
        m_minContentLogicalWidthContribution = adjustContentBoxLogicalWidthForBoxSizing(*fixedLogicalWidth);
        m_maxContentLogicalWidthContribution = m_minContentLogicalWidthContribution;
    } else if (logicalWidth.isMaxContent()) {
        std::tie(m_minContentLogicalWidthContribution, m_maxContentLogicalWidthContribution) = computeIntrinsicLogicalWidths();
        m_minContentLogicalWidthContribution = m_maxContentLogicalWidthContribution;
    } else if (shouldComputeLogicalWidthFromAspectRatio()) {
        m_maxContentLogicalWidthContribution = std::max(0_lu, computeLogicalWidthFromAspectRatio() - borderAndPaddingLogicalWidth());
        m_minContentLogicalWidthContribution = m_maxContentLogicalWidthContribution;
        applyAutomaticContentBasedMinimumSize(m_minContentLogicalWidthContribution, m_maxContentLogicalWidthContribution);
    } else
        std::tie(m_minContentLogicalWidthContribution, m_maxContentLogicalWidthContribution) = computeIntrinsicLogicalWidths();

    constrainIntrinsicLogicalWidthsByMinMax(m_minContentLogicalWidthContribution, m_maxContentLogicalWidthContribution);

    clearContentLogicalWidthsInvalidation();
}

std::pair<LayoutUnit, LayoutUnit> RenderBlock::computeBlockIntrinsicLogicalWidthsImplementation() const
{
    ASSERT(!shouldApplyInlineSizeContainment());
    auto* containingBlock = this->containingBlock();
    if (!containingBlock) {
        ASSERT_NOT_REACHED();
        return { };
    }

    auto [minLogicalWidth, maxLogicalWidth] = computeIntrinsicLogicalWidthsForFieldsetLegend();

    LayoutUnit floatLeftWidth;
    LayoutUnit floatRightWidth;
    auto nowrap = style().textWrapMode() == TextWrapMode::NoWrap && style().whiteSpaceCollapse() == WhiteSpaceCollapse::Collapse;
    for (auto& childBox : childrenOfType<RenderBox>(*this)) {
        // Positioned children don't affect the min/max width. Legends in fieldsets are skipped here
        // since they compute outside of any one layout system. Other children excluded from
        // normal layout are only used with block flows, so it's ok to calculate them here.
        if (childBox.isOutOfFlowPositioned() || childBox.isExcludedAndPlacedInBorder())
            continue;

        // Either the box itself of its content avoids floats.
        auto childAvoidsFloats = childBox.avoidsFloats() || (childBox.isAnonymousBlock() && childBox.childrenInline());
        if (childBox.isFloating() || childAvoidsFloats) {
            LayoutUnit floatTotalWidth = floatLeftWidth + floatRightWidth;
            auto childUsedClear = StyleComputedValueAdapter::usedClear(childBox);
            if (childUsedClear == UsedClear::Left || childUsedClear == UsedClear::Both) {
                maxLogicalWidth = std::max(floatTotalWidth, maxLogicalWidth);
                floatLeftWidth = 0.f;
            }
            if (childUsedClear == UsedClear::Right || childUsedClear == UsedClear::Both) {
                maxLogicalWidth = std::max(floatTotalWidth, maxLogicalWidth);
                floatRightWidth = 0.f;
            }
        }

        auto [marginStart, marginEnd] = intrinsicLogicalMarginStartAndEnd(childBox);
        auto margin = marginStart + marginEnd;

        auto [childMinContentLogicalWidth, childMaxContentLogicalWidth] = computeChildIntrinsicLogicalWidths(const_cast<RenderBox&>(childBox));

        auto logicalWidth = childMinContentLogicalWidth + margin;
        minLogicalWidth = std::max(logicalWidth, minLogicalWidth);

        // IE ignores tables for calculation of nowrap. Makes some sense.
        if (nowrap && !childBox.isRenderTable())
            maxLogicalWidth = std::max(logicalWidth, maxLogicalWidth);

        logicalWidth = childMaxContentLogicalWidth + margin;

        if (!childBox.isFloating()) {
            if (childAvoidsFloats) {
                // Determine a left and right max value based off whether or not the floats can fit in the
                // margins of the object.  For negative margins, we will attempt to overlap the float if the negative margin
                // is smaller than the float width.
                bool ltr = containingBlock->writingMode().isLogicalLeftInlineStart();
                LayoutUnit marginLogicalLeft = ltr ? marginStart : marginEnd;
                LayoutUnit marginLogicalRight = ltr ? marginEnd : marginStart;
                LayoutUnit maxLeft = marginLogicalLeft > 0 ? std::max(floatLeftWidth, marginLogicalLeft) : floatLeftWidth + marginLogicalLeft;
                LayoutUnit maxRight = marginLogicalRight > 0 ? std::max(floatRightWidth, marginLogicalRight) : floatRightWidth + marginLogicalRight;
                logicalWidth = childMaxContentLogicalWidth + maxLeft + maxRight;
                logicalWidth = std::max(logicalWidth, floatLeftWidth + floatRightWidth);
            } else
                maxLogicalWidth = std::max(floatLeftWidth + floatRightWidth, maxLogicalWidth);
            floatLeftWidth = 0.f;
            floatRightWidth = 0.f;
        }

        if (childBox.isFloating()) {
            if (StyleComputedValueAdapter::usedFloat(childBox) == UsedFloat::Left)
                floatLeftWidth += logicalWidth;
            else
                floatRightWidth += logicalWidth;
        } else
            maxLogicalWidth = std::max(logicalWidth, maxLogicalWidth);
    }

    // Always make sure these values are non-negative.
    minLogicalWidth = std::max(0_lu, minLogicalWidth);
    maxLogicalWidth = std::max(0_lu, maxLogicalWidth);

    maxLogicalWidth = std::max(floatLeftWidth + floatRightWidth, maxLogicalWidth);

    return { minLogicalWidth, maxLogicalWidth };
}

std::pair<LayoutUnit, LayoutUnit> RenderBlock::computeChildIntrinsicLogicalWidthsImplementation(RenderBox& childBox) const
{
    if (childBox.isHorizontalWritingMode() != isHorizontalWritingMode()) {
        // If the child is an orthogonal flow, child's height determines the width,
        // but the height is not available until layout.
        // http://dev.w3.org/csswg/css-writing-modes-3/#orthogonal-shrink-to-fit
        if (!childBox.needsLayout())
            return { childBox.logicalHeight(), childBox.logicalHeight() };
        auto& childBoxStyle = childBox.style();
        if (auto fixedChildBoxStyleLogicalWidth = childBoxStyle.logicalWidth().tryFixed(); childBox.shouldComputeLogicalHeightFromAspectRatio() && fixedChildBoxStyleLogicalWidth) {
            auto aspectRatioSize = blockSizeFromAspectRatio(
                childBox.horizontalBorderAndPaddingExtent(),
                childBox.verticalBorderAndPaddingExtent(),
                childBoxStyle.logicalAspectRatio(),
                childBoxStyle.boxSizingForAspectRatio(),
                LayoutUnit { fixedChildBoxStyleLogicalWidth->resolveZoom(childBoxStyle.usedZoomForLength()) },
                style().aspectRatio(),
                isRenderReplaced()
            );
            return { aspectRatioSize, aspectRatioSize };
        }
        auto logicalHeightWithoutLayout = childBox.computeLogicalHeightForIntrinsicWidthContribution();
        return { logicalHeightWithoutLayout, logicalHeightWithoutLayout };
    }

    auto minLogicalWidth = LayoutUnit { };
    auto maxLogicalWidth = LayoutUnit { };

    auto childIntrinsicLogicalWidths = [&] {
        return std::pair<LayoutUnit, LayoutUnit> { childBox.minContentLogicalWidthContribution(), childBox.maxContentLogicalWidthContribution() };
    };
    // When this is a flex container, set up the cross-axis size override on the
    // child so that its preferred-widths computation sees the flex line's cross
    // size in scope. Previously this was a virtual hook the flex container
    // overrode; folded inline since flex is the only container that needs it.
    if (CheckedPtr flexBox = dynamicDowncast<RenderFlexibleBox>(this)) {
        auto flexScope = RenderFlexibleBox::ScopedCrossAxisOverrideForFlexItem { *flexBox, childBox, RenderFlexibleBox::ScopedCrossAxisOverrideForFlexItem::InvalidateContentWidths::Yes };
        std::tie(minLogicalWidth, maxLogicalWidth) = childIntrinsicLogicalWidths();
    } else
        std::tie(minLogicalWidth, maxLogicalWidth) = childIntrinsicLogicalWidths();

    auto applyBlockIntrinsicKeyword = [&] {
        // For non-replaced blocks if the inline size is min|max-content or a definite
        // size the min|max-content contribution is that size plus border, padding and
        // margin https://drafts.csswg.org/css-sizing/#block-intrinsic
        if (!is<RenderBlock>(childBox))
            return;
        auto& computedInlineSize = childBox.style().logicalWidth();
        if (computedInlineSize.isMaxContent()) {
            minLogicalWidth = maxLogicalWidth;
            return;
        }
        if (computedInlineSize.isMinContent())
            maxLogicalWidth = minLogicalWidth;
    };
    applyBlockIntrinsicKeyword();

    return { minLogicalWidth, maxLogicalWidth };
}

LayoutUnit RenderBlock::offsetFromLogicalTopOfFirstPageImplementation() const
{
    auto* layoutState = view().frameView().layoutContext().layoutState();
    if (layoutState && !layoutState->isPaginated())
        return 0;

    if (CheckedPtr fragmentedFlow = enclosingFragmentedFlow())
        return fragmentedFlow->offsetFromLogicalTopOfFirstFragment(this);

    if (layoutState) {
        ASSERT(layoutState->renderer() == this);

        LayoutSize offsetDelta = layoutState->layoutOffset() - layoutState->pageOffset();
        return isHorizontalWritingMode() ? offsetDelta.height() : offsetDelta.width();
    }
    
    ASSERT_NOT_REACHED();
    return 0;
}

RenderFragmentContainer* RenderBlock::fragmentAtBlockOffsetImplementation(LayoutUnit blockOffset) const
{
    if (CheckedPtr fragmentedFlow = enclosingFragmentedFlow(); fragmentedFlow && fragmentedFlow->hasValidFragmentInfo())
        return fragmentedFlow->fragmentAtBlockOffset(this, offsetFromLogicalTopOfFirstPage() + blockOffset, true);

    return nullptr;
}

bool RenderBlock::childBoxIsUnsplittableForFragmentationImplementation(const RenderBox& child) const
{
    CheckedPtr fragmentedFlow = enclosingFragmentedFlow();
    bool checkColumnBreaks = fragmentedFlow && fragmentedFlow->shouldCheckColumnBreaks();
    bool checkPageBreaks = !checkColumnBreaks && view().frameView().layoutContext().layoutState()->pageLogicalHeight();
    return child.isUnsplittableForPagination() || child.style().breakInside() == BreakInside::Avoid
        || (checkColumnBreaks && child.style().breakInside() == BreakInside::AvoidColumn)
        || (checkPageBreaks && child.style().breakInside() == BreakInside::AvoidPage);
}

void RenderBlock::computeFragmentRangeForBoxChildImplementation(const RenderBox& box) const
{
    CheckedPtr fragmentedFlow = enclosingFragmentedFlow();
    ASSERT(fragmentedFlow && canComputeFragmentRangeForBox(*this, box, *fragmentedFlow));
    ASSERT(box.fragmentedFlowState() == FragmentedFlowState::InsideFlow);

    RenderFragmentContainer* startFragment;
    RenderFragmentContainer* endFragment;
    LayoutUnit offsetFromLogicalTopOfFirstFragment = box.offsetFromLogicalTopOfFirstPage();
    if (childBoxIsUnsplittableForFragmentation(box))
        startFragment = endFragment = fragmentedFlow->fragmentAtBlockOffset(this, offsetFromLogicalTopOfFirstFragment, true);
    else {
        startFragment = fragmentedFlow->fragmentAtBlockOffset(this, offsetFromLogicalTopOfFirstFragment, true);
        endFragment = fragmentedFlow->fragmentAtBlockOffset(this, offsetFromLogicalTopOfFirstFragment + logicalHeightForChild(box), true);
    }

    fragmentedFlow->setFragmentRangeForBox(box, startFragment, endFragment);
}

void RenderBlock::estimateFragmentRangeForBoxChildImplementation(const RenderBox& box) const
{
    CheckedPtr fragmentedFlow = enclosingFragmentedFlow();
    if (!fragmentedFlow || box.fragmentedFlowState() == FragmentedFlowState::NotInsideFlow || !canComputeFragmentRangeForBox(*this, box, *fragmentedFlow))
        return;

    if (childBoxIsUnsplittableForFragmentation(box)) {
        computeFragmentRangeForBoxChild(box);
        return;
    }

    auto estimatedValues = box.computeLogicalHeight(RenderFragmentedFlow::maxLogicalHeight(), logicalTopForChild(box));
    LayoutUnit offsetFromLogicalTopOfFirstFragment = box.offsetFromLogicalTopOfFirstPage();
    RenderFragmentContainer* startFragment = fragmentedFlow->fragmentAtBlockOffset(this, offsetFromLogicalTopOfFirstFragment, true);
    RenderFragmentContainer* endFragment = fragmentedFlow->fragmentAtBlockOffset(this, offsetFromLogicalTopOfFirstFragment + estimatedValues.extent, true);

    fragmentedFlow->setFragmentRangeForBox(box, startFragment, endFragment);
}

bool RenderBlock::updateFragmentRangeForBoxChildImplementation(const RenderBox& box) const
{
    CheckedPtr fragmentedFlow = enclosingFragmentedFlow();
    if (!fragmentedFlow || box.fragmentedFlowState() == FragmentedFlowState::NotInsideFlow || !canComputeFragmentRangeForBox(*this, box, *fragmentedFlow))
        return false;

    RenderFragmentContainer* startFragment = nullptr;
    RenderFragmentContainer* endFragment = nullptr;
    fragmentedFlow->getFragmentRangeForBox(box, startFragment, endFragment);

    computeFragmentRangeForBoxChild(box);

    RenderFragmentContainer* newStartFragment = nullptr;
    RenderFragmentContainer* newEndFragment = nullptr;
    fragmentedFlow->getFragmentRangeForBox(box, newStartFragment, newEndFragment);


    // Changing the start fragment means we shift everything and a relayout is needed.
    if (newStartFragment != startFragment)
        return true;

    // The fragment range of the box has changed. Some boxes (e.g floats) may have been positioned assuming
    // a different range.
    if (box.needsLayoutAfterFragmentRangeChange() && newEndFragment != endFragment)
        return true;

    return false;
}

bool RenderBlock::hasDefiniteLogicalHeightImplementation() const
{
    return (bool)availableLogicalHeightForPercentageComputation();
}

bool RenderBlock::hasDefiniteLogicalHeightForPercentageResolutionFromStyleImplementation() const
{
    // Whether a percentage or stretch block-size on a descendant resolves to a definite value against this
    // block, from style alone - no transient flex/grid overriding sizes, and no percent-height descendant
    // registration (unlike percentageLogicalHeightIsResolvable). This answers whether THIS block is a definite
    // resolution basis for its descendants; it is NOT "is my own height definite" - a viewport-stretched quirks
    // <body> or an aspect-ratio box answers true while its own height still behaves as auto.
    if (is<RenderView>(*this) || stretchesToViewport())
        return true;

    if (isOutOfFlowPositioned() && !style().logicalTop().isAuto() && !style().logicalBottom().isAuto())
        return true;

    // An out-of-flow box always gets computed used dimensions, even when an ancestor's style height is
    // auto. Percentage and stretch heights resolve against those used dimensions, so they are definite -
    // matching the out-of-flow early-bail in containingBlockForAutoHeightDetectionGeneric.
    if (isOutOfFlowPositioned()) {
        auto& logicalHeight = style().logicalHeight();
        if (logicalHeight.isPercentOrCalculated() || logicalHeight.isStretch())
            return true;
    }

    if (isGridItem() && gridAreaContentLogicalHeight())
        return true;

    if (isFlexItem()) {
        auto hasDefiniteHeight = [&] {
            auto& flexContainer = downcast<RenderFlexibleBox>(*parent());
            // §9.8 rule 3: stretched cross-axis items have definite cross size.
            if (flexContainer.mainAxisIsFlexItemInlineAxis(*this))
                return flexContainer.alignmentForFlexItem(*this) == ItemPosition::Stretch;
            // §9.8 rule 2: definite flex-basis makes post-flexing main size definite.
            auto flexBasis = flexContainer.flexBasisForFlexItem(*this);
            if (!flexBasis.isAuto() && !flexBasis.isContent() && !flexBasis.isPercentOrCalculated() && !flexBasis.isIntrinsic())
                return true;
            // §9.8 rule 1: definite container main size makes all items definite.
            return flexContainer.hasDefiniteLogicalHeightForPercentageResolutionFromStyle();
        };
        if (hasDefiniteHeight())
            return true;
    }

    // Percentage and stretch heights are only definite if the ancestor they resolve against is definite.
    auto ancestorHasDefiniteHeight = [&] {
        for (CheckedPtr ancestor = containingBlock(); ancestor; ancestor = ancestor->containingBlock()) {
            if (!ancestor->shouldSkipForPercentageResolution())
                return ancestor->hasDefiniteLogicalHeightForPercentageResolutionFromStyle();
        }
        ASSERT_NOT_REACHED();
        return false;
    };

    auto& logicalHeight = style().logicalHeight();
    if (logicalHeight.isPercentOrCalculated()) {
        if (document().inQuirksMode()) {
            // In quirks mode, percentage heights resolve freely unless inside a flex container (does not apply to stretch).
            CheckedPtr ancestor = containingBlock();
            return !ancestor || !ancestor->isFlexibleBoxIncludingDeprecated();
        }
        return ancestorHasDefiniteHeight();
    }

    if (logicalHeight.isStretch())
        return ancestorHasDefiniteHeight();

    if (shouldComputeLogicalHeightFromAspectRatio())
        return true;

    return !logicalHeight.isAuto() && !logicalHeight.isIntrinsic();
}

std::optional<LayoutUnit> RenderBlock::availableLogicalHeightForPercentageComputationImplementation() const
{
    // For anonymous blocks that are skipped during percentage height calculation,
    // we consider them to have an indefinite height.
    if (skipContainingBlockForPercentHeightCalculation(*this, false))
        return { };

    auto availableHeight = [&]() -> std::optional<LayoutUnit> {
        if (auto overridingLogicalHeightForFlex = (isFlexItem() ? downcast<RenderFlexibleBox>(parent())->usedFlexItemOverridingLogicalHeightForPercentageResolution(*this) : std::nullopt))
            return contentBoxLogicalHeight(*overridingLogicalHeightForFlex);

        if (auto overridingLogicalHeightForGrid = (isGridItem() ? overridingBorderBoxLogicalHeight() : std::nullopt))
            return contentBoxLogicalHeight(*overridingLogicalHeightForGrid);

        auto& style = this->style();
        if (auto fixedLogicalHeight = style.logicalHeight().tryFixed()) {
            auto flexBasisOverridesHeight = [&] {
                if (!isFlexItem())
                    return false;
                // When flex-basis is anything other than 'auto', it overrides the
                // specified main axis size. The logical height should not be
                // definite for percentage children when it IS the main axis,
                // because the flex algorithm will use flex-basis, not the CSS
                // height. logicalHeight is the item's block axis (vertical for
                // horizontal WM, horizontal for vertical WM). It aligns with the
                // main axis when they point in different physical directions.
                auto& flexContainer = downcast<RenderFlexibleBox>(*parent());
                return !style.flexBasis().isAuto() && flexContainer.isHorizontalFlow() != isHorizontalWritingMode();
            };
            if (!flexBasisOverridesHeight()) {
                auto contentBoxHeight = adjustContentBoxLogicalHeightForBoxSizing(LayoutUnit { fixedLogicalHeight->resolveZoom(style.usedZoomForLength()) });
                return std::max(0_lu, constrainContentBoxLogicalHeightByMinMax(contentBoxHeight - scrollbarLogicalHeight(), { }));
            }
        }

        if (shouldComputeLogicalHeightFromAspectRatio()) {
            // Only grid is expected to be in a state where it is calculating pref width and having unknown logical width.
            if (isRenderGrid() && hasInvalidContentLogicalWidths() && !style.logicalWidth().isSpecified())
                return { };
            return blockSizeFromAspectRatio(
                horizontalBorderAndPaddingExtent(),
                verticalBorderAndPaddingExtent(),
                style.logicalAspectRatio(),
                style.boxSizingForAspectRatio(),
                logicalWidth(),
                style.aspectRatio(),
                isRenderReplaced()
            );
        }

        if (isOutOfFlowPositioned() && (style.logicalHeight().isSpecified() || hasFullyConstrainedLogicalHeight())) {
            // Don't allow this to affect the block' size() member variable, since this
            // can get called while the block is still laying out its kids.
            return std::max(0_lu, computeLogicalHeight(logicalHeight(), 0_lu).extent - borderAndPaddingLogicalHeight() - scrollbarLogicalHeight());
        }

        // `stretch` resolves to the containing block's available size (a definite
        // length) when the containing block itself has a definite height. Treat it
        // as definite for percentage/stretch resolution of children.
        if (isResolveableStretchSize(style.logicalHeight()))
            return std::max(0_lu, computeLogicalHeight(logicalHeight(), 0_lu).extent - borderAndPaddingLogicalHeight() - scrollbarLogicalHeight());

        if (style.logicalHeight().isPercentOrCalculated()) {
            if (auto heightWithScrollbar = computePercentageLogicalHeight(style.logicalHeight())) {
                auto contentBoxHeightWithScrollbar = adjustContentBoxLogicalHeightForBoxSizing(*heightWithScrollbar);
                // We need to adjust for min/max height because this method does not handle the min/max of the current block, its caller does.
                // So the return value from the recursive call will not have been adjusted yet.
                return std::max(0_lu, constrainContentBoxLogicalHeightByMinMax(contentBoxHeightWithScrollbar - scrollbarLogicalHeight(), { }));
            }
            return { };
        }

        if (isRenderView())
            return view().pageOrViewLogicalHeight();

        return { };
    };
    return availableHeight();
}

void RenderBlock::layoutExcludedChildrenImplementation(RelayoutChildren relayoutChildren)
{
    if (!isFieldset())
        return;

    setIntrinsicBorderForFieldset(0);
    setIntrinsicMarginBeforeForFieldset(0);

    RenderBox* box = findFieldsetLegend();
    if (!box)
        return;

    box->setIsExcludedFromNormalLayout(true);
    for (auto& child : childrenOfType<RenderBox>(*this)) {
        if (&child == box || !child.isLegend())
            continue;
        child.setIsExcludedFromNormalLayout(false);
    }

    RenderBox& legend = *box;
    if (relayoutChildren == RelayoutChildren::Yes)
        legend.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
    legend.layoutIfNeeded();
    
    LayoutUnit logicalLeft;
    if (writingMode().isBidiLTR()) {
        switch (legend.style().textAlign()) {
        case Style::TextAlign::Center:
            logicalLeft = (logicalWidth() - logicalWidthForChild(legend)) / 2;
            break;
        case Style::TextAlign::Right:
            logicalLeft = logicalWidth() - borderAndPaddingEnd() - logicalWidthForChild(legend);
            break;
        default:
            logicalLeft = borderAndPaddingStart() + marginStartForChild(legend);
            break;
        }
    } else {
        switch (legend.style().textAlign()) {
        case Style::TextAlign::Left:
            logicalLeft = borderAndPaddingStart();
            break;
        case Style::TextAlign::Center: {
            // Make sure that the extra pixel goes to the end side in RTL (since it went to the end side
            // in LTR).
            LayoutUnit centeredWidth = logicalWidth() - logicalWidthForChild(legend);
            logicalLeft = centeredWidth - centeredWidth / 2;
            break;
        }
        default:
            logicalLeft = logicalWidth() - borderAndPaddingStart() - marginStartForChild(legend) - logicalWidthForChild(legend);
            break;
        }
    }
    
    setLogicalLeftForChild(legend, logicalLeft);
    
    LayoutUnit fieldsetBorderBefore = borderBefore();
    LayoutUnit legendLogicalHeight = logicalHeightForChild(legend);
    LayoutUnit legendBeforeMargin = marginBeforeForChild(legend);
    LayoutUnit legendAfterMargin = marginAfterForChild(legend);
    LayoutUnit topPositionForLegend = std::max(0_lu, (fieldsetBorderBefore - legendLogicalHeight) / 2);
    LayoutUnit bottomPositionForLegend = topPositionForLegend + legendLogicalHeight + legendAfterMargin;

    // Place the legend now.
    setLogicalTopForChild(legend, topPositionForLegend);

    // If the bottom of the legend (including its after margin) is below the fieldset border,
    // then we need to add in sufficient intrinsic border to account for this gap.
    // FIXME: Consider dropping support for the after margin of the legend. Not sure other
    // browsers support that anyway.
    if (bottomPositionForLegend > fieldsetBorderBefore)
        setIntrinsicBorderForFieldset(bottomPositionForLegend - fieldsetBorderBefore);

    if (legendBeforeMargin > 0)
        setIntrinsicMarginBeforeForFieldset(legendBeforeMargin);
    
    // Now that the legend is included in the border extent, we can set our logical height
    // to the borderBefore (which includes the legend and its after margin if they were bigger
    // than the actual fieldset border) and then add in our padding before.
    setLogicalHeight(borderAndPaddingBefore());
}

std::pair<LayoutUnit, LayoutUnit> RenderBlock::computeIntrinsicLogicalWidthsForFieldsetLegendImplementation() const
{
    if (!isFieldset())
        return { };

    auto* legend = findFieldsetLegend();
    if (!legend)
        return { };

    legend->setIsExcludedFromNormalLayout(true);

    auto [minLogicalWidth, maxLogicalWidth] = computeChildIntrinsicLogicalWidths(*legend);
    // These are going to be added in later, so we subtract them out to reflect the
    // fact that the legend is outside the scrollable area.
    auto scrollbarWidth = intrinsicScrollbarLogicalWidthIncludingGutter();
    auto margin = marginIntrinsicLogicalWidthForChild(*legend);
    return { minLogicalWidth - scrollbarWidth + margin, maxLogicalWidth - scrollbarWidth + margin };
}

LayoutSize RenderBlock::intrinsicSizeImplementation() const
{
    if (!style().hasUsedAppearance())
        return { };

    // CSS UI 4: widgets are replaced elements, but WebKit has them as RenderBlock with appearance (not RenderReplaced).
    // Provide intrinsic size from the theme so they participate in replaced-element sizing paths.
    auto zoom = style().evaluationTimeZoomEnabled() ? 1.0f : style().usedZoom();
    Style::PreferredSizePair controlSize { Style::PreferredSize { CSS::Keyword::Auto { } }, Style::PreferredSize { CSS::Keyword::Auto { } } };
#if USE(THEME_ADWAITA)
    controlSize = StyleThemeAdwaita::singleton().controlSize(style().usedAppearance(), style().fontCascade(), controlSize, zoom);
#else
    UNUSED_PARAM(zoom);
#endif

    auto width = LayoutUnit { };
    if (auto fixedWidth = controlSize.width().tryFixed())
        width = LayoutUnit { fixedWidth->resolveZoom(style().usedZoomForLength()) };

    auto height = LayoutUnit { };
    if (auto fixedHeight = controlSize.height().tryFixed())
        height = LayoutUnit { fixedHeight->resolveZoom(style().usedZoomForLength()) };

    return { width, height };
}

LayoutUnit RenderBlock::layoutOverflowLogicalBottom(const RenderBlock& renderer)
{
    ASSERT(is<RenderGrid>(renderer) || is<RenderFlexibleBox>(renderer));
    auto maxChildLogicalBottom = LayoutUnit { };
    for (auto& child : childrenOfType<RenderBox>(renderer)) {
        if (child.isOutOfFlowPositioned())
            continue;
        auto childLogicalBottom = renderer.logicalTopForChild(child) + renderer.logicalHeightForChild(child) + renderer.marginAfterForChild(child);
        maxChildLogicalBottom = std::max(maxChildLogicalBottom, childLogicalBottom);
    }
    return std::max(renderer.paddingBoxLogicalBottom(), maxChildLogicalBottom + renderer.paddingAfter());
}

void RenderBlock::updateInFlowDescendantTransformsAfterLayoutImplementation()
{
    auto boxes = view().frameView().layoutContext().takeBoxesNeedingTransformUpdateAfterContainerLayout(*this);
    for (auto& box : boxes) {
        if (box && box->hasLayer() && !box->isOutOfFlowPositioned())
            protect(box.get())->layer()->updateTransform();
    }
}

void RenderBlock::updateOutOfFlowDescendantTransformsAfterLayoutImplementation()
{
    auto boxes = view().frameView().layoutContext().takeBoxesNeedingTransformUpdateAfterContainerLayout(*this);
    for (auto& box : boxes) {
        if (box && box->hasLayer() && box->isOutOfFlowPositioned())
            protect(box.get())->layer()->updateTransform();
    }
}
LayoutUnit RenderBlock::adjustLogicalLeftOffsetForLineImplementation(LayoutUnit offsetFromFloats) const
{
    LayoutUnit left = offsetFromFloats;

    if (style().lineAlign() == LineAlign::None)
        return left;
    
    // Push in our left offset so that it is aligned with the character grid.
    auto* layoutState = view().frameView().layoutContext().layoutState();
    if (!layoutState)
        return left;

    RenderBlock* lineGrid = layoutState->lineGrid();
    if (!lineGrid || lineGrid->writingMode().computedWritingMode() != writingMode().computedWritingMode())
        return left;

    // FIXME: Should letter-spacing apply? This is complicated since it doesn't apply at the edge?
    float maxCharWidth = lineGrid->style().fontCascade().primaryFont().maxCharWidth();
    if (!maxCharWidth)
        return left;

    LayoutUnit lineGridOffset = lineGrid->isHorizontalWritingMode() ? layoutState->lineGridOffset().width(): layoutState->lineGridOffset().height();
    LayoutUnit layoutOffset = lineGrid->isHorizontalWritingMode() ? layoutState->layoutOffset().width() : layoutState->layoutOffset().height();
    
    // Push in to the nearest character width (truncated so that we pixel snap left).
    // FIXME: Should be patched when subpixel layout lands, since this calculation doesn't have to pixel snap
    // any more (https://bugs.webkit.org/show_bug.cgi?id=79946).
    // FIXME: This is wrong for RTL (https://bugs.webkit.org/show_bug.cgi?id=79945).
    // FIXME: This doesn't work with columns or fragments (https://bugs.webkit.org/show_bug.cgi?id=79942).
    // FIXME: This doesn't work when the inline position of the object isn't set ahead of time.
    // FIXME: Dynamic changes to the font or to the inline position need to result in a deep relayout.
    // (https://bugs.webkit.org/show_bug.cgi?id=79944)
    float remainder = fmodf(maxCharWidth - fmodf(left + layoutOffset - lineGridOffset, maxCharWidth), maxCharWidth);
    left += remainder;
    return left;
}

LayoutUnit RenderBlock::adjustLogicalRightOffsetForLineImplementation(LayoutUnit offsetFromFloats) const
{
    LayoutUnit right = offsetFromFloats;

    if (style().lineAlign() == LineAlign::None)
        return right;
    
    // Push in our right offset so that it is aligned with the character grid.
    auto* layoutState = view().frameView().layoutContext().layoutState();
    if (!layoutState)
        return right;

    RenderBlock* lineGrid = layoutState->lineGrid();
    if (!lineGrid || lineGrid->writingMode().computedWritingMode() != writingMode().computedWritingMode())
        return right;

    // FIXME: Should letter-spacing apply? This is complicated since it doesn't apply at the edge?
    float maxCharWidth = lineGrid->style().fontCascade().primaryFont().maxCharWidth();
    if (!maxCharWidth)
        return right;

    LayoutUnit lineGridOffset = lineGrid->isHorizontalWritingMode() ? layoutState->lineGridOffset().width(): layoutState->lineGridOffset().height();
    LayoutUnit layoutOffset = lineGrid->isHorizontalWritingMode() ? layoutState->layoutOffset().width() : layoutState->layoutOffset().height();
    
    // Push in to the nearest character width (truncated so that we pixel snap right).
    // FIXME: Should be patched when subpixel layout lands, since this calculation doesn't have to pixel snap
    // any more (https://bugs.webkit.org/show_bug.cgi?id=79946).
    // FIXME: This is wrong for RTL (https://bugs.webkit.org/show_bug.cgi?id=79945).
    // FIXME: This doesn't work with columns or fragments (https://bugs.webkit.org/show_bug.cgi?id=79942).
    // FIXME: This doesn't work when the inline position of the object isn't set ahead of time.
    // FIXME: Dynamic changes to the font or to the inline position need to result in a deep relayout.
    // (https://bugs.webkit.org/show_bug.cgi?id=79944)
    float remainder = fmodf(fmodf(right + layoutOffset - lineGridOffset, maxCharWidth), maxCharWidth);
    right -= ceilf(remainder);
    return right;
}

class IntegratedRenderBlockLayout final : public RenderBlockLayoutClient, public RefCounted<IntegratedRenderBlockLayout> {
public:
    explicit IntegratedRenderBlockLayout(RenderStageServices& services)
    {
        auto& entries = blockTrackingEntries();
        entries.removeAllMatching([](auto& entry) { return !entry.services || !entry.state; });
        entries.append(BlockTrackingEntry { services, m_trackingState.get() });
    }
    LayoutUnit adjustLogicalRightOffsetForLine(const RenderBlock& renderer, LayoutUnit offsetFromFloats) final { return renderer.adjustLogicalRightOffsetForLineImplementation(offsetFromFloats); }
    LayoutUnit adjustLogicalLeftOffsetForLine(const RenderBlock& renderer, LayoutUnit offsetFromFloats) final { return renderer.adjustLogicalLeftOffsetForLineImplementation(offsetFromFloats); }
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }
    void willDetachRenderer(RenderObject&) final { }
    bool childrenPreventSelfCollapsing(const RenderBlock& renderer) final
    {
        return renderer.childrenPreventSelfCollapsingImplementation();
    }
    bool isSelfCollapsingBlock(const RenderBlock& renderer) final
    {
        return renderer.isSelfCollapsingBlockImplementation();
    }
    void beginUpdateScrollInfoAfterLayoutTransaction(RenderBlock& renderer) final
    {
        return renderer.beginUpdateScrollInfoAfterLayoutTransactionImplementation();
    }
    void endAndCommitUpdateScrollInfoAfterLayoutTransaction(RenderBlock& renderer) final
    {
        return renderer.endAndCommitUpdateScrollInfoAfterLayoutTransactionImplementation();
    }
    std::optional<ScrollbarUpdateScope> updateScrollInfoAfterLayout(RenderBlock& renderer) final
    {
        return renderer.updateScrollInfoAfterLayoutImplementation();
    }
    void relayoutRenderBlockForScrollbarChange(RenderBlock& block) final
    {
        return RenderBlock::relayoutRenderBlockForScrollbarChangeImplementation(block);
    }
    void layout(RenderBlock& renderer) final
    {
        return renderer.layoutImplementation();
    }
    void preparePaginationBeforeBlockLayout(RenderBlock& renderer, RelayoutChildren& relayoutChildren) final
    {
        return renderer.preparePaginationBeforeBlockLayoutImplementation(relayoutChildren);
    }
    bool recomputeLogicalWidth(RenderBlock& renderer) final
    {
        return renderer.recomputeLogicalWidthImplementation();
    }
    void layoutBlock(RenderBlock& renderer, RelayoutChildren relayoutChildren, LayoutUnit pageLogicalHeight) final
    {
        return renderer.layoutBlockImplementation(relayoutChildren, pageLogicalHeight);
    }
    void computeInFlowOverflow(RenderBlock& renderer, LayoutRect contentArea, OptionSet<RenderBlock::ComputeOverflowOptions> options) final
    {
        return renderer.computeInFlowOverflowImplementation(contentArea, options);
    }
    void addOverflowFromOutOfFlowBoxes(RenderBlock& renderer) final
    {
        return renderer.addOverflowFromOutOfFlowBoxesImplementation();
    }
    void setLogicalLeftForChild(RenderBlock& renderer, RenderBox& child, LayoutUnit logicalLeft, RenderBlock::ApplyLayoutDeltaMode applyDelta) final
    {
        return renderer.setLogicalLeftForChildImplementation(child, logicalLeft, applyDelta);
    }
    void setLogicalTopForChild(RenderBlock& renderer, RenderBox& child, LayoutUnit logicalTop, RenderBlock::ApplyLayoutDeltaMode applyDelta) final
    {
        return renderer.setLogicalTopForChildImplementation(child, logicalTop, applyDelta);
    }
    void updateBlockChildDirtyBitsBeforeLayout(RenderBlock& renderer, RelayoutChildren relayoutChildren, RenderBox& child) final
    {
        return renderer.updateBlockChildDirtyBitsBeforeLayoutImplementation(relayoutChildren, child);
    }
    void simplifiedNormalFlowLayout(RenderBlock& renderer) final
    {
        return renderer.simplifiedNormalFlowLayoutImplementation();
    }
    bool canPerformSimplifiedLayout(const RenderBlock& renderer) final
    {
        return renderer.canPerformSimplifiedLayoutImplementation();
    }
    bool simplifiedLayout(RenderBlock& renderer) final
    {
        return renderer.simplifiedLayoutImplementation();
    }
    void markFixedPositionBoxForLayoutIfNeeded(RenderBlock& renderer, RenderBox& positionedChild) final
    {
        return renderer.markFixedPositionBoxForLayoutIfNeededImplementation(positionedChild);
    }
    std::pair<LayoutUnit, LayoutUnit> intrinsicLogicalMarginStartAndEnd(const RenderBlock& renderer, const RenderBox& child) final
    {
        return renderer.intrinsicLogicalMarginStartAndEndImplementation(child);
    }
    void layoutOutOfFlowBox(RenderBlock& renderer, RenderBox& outOfFlowBox, RelayoutChildren relayoutChildren, bool fixedPositionObjectsOnly) final
    {
        return renderer.layoutOutOfFlowBoxImplementation(outOfFlowBox, relayoutChildren, fixedPositionObjectsOnly);
    }
    void layoutOutOfFlowBoxes(RenderBlock& renderer, RelayoutChildren relayoutChildren, bool fixedPositionObjectsOnly) final
    {
        return renderer.layoutOutOfFlowBoxesImplementation(relayoutChildren, fixedPositionObjectsOnly);
    }
    void markOutOfFlowBoxesForLayout(RenderBlock& renderer) final
    {
        return renderer.markOutOfFlowBoxesForLayoutImplementation();
    }
    void markForPaginationRelayoutIfNeeded(RenderBlock& renderer) final
    {
        return renderer.markForPaginationRelayoutIfNeededImplementation();
    }
    TrackedRendererListHashSet* outOfFlowBoxes(const RenderBlock& renderer) final
    {
        return renderer.outOfFlowBoxesImplementation();
    }
    void addOutOfFlowBox(RenderBlock& renderer, RenderBox& outOfFlowBox) final
    {
        return renderer.addOutOfFlowBoxImplementation(outOfFlowBox);
    }
    void removeOutOfFlowBox(const RenderBox& rendererToRemove) final
    {
        return RenderBlock::removeOutOfFlowBoxImplementation(rendererToRemove);
    }
    void removeOutOfFlowBoxes(RenderBlock& renderer, const RenderBlock* newContainingBlockCandidate, RenderBlock::ContainingBlockState containingBlockState) final
    {
        return renderer.removeOutOfFlowBoxesImplementation(newContainingBlockCandidate, containingBlockState);
    }
    void addPercentHeightDescendant(RenderBlock& renderer, RenderBox& descendant) final
    {
        return renderer.addPercentHeightDescendantImplementation(descendant);
    }
    void removePercentHeightDescendant(RenderBox& descendant) final
    {
        return RenderBlock::removePercentHeightDescendantImplementation(descendant);
    }
    TrackedRendererListHashSet* percentHeightDescendants(const RenderBlock& renderer) final
    {
        return renderer.percentHeightDescendantsImplementation();
    }
    void clearPercentHeightDescendantsFrom(RenderBox& parent) final
    {
        return RenderBlock::clearPercentHeightDescendantsFromImplementation(parent);
    }
    bool willStretchItem(const RenderBlock& renderer, const RenderBox& item, LogicalBoxAxis containingAxis, StretchingMode mode) final
    {
        return renderer.willStretchItemImplementation(item, containingAxis, mode);
    }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidths(const RenderBlock& renderer) final
    {
        return renderer.computeIntrinsicLogicalWidthsImplementation();
    }
    void computeIntrinsicLogicalWidthContributions(RenderBlock& renderer) final
    {
        return renderer.computeIntrinsicLogicalWidthContributionsImplementation();
    }
    std::pair<LayoutUnit, LayoutUnit> computeBlockIntrinsicLogicalWidths(const RenderBlock& renderer) final
    {
        return renderer.computeBlockIntrinsicLogicalWidthsImplementation();
    }
    std::pair<LayoutUnit, LayoutUnit> computeChildIntrinsicLogicalWidths(const RenderBlock& renderer, RenderBox& childBox) final
    {
        return renderer.computeChildIntrinsicLogicalWidthsImplementation(childBox);
    }
    LayoutUnit offsetFromLogicalTopOfFirstPage(const RenderBlock& renderer) final
    {
        return renderer.offsetFromLogicalTopOfFirstPageImplementation();
    }
    RenderFragmentContainer* fragmentAtBlockOffset(const RenderBlock& renderer, LayoutUnit blockOffset) final
    {
        return renderer.fragmentAtBlockOffsetImplementation(blockOffset);
    }
    bool childBoxIsUnsplittableForFragmentation(const RenderBlock& renderer, const RenderBox& child) final
    {
        return renderer.childBoxIsUnsplittableForFragmentationImplementation(child);
    }
    void computeFragmentRangeForBoxChild(const RenderBlock& renderer, const RenderBox& box) final
    {
        return renderer.computeFragmentRangeForBoxChildImplementation(box);
    }
    void estimateFragmentRangeForBoxChild(const RenderBlock& renderer, const RenderBox& box) final
    {
        return renderer.estimateFragmentRangeForBoxChildImplementation(box);
    }
    bool updateFragmentRangeForBoxChild(const RenderBlock& renderer, const RenderBox& box) final
    {
        return renderer.updateFragmentRangeForBoxChildImplementation(box);
    }
    bool hasDefiniteLogicalHeight(const RenderBlock& renderer) final
    {
        return renderer.hasDefiniteLogicalHeightImplementation();
    }
    bool hasDefiniteLogicalHeightForPercentageResolutionFromStyle(const RenderBlock& renderer) final
    {
        return renderer.hasDefiniteLogicalHeightForPercentageResolutionFromStyleImplementation();
    }
    std::optional<LayoutUnit> availableLogicalHeightForPercentageComputation(const RenderBlock& renderer) final
    {
        return renderer.availableLogicalHeightForPercentageComputationImplementation();
    }
    void layoutExcludedChildren(RenderBlock& renderer, RelayoutChildren relayoutChildren) final
    {
        return renderer.layoutExcludedChildrenImplementation(relayoutChildren);
    }
    std::pair<LayoutUnit, LayoutUnit> computeIntrinsicLogicalWidthsForFieldsetLegend(const RenderBlock& renderer) final
    {
        return renderer.computeIntrinsicLogicalWidthsForFieldsetLegendImplementation();
    }
    LayoutSize intrinsicSize(const RenderBlock& renderer) final
    {
        return renderer.intrinsicSizeImplementation();
    }
    void updateInFlowDescendantTransformsAfterLayout(RenderBlock& renderer) final
    {
        return renderer.updateInFlowDescendantTransformsAfterLayoutImplementation();
    }
    void updateOutOfFlowDescendantTransformsAfterLayout(RenderBlock& renderer) final
    {
        return renderer.updateOutOfFlowDescendantTransformsAfterLayoutImplementation();
    }
private:
    Ref<BlockTrackingState> m_trackingState { adoptRef(*new BlockTrackingState) };
};
void installRenderBlockLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderBlockLayoutClient>(adoptRef(*new IntegratedRenderBlockLayout(services)), RenderStageKind::Layout) == RenderStageStatus::Ok);
}
} // namespace WebCore
