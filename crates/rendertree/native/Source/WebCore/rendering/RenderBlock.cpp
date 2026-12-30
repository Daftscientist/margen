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
#include "ContainerNodeInlines.h"
#include "ContentWidthMeasurement.h"
#include "DocumentEditing.h"
#include "Element.h"
#include "ElementInlines.h"
#include "FloatQuad.h"
#include "FontCascadeInlines.h"
#include "HTMLNames.h"
#include "HTMLTextFormControlElement.h"
#include "HitTestLocation.h"
#include "HitTestResult.h"
#include "InlineIteratorInlineBox.h"
#include "LocalFrameViewBase.h"
#include "LogicalSelectionOffsetCachesInlines.h"
#include "NodeRendererInlines.h"
#include "RenderBlockFlow.h"
#include "RenderBlockInlines.h"
#include "RenderBoxFragmentInfo.h"
#include "RenderBoxInlines.h"
#include "RenderButton.h"
#include "RenderChildIterator.h"
#include "RenderCombineText.h"
#include "RenderCounter.h"
#include "RenderDeprecatedFlexibleBox.h"
#include "RenderElementStyleInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderFragmentedFlow.h"
#include "RenderGrid.h"
#include "RenderInline.h"
#include "RenderIterator.h"
#include "RenderLayer.h"
#include "RenderLayerScrollableArea.h"
#include "RenderListMarker.h"
#include "RenderMenuList.h"
#include "RenderMultiColumnFlow.h"
#include "RenderObjectInlines.h"
#include "RenderQuote.h"
#include "RenderTableCell.h"
#include "RenderTextControl.h"
#include "RenderTextFragment.h"
#include "RenderTreeBuilder.h"
#include "RenderTreePosition.h"
#include "RenderView.h"
#include "ScrollbarUpdateScope.h"
#include "ShadowRoot.h"
#include "ShapeOutsideInfo.h"
#include "StyleContainmentCheckerInlines.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StylePrimitiveNumericTypes+EvaluationMinimum.h"
#include "TransformState.h"
#include "VisibleSelection.h"
#include <WebCore/RenderBlockStageClients.h>
#include <WebCore/RenderBlockStageState.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/TextStream.h>

namespace WebCore {

using namespace HTMLNames;
using namespace WTF::Unicode;

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderBlock);

struct SameSizeAsRenderBlock : public RenderBox {
};

static_assert(sizeof(RenderBlock) == sizeof(SameSizeAsRenderBlock), "RenderBlock should stay small");

// Allocated only when some of these fields have non-default values

struct RenderBlockRareData {
    WTF_MAKE_TZONE_ALLOCATED_INLINE(RenderBlockRareData);
    WTF_MAKE_NONCOPYABLE(RenderBlockRareData);
public:
    RenderBlockRareData()
    {
    }

    LayoutUnit m_paginationStrut;
    LayoutUnit m_pageLogicalOffset;
    LayoutUnit m_intrinsicBorderForFieldset;
    LayoutUnit m_intrinsicMarginBeforeForFieldset;
    
    std::optional<SingleThreadWeakPtr<RenderFragmentedFlow>> m_enclosingFragmentedFlow;
};

using RenderBlockRareDataMap = SingleThreadWeakHashMap<const RenderBlock, std::unique_ptr<RenderBlockRareData>>;
static RenderBlockRareDataMap* gRareDataMap;

RenderBlock::RenderBlock(Type type, Element& element, Style::ComputedStyle&& style, OptionSet<TypeFlag> baseTypeFlags, TypeSpecificFlags typeSpecificFlags)
    : RenderBox(type, element, WTF::move(style), baseTypeFlags | TypeFlag::IsRenderBlock, typeSpecificFlags)
{
    ASSERT(isRenderBlock());
}

RenderBlock::RenderBlock(Type type, Document& document, Style::ComputedStyle&& style, OptionSet<TypeFlag> baseTypeFlags, TypeSpecificFlags typeSpecificFlags)
    : RenderBox(type, document, WTF::move(style), baseTypeFlags | TypeFlag::IsRenderBlock, typeSpecificFlags)
{
    ASSERT(isRenderBlock());
}

RenderBlock::~RenderBlock()
{
    // Blocks can be added to gRareDataMap during willBeDestroyed(), so this code can't move there.
    if (renderBlockHasRareData())
        gRareDataMap->remove(*this);

    // Do not add any more code here. Add it to willBeDestroyed() instead.
}

RenderBlockStageBundle::RenderBlockStageBundle(RenderStageServices& services)
    : context(services)
    , layout(services.family<RenderBlockLayoutClient>())
    , paint(services.family<RenderBlockPaintClient>())
{
}

// The typed clients are shared by the renderers of a services context (a few bundles at most, the last
// used one is remembered): a request resolves the renderer's services, then the bundle of those, then
// asks the handle, which yields no client once its service was detached, shut down or replaced.
// Executing a family operation without its service stops explicitly: a required layout or paint
// operation is never replaced by a silent default.
static RenderBlockStageBundle& renderBlockStageBundle(RenderStageServices& services)
{
    static NeverDestroyed<Vector<std::unique_ptr<RenderBlockStageBundle>>> bundles;
    static RenderBlockStageBundle* last = nullptr;
    if (last && last->context.get() == &services)
        return *last;
    last = nullptr;
    bundles->removeAllMatching([](auto& bundle) { return !bundle->context; });
    for (auto& bundle : bundles.get()) {
        if (bundle->context.get() == &services) {
            last = bundle.get();
            return *last;
        }
    }
    bundles->append(makeUnique<RenderBlockStageBundle>(services));
    last = bundles->last().get();
    return *last;
}

// The static members (removeOutOfFlowBox, removePercentHeightDescendant, clearPercentHeightDescendantsFrom,
// relayoutRenderBlockForScrollbarChange) have no block of their own, so every lookup takes the renderer whose
// services it resolves.
static RenderBlockLayoutClient* renderBlockLayoutClientIfAvailable(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    return services ? renderBlockStageBundle(*services).layout.get() : nullptr;
}

static RenderBlockLayoutClient& renderBlockLayoutClient(const RenderObject& renderer)
{
    auto* client = renderBlockLayoutClientIfAvailable(renderer);
    RELEASE_ASSERT_WITH_MESSAGE(client, "RenderBlock layout capability is unavailable");
    return *client;
}

static RenderBlockPaintClient& renderBlockPaintClient(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    auto* client = services ? renderBlockStageBundle(*services).paint.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "RenderBlock paint capability is unavailable");
    return *client;
}

// The out-of-flow and percentage-height descendant lists are layout state: they exist only where a layout
// service has run. In a context that never had a layout service there are no such lists, so the queries
// (outOfFlowBoxes, percentHeightDescendants) truthfully answer "none" and the removals (removeOutOfFlowBox,
// removeOutOfFlowBoxes, removePercentHeightDescendant, clearPercentHeightDescendantsFrom) have nothing to remove. A context whose
// layout service was detached while the tree lives can still hold the renderer in those lists and nothing is
// left that can read or update them: that is a lifetime violation (a layout service must outlive the renderers
// it laid out), and it stops instead of answering wrongly. A renderer that left its context cannot be told
// apart from one that never had one; that happens only while the tree itself is being destroyed.
static void assertNoDetachedRenderBlockLayoutService(const RenderObject& renderer)
{
    auto* services = renderStageServices(renderer);
    RELEASE_ASSERT_WITH_MESSAGE(!services || !services->wasDetached(RenderStageKind::Layout), "RenderBlock descendant lists need the layout service that was detached");
}

// Forwarding members: the original signatures stay here (vtable slots and every caller outside the two
// halves); the bodies are RenderBlock::<name>Implementation in layout/algorithms/g5/b3/RenderBlockLayout.cpp
// and paint/g5/b3/RenderBlockPaint.cpp.

void RenderBlock::layout()
{
    renderBlockLayoutClient(*this).layout(*this);
}

void RenderBlock::layoutBlock(RelayoutChildren relayoutChildren, LayoutUnit pageLogicalHeight)
{
    renderBlockLayoutClient(*this).layoutBlock(*this, relayoutChildren, pageLogicalHeight);
}

void RenderBlock::preparePaginationBeforeBlockLayout(RelayoutChildren& relayoutChildren)
{
    renderBlockLayoutClient(*this).preparePaginationBeforeBlockLayout(*this, relayoutChildren);
}

bool RenderBlock::recomputeLogicalWidth()
{
    return renderBlockLayoutClient(*this).recomputeLogicalWidth(*this);
}

void RenderBlock::computeInFlowOverflow(LayoutRect contentArea, OptionSet<ComputeOverflowOptions> options)
{
    renderBlockLayoutClient(*this).computeInFlowOverflow(*this, contentArea, options);
}

void RenderBlock::addOverflowFromOutOfFlowBoxes()
{
    renderBlockLayoutClient(*this).addOverflowFromOutOfFlowBoxes(*this);
}

void RenderBlock::setLogicalLeftForChild(RenderBox& child, LayoutUnit logicalLeft, ApplyLayoutDeltaMode applyDelta)
{
    renderBlockLayoutClient(*this).setLogicalLeftForChild(*this, child, logicalLeft, applyDelta);
}

void RenderBlock::setLogicalTopForChild(RenderBox& child, LayoutUnit logicalTop, ApplyLayoutDeltaMode applyDelta)
{
    renderBlockLayoutClient(*this).setLogicalTopForChild(*this, child, logicalTop, applyDelta);
}

void RenderBlock::updateBlockChildDirtyBitsBeforeLayout(RelayoutChildren relayoutChildren, RenderBox& child)
{
    renderBlockLayoutClient(*this).updateBlockChildDirtyBitsBeforeLayout(*this, relayoutChildren, child);
}

void RenderBlock::simplifiedNormalFlowLayout()
{
    renderBlockLayoutClient(*this).simplifiedNormalFlowLayout(*this);
}

bool RenderBlock::canPerformSimplifiedLayout() const
{
    return renderBlockLayoutClient(*this).canPerformSimplifiedLayout(*this);
}

bool RenderBlock::simplifiedLayout()
{
    return renderBlockLayoutClient(*this).simplifiedLayout(*this);
}

std::pair<LayoutUnit, LayoutUnit> RenderBlock::intrinsicLogicalMarginStartAndEnd(const RenderBox& child) const
{
    return renderBlockLayoutClient(*this).intrinsicLogicalMarginStartAndEnd(*this, child);
}

void RenderBlock::layoutOutOfFlowBox(RenderBox& outOfFlowBox, RelayoutChildren relayoutChildren, bool fixedPositionObjectsOnly)
{
    renderBlockLayoutClient(*this).layoutOutOfFlowBox(*this, outOfFlowBox, relayoutChildren, fixedPositionObjectsOnly);
}

void RenderBlock::layoutOutOfFlowBoxes(RelayoutChildren relayoutChildren, bool fixedPositionObjectsOnly)
{
    renderBlockLayoutClient(*this).layoutOutOfFlowBoxes(*this, relayoutChildren, fixedPositionObjectsOnly);
}

void RenderBlock::markOutOfFlowBoxesForLayout()
{
    renderBlockLayoutClient(*this).markOutOfFlowBoxesForLayout(*this);
}

void RenderBlock::markForPaginationRelayoutIfNeeded()
{
    renderBlockLayoutClient(*this).markForPaginationRelayoutIfNeeded(*this);
}

TrackedRendererListHashSet* RenderBlock::outOfFlowBoxes() const
{
    if (auto* client = renderBlockLayoutClientIfAvailable(*this))
        return client->outOfFlowBoxes(*this);
    assertNoDetachedRenderBlockLayoutService(*this);
    return nullptr;
}

void RenderBlock::addOutOfFlowBox(RenderBox& outOfFlowBox)
{
    renderBlockLayoutClient(*this).addOutOfFlowBox(*this, outOfFlowBox);
}

void RenderBlock::removeOutOfFlowBox(const RenderBox& rendererToRemove)
{
    if (auto* client = renderBlockLayoutClientIfAvailable(rendererToRemove))
        return client->removeOutOfFlowBox(rendererToRemove);
    assertNoDetachedRenderBlockLayoutService(rendererToRemove);
}

void RenderBlock::removeOutOfFlowBoxes(const RenderBlock* newContainingBlockCandidate, ContainingBlockState containingBlockState)
{
    if (auto* client = renderBlockLayoutClientIfAvailable(*this))
        return client->removeOutOfFlowBoxes(*this, newContainingBlockCandidate, containingBlockState);
    assertNoDetachedRenderBlockLayoutService(*this);
}

void RenderBlock::addPercentHeightDescendant(RenderBox& descendant)
{
    renderBlockLayoutClient(*this).addPercentHeightDescendant(*this, descendant);
}

void RenderBlock::removePercentHeightDescendant(RenderBox& descendant)
{
    if (auto* client = renderBlockLayoutClientIfAvailable(descendant))
        return client->removePercentHeightDescendant(descendant);
    assertNoDetachedRenderBlockLayoutService(descendant);
}

TrackedRendererListHashSet* RenderBlock::percentHeightDescendants() const
{
    if (auto* client = renderBlockLayoutClientIfAvailable(*this))
        return client->percentHeightDescendants(*this);
    assertNoDetachedRenderBlockLayoutService(*this);
    return nullptr;
}

void RenderBlock::clearPercentHeightDescendantsFrom(RenderBox& parent)
{
    if (auto* client = renderBlockLayoutClientIfAvailable(parent))
        return client->clearPercentHeightDescendantsFrom(parent);
    assertNoDetachedRenderBlockLayoutService(parent);
}

bool RenderBlock::childrenPreventSelfCollapsing() const
{
    return renderBlockLayoutClient(*this).childrenPreventSelfCollapsing(*this);
}

bool RenderBlock::isSelfCollapsingBlock() const
{
    return renderBlockLayoutClient(*this).isSelfCollapsingBlock(*this);
}

void RenderBlock::beginUpdateScrollInfoAfterLayoutTransaction()
{
    renderBlockLayoutClient(*this).beginUpdateScrollInfoAfterLayoutTransaction(*this);
}

void RenderBlock::endAndCommitUpdateScrollInfoAfterLayoutTransaction()
{
    renderBlockLayoutClient(*this).endAndCommitUpdateScrollInfoAfterLayoutTransaction(*this);
}

std::optional<ScrollbarUpdateScope> RenderBlock::updateScrollInfoAfterLayout()
{
    return renderBlockLayoutClient(*this).updateScrollInfoAfterLayout(*this);
}

void RenderBlock::relayoutRenderBlockForScrollbarChange(RenderBlock& block)
{
    renderBlockLayoutClient(block).relayoutRenderBlockForScrollbarChange(block);
}

LayoutUnit RenderBlock::adjustLogicalLeftOffsetForLine(LayoutUnit offsetFromFloats) const
{
    return renderBlockLayoutClient(*this).adjustLogicalLeftOffsetForLine(*this, offsetFromFloats);
}

LayoutUnit RenderBlock::adjustLogicalRightOffsetForLine(LayoutUnit offsetFromFloats) const
{
    return renderBlockLayoutClient(*this).adjustLogicalRightOffsetForLine(*this, offsetFromFloats);
}

bool RenderBlock::willStretchItem(const RenderBox& item, LogicalBoxAxis containingAxis, StretchingMode mode) const
{
    return renderBlockLayoutClient(*this).willStretchItem(*this, item, containingAxis, mode);
}

std::pair<LayoutUnit, LayoutUnit> RenderBlock::computeIntrinsicLogicalWidths() const
{
    ContentWidthMeasurement measurement { *this };
    return renderBlockLayoutClient(*this).computeIntrinsicLogicalWidths(*this);
}

void RenderBlock::computeIntrinsicLogicalWidthContributions()
{
    renderBlockLayoutClient(*this).computeIntrinsicLogicalWidthContributions(*this);
}

std::pair<LayoutUnit, LayoutUnit> RenderBlock::computeBlockIntrinsicLogicalWidths() const
{
    return renderBlockLayoutClient(*this).computeBlockIntrinsicLogicalWidths(*this);
}

std::pair<LayoutUnit, LayoutUnit> RenderBlock::computeChildIntrinsicLogicalWidths(RenderBox& childBox) const
{
    return renderBlockLayoutClient(*this).computeChildIntrinsicLogicalWidths(*this, childBox);
}

LayoutUnit RenderBlock::offsetFromLogicalTopOfFirstPage() const
{
    return renderBlockLayoutClient(*this).offsetFromLogicalTopOfFirstPage(*this);
}

RenderFragmentContainer* RenderBlock::fragmentAtBlockOffset(LayoutUnit blockOffset) const
{
    return renderBlockLayoutClient(*this).fragmentAtBlockOffset(*this, blockOffset);
}

bool RenderBlock::childBoxIsUnsplittableForFragmentation(const RenderBox& child) const
{
    return renderBlockLayoutClient(*this).childBoxIsUnsplittableForFragmentation(*this, child);
}

void RenderBlock::estimateFragmentRangeForBoxChild(const RenderBox& box) const
{
    renderBlockLayoutClient(*this).estimateFragmentRangeForBoxChild(*this, box);
}

bool RenderBlock::updateFragmentRangeForBoxChild(const RenderBox& box) const
{
    return renderBlockLayoutClient(*this).updateFragmentRangeForBoxChild(*this, box);
}

bool RenderBlock::hasDefiniteLogicalHeight() const
{
    return renderBlockLayoutClient(*this).hasDefiniteLogicalHeight(*this);
}

bool RenderBlock::hasDefiniteLogicalHeightForPercentageResolutionFromStyle() const
{
    return renderBlockLayoutClient(*this).hasDefiniteLogicalHeightForPercentageResolutionFromStyle(*this);
}

std::optional<LayoutUnit> RenderBlock::availableLogicalHeightForPercentageComputation() const
{
    return renderBlockLayoutClient(*this).availableLogicalHeightForPercentageComputation(*this);
}

void RenderBlock::layoutExcludedChildren(RelayoutChildren relayoutChildren)
{
    renderBlockLayoutClient(*this).layoutExcludedChildren(*this, relayoutChildren);
}

std::pair<LayoutUnit, LayoutUnit> RenderBlock::computeIntrinsicLogicalWidthsForFieldsetLegend() const
{
    return renderBlockLayoutClient(*this).computeIntrinsicLogicalWidthsForFieldsetLegend(*this);
}

LayoutSize RenderBlock::intrinsicSize() const
{
    return renderBlockLayoutClient(*this).intrinsicSize(*this);
}

void RenderBlock::updateInFlowDescendantTransformsAfterLayout()
{
    renderBlockLayoutClient(*this).updateInFlowDescendantTransformsAfterLayout(*this);
}

void RenderBlock::updateOutOfFlowDescendantTransformsAfterLayout()
{
    renderBlockLayoutClient(*this).updateOutOfFlowDescendantTransformsAfterLayout(*this);
}

void RenderBlock::paint(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    renderBlockPaintClient(*this).paint(*this, paintInfo, paintOffset);
}

void RenderBlock::paintObject(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    renderBlockPaintClient(*this).paintObject(*this, paintInfo, paintOffset);
}

void RenderBlock::paintChildren(PaintInfo& paintInfo, const LayoutPoint& paintOffset, PaintInfo& paintInfoForChild, bool usePrintRect)
{
    renderBlockPaintClient(*this).paintChildren(*this, paintInfo, paintOffset, paintInfoForChild, usePrintRect);
}

void RenderBlock::adjustBorderBoxRectForPainting(LayoutRect& paintRect)
{
    renderBlockPaintClient(*this).adjustBorderBoxRectForPainting(*this, paintRect);
}

LayoutRect RenderBlock::paintRectToClipOutFromBorder(const LayoutRect& paintRect)
{
    return renderBlockPaintClient(*this).paintRectToClipOutFromBorder(*this, paintRect);
}

void RenderBlock::addVisualOverflowFromTheme()
{
    // Without a painter there is no control drawn that could reach out of the box.
    if (paintServiceNeverInstalled(*this))
        return;
    renderBlockPaintClient(*this).addVisualOverflowFromTheme(*this);
}

void RenderBlock::styleWillChange(Style::Difference diff, const Style::ComputedStyle& newStyle)
{
    const Style::ComputedStyle* oldStyle = hasInitializedStyle() ? &style() : nullptr;
    setBlockLevelReplacedOrAtomicInline(newStyle.display().isInlineType());
    if (oldStyle) {
        removeOutOfFlowBoxesIfNeededOnStyleChange(*this, *oldStyle, newStyle);
        if (isLegend() && oldStyle->floating() == Float::None && newStyle.floating() != Float::None)
            setIsExcludedFromNormalLayout(false);
    }
    RenderBox::styleWillChange(diff, newStyle);
}

bool RenderBlock::scrollbarWidthDidChange(const Style::ComputedStyle& oldStyle, const Style::ComputedStyle& newStyle, ScrollbarOrientation orientation)
{
    return (orientation == ScrollbarOrientation::Vertical ? includeVerticalScrollbarSize() : includeHorizontalScrollbarSize()) && oldStyle.scrollbarWidth() != newStyle.scrollbarWidth();
}

bool RenderBlock::contentBoxLogicalWidthChanged(const Style::ComputedStyle& oldStyle, const Style::ComputedStyle& newStyle)
{
    if (newStyle.writingMode().isHorizontal()) {
        return oldStyle.usedBorderLeftWidth() != newStyle.usedBorderLeftWidth()
            || oldStyle.usedBorderRightWidth() != newStyle.usedBorderRightWidth()
            || oldStyle.paddingLeft() != newStyle.paddingLeft()
            || oldStyle.paddingRight() != newStyle.paddingRight()
            || scrollbarWidthDidChange(oldStyle, newStyle, ScrollbarOrientation::Vertical);
    }

    return oldStyle.usedBorderTopWidth() != newStyle.usedBorderTopWidth()
        || oldStyle.usedBorderBottomWidth() != newStyle.usedBorderBottomWidth()
        || oldStyle.paddingTop() != newStyle.paddingTop()
        || oldStyle.paddingBottom() != newStyle.paddingBottom()
        || scrollbarWidthDidChange(oldStyle, newStyle, ScrollbarOrientation::Horizontal);
}

bool RenderBlock::paddingBoxLogicalHeightChanged(const Style::ComputedStyle& oldStyle, const Style::ComputedStyle& newStyle)
{
    auto scrollbarHeightDidChange = [&] (auto orientation) {
        return (orientation == ScrollbarOrientation::Vertical ? includeVerticalScrollbarSize() : includeHorizontalScrollbarSize()) && oldStyle.scrollbarWidth() != newStyle.scrollbarWidth();
    };
    if (newStyle.writingMode().isHorizontal())
        return oldStyle.usedBorderTopWidth() != newStyle.usedBorderTopWidth() || oldStyle.usedBorderBottomWidth() != newStyle.usedBorderBottomWidth() || scrollbarHeightDidChange(ScrollbarOrientation::Horizontal);
    return oldStyle.usedBorderLeftWidth() != newStyle.usedBorderLeftWidth() || oldStyle.usedBorderRightWidth() != newStyle.usedBorderRightWidth() || scrollbarHeightDidChange(ScrollbarOrientation::Vertical);
}

void RenderBlock::styleDidChange(Style::Difference diff, const Style::ComputedStyle* oldStyle)
{
    RenderBox::styleDidChange(diff, oldStyle);

    if (oldStyle)
        adjustFragmentedFlowStateOnContainingBlockChangeIfNeeded(*oldStyle, style());

    propagateStyleToAnonymousChildren(StylePropagationType::BlockAndRubyChildren);

    // It's possible for our border/padding to change, but for the overall logical width of the block to
    // end up being the same. We keep track of this change so in layoutBlock, we can know to set relayoutChildren=true.
    auto shouldForceRelayoutChildren = false;
    if (oldStyle && diff == Style::DifferenceResult::Layout && needsLayout()) {
        // Out-of-flow boxes anchored to the padding box.
        shouldForceRelayoutChildren = contentBoxLogicalWidthChanged(*oldStyle, style()) || (outOfFlowBoxes() && paddingBoxLogicalHeightChanged(*oldStyle, style()));
    }
    setShouldForceRelayoutChildren(shouldForceRelayoutChildren);
}

RenderBlockRareData* RenderBlock::blockRareData() const
{
    if (!renderBlockHasRareData())
        return nullptr;
    ASSERT(gRareDataMap);
    return gRareDataMap->get(*this);
}

RenderBlockRareData& RenderBlock::ensureBlockRareData()
{
    if (!gRareDataMap)
        gRareDataMap = new RenderBlockRareDataMap;

    return *gRareDataMap->ensure(*this, [this] {
        setRenderBlockHasRareData(true);
        return makeUnique<RenderBlockRareData>();
    }).iterator->value;
}

void RenderBlock::clearLayoutOverflow()
{
    if (!m_overflow)
        return;

    if (visualOverflowRect() == borderBoxRect()) {
        // FIXME: Implement complete solution for fragments overflow.
        clearOverflow();
        return;
    }

    m_overflow->setLayoutOverflow(borderBoxRect());
    m_overflow->setContentArea(flippedContentBoxRect());
}

bool RenderBlock::establishesIndependentFormattingContextIgnoringDisplayType(const Style::ComputedStyle& style) const
{
    RefPtr element = this->element();
    if (!element) {
        ASSERT(isAnonymous());
        return false;
    }

    auto isBlockBoxWithPotentiallyScrollableOverflow = [&] {
        return style.display().isBlockType()
            && style.display().doesGenerateBlockContainer()
            && hasNonVisibleOverflow()
            && style.overflowX() != Overflow::Clip
            && style.overflowX() != Overflow::Visible;
    };

    return style.floating() != Float::None
        || style.hasOutOfFlowPosition()
        || isBlockBoxWithPotentiallyScrollableOverflow()
        || style.usedContain().contains(Style::ContainValue::Layout)
        || style.containerType().hasSizeContainment()
        || Style::ContainmentChecker { style, *element }.shouldApplyPaintContainment()
        || (style.display().isBlockType() && !style.blockStepSize().isNone());
}

bool RenderBlock::establishesIndependentFormattingContext() const
{
    auto& style = this->style();
    if (establishesIndependentFormattingContextIgnoringDisplayType(style))
        return true;

    if (isGridItem()) {
        // Grid items establish a new independent formatting context, unless they're a subgrid
        // https://drafts.csswg.org/css-grid-2/#grid-item-display
        if (!style.gridTemplateColumns().subgrid && !style.gridTemplateRows().subgrid)
            return true;
        // Masonry makes grid items not subgrids.
        if (auto* parentGridBox = dynamicDowncast<RenderGrid>(parent()))
            return parentGridBox->isMasonry();
    }

    return false;
}

bool RenderBlock::createsNewFormattingContext() const
{
    // Writing-mode changes establish an independent block formatting context
    // if the box is a block-container.
    // https://drafts.csswg.org/css-writing-modes/#block-flow
    if (isWritingModeRoot() && isBlockContainer())
        return true;
    auto& style = this->style();
    if (isBlockContainer() && !style.alignContent().isNormal())
        return true;
    return isNonReplacedAtomicInlineLevelBox()
        || style.display().isFlexibleBoxIncludingDeprecatedOrGridFormattingContextBox()
        || isFlexItemIncludingDeprecated()
        || isRenderTable()
        || isRenderTableCell()
        || isRenderTableCaption()
        || isFieldset()
        || isDocumentElementRenderer()
        || isRenderFragmentedFlow()
        || isRenderOrLegacyRenderSVGForeignObject()
        || style.specifiesColumns()
        || style.columnSpan() == ColumnSpan::All
        || style.display() == Style::DisplayType::BlockFlowRoot
        || establishesIndependentFormattingContext();
}

bool RenderBlock::shouldPaintSelectionGaps() const
{
    return selectionState() != HighlightState::None && style().usedVisibility() == Visibility::Visible && isSelectionRoot();
}

bool RenderBlock::isSelectionRoot() const
{
    if (isPseudoElement())
        return false;
    ASSERT(element() || isAnonymous());
        
    // FIXME: Eventually tables should have to learn how to fill gaps between cells, at least in simple non-spanning cases.
    if (isRenderTable())
        return false;

    if (isBody() || isDocumentElementRenderer() || hasNonVisibleOverflow()
        || isPositioned() || isFloating()
        || isRenderTableCell() || isNonReplacedAtomicInlineLevelBox()
        || isTransformed() || hasReflection() || hasMask() || isWritingModeRoot()
        || isRenderFragmentedFlow() || style().columnSpan() == ColumnSpan::All
        || isFlexItemIncludingDeprecated() || isGridItem())
        return true;
    
    if (view().selection().start()) {
        RefPtr startElement = view().selection().start()->node();
        if (startElement && startElement->rootEditableElement() == element())
            return true;
    }
    
    return false;
}

GapRects RenderBlock::selectionGapRectsForRepaint(const RenderLayerModelObject* repaintContainer)
{
    ASSERT(!needsLayout());

    if (!shouldPaintSelectionGaps())
        return { };

    FloatPoint containerPoint = localToContainerPoint(FloatPoint(), repaintContainer, MapCoordinatesMode::UseTransforms);
    LayoutPoint offsetFromRepaintContainer(containerPoint - toFloatSize(scrollPosition()));

#if ENABLE(TEXT_SELECTION)
    ASSERT(isSelectionRoot());
#endif
    LogicalSelectionOffsetCaches cache(*this);
    LayoutUnit lastTop;
    LayoutUnit lastLeft = logicalLeftSelectionOffset(*this, lastTop, cache);
    LayoutUnit lastRight = logicalRightSelectionOffset(*this, lastTop, cache);
    
    return selectionGaps(*this, offsetFromRepaintContainer, IntSize(), lastTop, lastLeft, lastRight, cache);
}

LayoutUnit blockDirectionOffset(RenderBlock& rootBlock, const LayoutSize& offsetFromRootBlock)
{
    return rootBlock.isHorizontalWritingMode() ? offsetFromRootBlock.height() : offsetFromRootBlock.width();
}

LayoutUnit inlineDirectionOffset(RenderBlock& rootBlock, const LayoutSize& offsetFromRootBlock)
{
    return rootBlock.isHorizontalWritingMode() ? offsetFromRootBlock.width() : offsetFromRootBlock.height();
}

LayoutRect RenderBlock::logicalRectToPhysicalRect(const LayoutPoint& rootBlockPhysicalPosition, const LayoutRect& logicalRect)
{
    LayoutRect result;
    if (isHorizontalWritingMode())
        result = logicalRect;
    else
        result = LayoutRect(logicalRect.y(), logicalRect.x(), logicalRect.height(), logicalRect.width());
    flipForWritingMode(result);
    result.moveBy(rootBlockPhysicalPosition);
    return result;
}

GapRects RenderBlock::selectionGaps(RenderBlock& rootBlock, const LayoutPoint& rootBlockPhysicalPosition, const LayoutSize& offsetFromRootBlock,
    LayoutUnit& lastLogicalTop, LayoutUnit& lastLogicalLeft, LayoutUnit& lastLogicalRight, const LogicalSelectionOffsetCaches& cache, const PaintInfo* paintInfo)
{
    // IMPORTANT: Callers of this method that intend for painting to happen need to do a save/restore.
    // Clip out floating and positioned objects when painting selection gaps.
    if (paintInfo) {
        // Note that we don't clip out overflow for positioned objects.  We just stick to the border box.
        LayoutRect flippedBlockRect(offsetFromRootBlock.width(), offsetFromRootBlock.height(), borderBoxWidth(), borderBoxHeight());
        rootBlock.flipForWritingMode(flippedBlockRect);
        flippedBlockRect.moveBy(rootBlockPhysicalPosition);
        renderBlockPaintClient(*this).clipOutOutOfFlowBoxes(*paintInfo, flippedBlockRect.location(), outOfFlowBoxes());
        if (isBody() || isDocumentElementRenderer()) { // The <body> must make sure to examine its containingBlock's positioned objects.
            for (auto* ancestor = containingBlock(); ancestor && !is<RenderView>(*ancestor); ancestor = ancestor->containingBlock())
                renderBlockPaintClient(*this).clipOutOutOfFlowBoxes(*paintInfo, LayoutPoint(ancestor->x(), ancestor->y()), ancestor->outOfFlowBoxes()); // FIXME: Not right for flipped writing modes.
        }
        clipOutFloatingBoxes(rootBlock, paintInfo, rootBlockPhysicalPosition, offsetFromRootBlock);
    }

    // FIXME: overflow: auto/scroll fragments need more math here, since painting in the border box is different from painting in the padding box (one is scrolled, the other is fixed).
    if (!is<RenderBlockFlow>(*this)) {
        // FIXME: Make multi-column selection gap filling work someday.
        return { };
    }

    if (isFlexItem() || isGridItem() || isDeprecatedFlexItem()) {
        // FIXME: Adding a selection gap to these blocks would produce correct (visual) result only if we could also paint selection gaps between them,
        // as we do for blocks in a BFC. Returning an empty gap rect here means we only paint the selection over the content,
        // as opposed to expand it all the way to the end of the container.
        return { };
    }

    if (isTransformed() || style().columnSpan() == ColumnSpan::All || isRenderFragmentedFlow()) {
        // FIXME: We should learn how to gap fill multiple columns and transforms eventually.
        lastLogicalTop = blockDirectionOffset(rootBlock, offsetFromRootBlock) + logicalHeight();
        lastLogicalLeft = logicalLeftSelectionOffset(rootBlock, logicalHeight(), cache);
        lastLogicalRight = logicalRightSelectionOffset(rootBlock, logicalHeight(), cache);
        return { };
    }

    GapRects result;
    if (childrenInline())
        result = inlineSelectionGaps(rootBlock, rootBlockPhysicalPosition, offsetFromRootBlock, lastLogicalTop, lastLogicalLeft, lastLogicalRight, cache, paintInfo);
    else
        result = blockSelectionGaps(rootBlock, rootBlockPhysicalPosition, offsetFromRootBlock, lastLogicalTop, lastLogicalLeft, lastLogicalRight, cache, paintInfo);

    // Fill the vertical gap all the way to the bottom of our block if the selection extends past our block.
    if (&rootBlock == this && (selectionState() != HighlightState::Both && selectionState() != HighlightState::End)) {
        result.uniteCenter(blockSelectionGap(rootBlock, rootBlockPhysicalPosition, offsetFromRootBlock,
            lastLogicalTop, lastLogicalLeft, lastLogicalRight, logicalHeight(), cache, paintInfo));
    }

    return result;
}

GapRects NODELETE RenderBlock::inlineSelectionGaps(RenderBlock&, const LayoutPoint&, const LayoutSize&, LayoutUnit&, LayoutUnit&, LayoutUnit&, const LogicalSelectionOffsetCaches&, const PaintInfo*)
{
    ASSERT_NOT_REACHED();
    return GapRects();
}

GapRects RenderBlock::blockSelectionGaps(RenderBlock& rootBlock, const LayoutPoint& rootBlockPhysicalPosition, const LayoutSize& offsetFromRootBlock,
    LayoutUnit& lastLogicalTop, LayoutUnit& lastLogicalLeft, LayoutUnit& lastLogicalRight, const LogicalSelectionOffsetCaches& cache, const PaintInfo* paintInfo)
{
    ASSERT(!isSkippedContent());

    if (isSkippedContentRoot(*this))
        return { };

    // Jump right to the first block child that contains some selected objects.
    RenderBox* curr;
    for (curr = firstChildBox(); curr && curr->selectionState() == HighlightState::None; curr = curr->nextSiblingBox()) { }
    
    if (!curr)
        return { };

    LogicalSelectionOffsetCaches childCache(*this, cache);

    GapRects result;
    for (bool sawSelectionEnd = false; curr && !sawSelectionEnd; curr = curr->nextSiblingBox()) {
        HighlightState childState = curr->selectionState();
        if (childState == HighlightState::Both || childState == HighlightState::End)
            sawSelectionEnd = true;

        if (curr->isFloatingOrOutOfFlowPositioned())
            continue; // We must be a normal flow object in order to even be considered.

        if (curr->isInFlowPositioned() && curr->hasLayer()) {
            // If the relposition offset is anything other than 0, then treat this just like an absolute positioned element.
            // Just disregard it completely.
            LayoutSize relOffset = curr->layer()->offsetForInFlowPosition();
            if (relOffset.width() || relOffset.height())
                continue;
        }

        // FIXME: Eventually we won't special-case table and other layout roots like this.
        auto propagatesSelectionToChildren = isAnyOf<RenderTable, RenderFlexibleBox, RenderDeprecatedFlexibleBox, RenderGrid>(*curr);
        auto paintsOwnSelection = curr->shouldPaintSelectionGaps() || propagatesSelectionToChildren;
        bool fillBlockGaps = paintsOwnSelection || (curr->canBeSelectionLeaf() && childState != HighlightState::None);
        if (fillBlockGaps) {
            // We need to fill the vertical gap above this object.
            if (childState == HighlightState::End || childState == HighlightState::Inside) {
                // Fill the gap above the object.
                result.uniteCenter(blockSelectionGap(rootBlock, rootBlockPhysicalPosition, offsetFromRootBlock,
                    lastLogicalTop, lastLogicalLeft, lastLogicalRight, curr->logicalTop(), cache, paintInfo));
            }

            // Only fill side gaps for objects that paint their own selection if we know for sure the selection is going to extend all the way *past*
            // our object.  We know this if the selection did not end inside our object.
            if (paintsOwnSelection && (childState == HighlightState::Start || sawSelectionEnd))
                childState = HighlightState::None;

            // Fill side gaps on this object based off its state.
            bool leftGap, rightGap;
            getSelectionGapInfo(childState, leftGap, rightGap);

            if (leftGap)
                result.uniteLeft(logicalLeftSelectionGap(rootBlock, rootBlockPhysicalPosition, offsetFromRootBlock, this, curr->logicalLeft(), curr->logicalTop(), curr->logicalHeight(), cache, paintInfo));
            if (rightGap)
                result.uniteRight(logicalRightSelectionGap(rootBlock, rootBlockPhysicalPosition, offsetFromRootBlock, this, curr->logicalRight(), curr->logicalTop(), curr->logicalHeight(), cache, paintInfo));

            // Update lastLogicalTop to be just underneath the object.  lastLogicalLeft and lastLogicalRight extend as far as
            // they can without bumping into floating or positioned objects.  Ideally they will go right up
            // to the border of the root selection block.
            lastLogicalTop = blockDirectionOffset(rootBlock, offsetFromRootBlock) + curr->logicalBottom();
            lastLogicalLeft = logicalLeftSelectionOffset(rootBlock, curr->logicalBottom(), cache);
            lastLogicalRight = logicalRightSelectionOffset(rootBlock, curr->logicalBottom(), cache);
        } else if (childState != HighlightState::None) {
            if (auto* renderBlock = dynamicDowncast<RenderBlock>(*curr)) {
                // We must be a block that has some selected object inside it, so recur.
                result.unite(renderBlock->selectionGaps(rootBlock, rootBlockPhysicalPosition, LayoutSize(offsetFromRootBlock.width() + curr->x(), offsetFromRootBlock.height() + curr->y()),
                    lastLogicalTop, lastLogicalLeft, lastLogicalRight, childCache, paintInfo));
            }
        }
    }
    return result;
}

LayoutRect RenderBlock::blockSelectionGap(RenderBlock& rootBlock, const LayoutPoint& rootBlockPhysicalPosition, const LayoutSize& offsetFromRootBlock,
    LayoutUnit lastLogicalTop, LayoutUnit lastLogicalLeft, LayoutUnit lastLogicalRight, LayoutUnit logicalBottom, const LogicalSelectionOffsetCaches& cache, const PaintInfo* paintInfo)
{
    LayoutUnit logicalTop = lastLogicalTop;
    LayoutUnit logicalHeight = blockDirectionOffset(rootBlock, offsetFromRootBlock) + logicalBottom - logicalTop;
    if (logicalHeight <= 0)
        return LayoutRect();

    // Get the selection offsets for the bottom of the gap
    LayoutUnit logicalLeft = std::max(lastLogicalLeft, logicalLeftSelectionOffset(rootBlock, logicalBottom, cache));
    LayoutUnit logicalRight = std::min(lastLogicalRight, logicalRightSelectionOffset(rootBlock, logicalBottom, cache));
    LayoutUnit logicalWidth = logicalRight - logicalLeft;
    if (logicalWidth <= 0)
        return LayoutRect();

    LayoutRect gapRect = rootBlock.logicalRectToPhysicalRect(rootBlockPhysicalPosition, LayoutRect(logicalLeft, logicalTop, logicalWidth, logicalHeight));
    if (paintInfo)
        renderBlockPaintClient(*this).fillSelectionGap(*this, *paintInfo, gapRect, *this);
    return gapRect;
}

LayoutRect RenderBlock::logicalLeftSelectionGap(RenderBlock& rootBlock, const LayoutPoint& rootBlockPhysicalPosition, const LayoutSize& offsetFromRootBlock, RenderElement* selObj, LayoutUnit logicalLeft, LayoutUnit logicalTop, LayoutUnit logicalHeight, const LogicalSelectionOffsetCaches& cache, const PaintInfo* paintInfo)
{
    LayoutUnit rootBlockLogicalTop = blockDirectionOffset(rootBlock, offsetFromRootBlock) + logicalTop;
    LayoutUnit rootBlockLogicalLeft = std::max(logicalLeftSelectionOffset(rootBlock, logicalTop, cache), logicalLeftSelectionOffset(rootBlock, logicalTop + logicalHeight, cache));
    LayoutUnit rootBlockLogicalRight = std::min(inlineDirectionOffset(rootBlock, offsetFromRootBlock) + logicalLeft,
        std::min(logicalRightSelectionOffset(rootBlock, logicalTop, cache), logicalRightSelectionOffset(rootBlock, logicalTop + logicalHeight, cache)));
    LayoutUnit rootBlockLogicalWidth = rootBlockLogicalRight - rootBlockLogicalLeft;
    if (rootBlockLogicalWidth <= 0)
        return LayoutRect();

    LayoutRect gapRect = rootBlock.logicalRectToPhysicalRect(rootBlockPhysicalPosition, LayoutRect(rootBlockLogicalLeft, rootBlockLogicalTop, rootBlockLogicalWidth, logicalHeight));
    if (paintInfo)
        renderBlockPaintClient(*this).fillSelectionGap(*this, *paintInfo, gapRect, *selObj);
    return gapRect;
}

LayoutRect RenderBlock::logicalRightSelectionGap(RenderBlock& rootBlock, const LayoutPoint& rootBlockPhysicalPosition, const LayoutSize& offsetFromRootBlock, RenderElement* selObj, LayoutUnit logicalRight, LayoutUnit logicalTop, LayoutUnit logicalHeight, const LogicalSelectionOffsetCaches& cache, const PaintInfo* paintInfo)
{
    LayoutUnit rootBlockLogicalTop = blockDirectionOffset(rootBlock, offsetFromRootBlock) + logicalTop;
    LayoutUnit rootBlockLogicalLeft = std::max(inlineDirectionOffset(rootBlock, offsetFromRootBlock) + logicalRight,
        std::max(logicalLeftSelectionOffset(rootBlock, logicalTop, cache), logicalLeftSelectionOffset(rootBlock, logicalTop + logicalHeight, cache)));
    LayoutUnit rootBlockLogicalRight = std::min(logicalRightSelectionOffset(rootBlock, logicalTop, cache), logicalRightSelectionOffset(rootBlock, logicalTop + logicalHeight, cache));
    LayoutUnit rootBlockLogicalWidth = rootBlockLogicalRight - rootBlockLogicalLeft;
    if (rootBlockLogicalWidth <= 0)
        return LayoutRect();

    LayoutRect gapRect = rootBlock.logicalRectToPhysicalRect(rootBlockPhysicalPosition, LayoutRect(rootBlockLogicalLeft, rootBlockLogicalTop, rootBlockLogicalWidth, logicalHeight));
    if (paintInfo)
        renderBlockPaintClient(*this).fillSelectionGap(*this, *paintInfo, gapRect, *selObj);
    return gapRect;
}

void RenderBlock::getSelectionGapInfo(HighlightState state, bool& leftGap, bool& rightGap)
{
    bool ltr = writingMode().isLogicalLeftInlineStart();
    leftGap = (state == RenderObject::HighlightState::Inside) || (state == RenderObject::HighlightState::End && ltr) || (state == RenderObject::HighlightState::Start && !ltr);
    rightGap = (state == RenderObject::HighlightState::Inside) || (state == RenderObject::HighlightState::Start && ltr) || (state == RenderObject::HighlightState::End && !ltr);
}

LayoutUnit RenderBlock::logicalLeftSelectionOffset(RenderBlock& rootBlock, LayoutUnit position, const LogicalSelectionOffsetCaches& cache)
{
    LayoutUnit logicalLeft = logicalLeftOffsetForLine(position);
    if (logicalLeft == logicalLeftOffsetForContent()) {
        if (&rootBlock != this) // The border can potentially be further extended by our containingBlock().
            return cache.containingBlockInfo(*this).logicalLeftSelectionOffset(rootBlock, position + logicalTop());
        return logicalLeft;
    }

    auto* containingBlock = this;
    const LogicalSelectionOffsetCaches* currentCache = &cache;
    while (containingBlock != &rootBlock) {
        logicalLeft += containingBlock->logicalLeft();

        ASSERT(currentCache);
        auto info = currentCache->containingBlockInfo(*containingBlock);
        containingBlock = info.block();
        if (!containingBlock)
            break;
        currentCache = info.cache();
    }
    return logicalLeft;
}

LayoutUnit RenderBlock::logicalRightSelectionOffset(RenderBlock& rootBlock, LayoutUnit position, const LogicalSelectionOffsetCaches& cache)
{
    LayoutUnit logicalRight = logicalRightOffsetForLine(position);
    if (logicalRight == logicalRightOffsetForContent()) {
        if (&rootBlock != this) // The border can potentially be further extended by our containingBlock().
            return cache.containingBlockInfo(*this).logicalRightSelectionOffset(rootBlock, position + logicalTop());
        return logicalRight;
    }

    auto* containingBlock = this;
    const LogicalSelectionOffsetCaches* currentCache = &cache;
    while (containingBlock != &rootBlock) {
        logicalRight += containingBlock->logicalLeft();

        ASSERT(currentCache);
        auto info = currentCache->containingBlockInfo(*containingBlock);
        containingBlock = info.block();
        if (!containingBlock)
            break;
        currentCache = info.cache();
    }
    return logicalRight;
}

bool RenderBlock::isContainingBlockAncestorFor(RenderObject& renderer) const
{
    for (const auto* ancestor = renderer.containingBlock(); ancestor; ancestor = ancestor->containingBlock()) {
        if (ancestor == this)
            return true;
    }
    return false;
}

LayoutUnit RenderBlock::textIndentOffset() const
{
    // The offset of the first line. 'hanging' indents all the other lines instead.
    if (style().textIndent().hanging)
        return { };

    LayoutUnit cw;
    if (style().textIndent().amount.isPercentOrCalculated())
        cw = contentBoxLogicalWidth();
    return Style::evaluate<LayoutUnit>(style().textIndent().amount, cw, style().usedZoomForLength());
}

LayoutUnit RenderBlock::logicalLeftOffsetForContent() const
{
    LayoutUnit logicalLeftOffset = writingMode().isHorizontal() ? borderLeft() + paddingLeft() : borderTop() + paddingTop();
    if (isHorizontalWritingMode() && shouldPlaceVerticalScrollbarOnLeft())
        logicalLeftOffset += verticalScrollbarWidth();
    return logicalLeftOffset;
}

LayoutUnit RenderBlock::logicalRightOffsetForContent() const
{
    LayoutUnit logicalRightOffset = writingMode().isHorizontal() ? borderLeft() + paddingLeft() : borderTop() + paddingTop();
    if (isHorizontalWritingMode() && shouldPlaceVerticalScrollbarOnLeft())
        logicalRightOffset += verticalScrollbarWidth();
    logicalRightOffset += contentBoxLogicalWidth();
    return logicalRightOffset;
}

bool RenderBlock::isPointInOverflowControl(HitTestResult& result, const LayoutPoint& locationInContainer, const LayoutPoint& accumulatedOffset)
{
    if (!scrollsOverflow())
        return false;
    if (CheckedPtr scrollableArea = layer() ? layer()->scrollableArea() : nullptr)
        return scrollableArea->hitTestOverflowControls(result, roundedIntPoint(locationInContainer - toLayoutSize(accumulatedOffset)));
    return false;
}

Node* RenderBlock::nodeForHitTest() const
{
    if (auto type = style().pseudoElementType()) {
        switch (*type) {
        case PseudoElementType::Backdrop:
            // If we're a ::backdrop pseudo-element, we should hit-test to the element that generated it.
            // This matches the behavior that other browsers have.
            for (auto& element : document().topLayerElements()) {
                if (!element->renderer())
                    continue;
                ASSERT(element->renderer()->pseudoElementRenderer(PseudoElementType::Backdrop));
                if (element->renderer()->pseudoElementRenderer(PseudoElementType::Backdrop) == this)
                    return element.ptr();
            }
            ASSERT_NOT_REACHED();
            break;

        case PseudoElementType::ViewTransition:
        case PseudoElementType::ViewTransitionGroup:
        case PseudoElementType::ViewTransitionImagePair:
            // The view transition pseudo-elements should hit-test to their originating element (the document element).
            return document().documentElement();

        default:
            break;
        }
    }

    return element();
}

bool RenderBlock::hitTestChildren(const HitTestRequest& request, HitTestResult& result, const HitTestLocation& locationInContainer, const LayoutPoint& adjustedLocation, HitTestAction hitTestAction)
{
    ASSERT(!isSkippedContentRoot(*this));

    // Hit test descendants first.
    const LayoutSize localOffset = toLayoutSize(adjustedLocation);
    const LayoutSize scrolledOffset(localOffset - toLayoutSize(scrollPosition()));

    if (hitTestAction == HitTestAction::Float && hitTestFloats(request, result, locationInContainer, toLayoutPoint(scrolledOffset)))
        return true;
    if (hitTestContents(request, result, locationInContainer, toLayoutPoint(scrolledOffset), hitTestAction)) {
        updateHitTestResult(result, flipForWritingMode(locationInContainer.point() - localOffset));
        return true;
    }
    return false;
}

bool RenderBlock::nodeAtPoint(const HitTestRequest& request, HitTestResult& result, const HitTestLocation& locationInContainer, const LayoutPoint& accumulatedOffset, HitTestAction hitTestAction)
{
    const LayoutPoint adjustedLocation(accumulatedOffset + location());
    const LayoutSize localOffset = toLayoutSize(adjustedLocation);

    // Check if we need to do anything at all.
    if (!hitTestVisualOverflow(locationInContainer, accumulatedOffset))
        return false;

    if ((hitTestAction == HitTestAction::BlockBackground || hitTestAction == HitTestAction::ChildBlockBackground)
        && visibleToHitTesting(request) && isPointInOverflowControl(result, locationInContainer.point(), adjustedLocation)) {
        updateHitTestResult(result, locationInContainer.point() - localOffset);
        // FIXME: isPointInOverflowControl() doesn't handle rect-based tests yet.
        if (result.addNodeToListBasedTestResult(protect(nodeForHitTest()).get(), request, locationInContainer) == HitTestProgress::Stop)
           return true;
    }

    if (!hitTestClipPath(locationInContainer, accumulatedOffset))
        return false;

    auto shouldHittestContent = !isSkippedContentRoot(*this);
    if (shouldHittestContent) {
        // If we have clipping, then we can't have any spillout.
        bool useClip = (hasControlClip() || hasNonVisibleOverflow());
        bool checkChildren = !useClip || (hasControlClip() ? locationInContainer.intersects(controlClipRect(adjustedLocation)) : locationInContainer.intersects(overflowClipRect(adjustedLocation, OverlayScrollbarSizeRelevancy::IncludeOverlayScrollbarSize)));
        if (checkChildren && hitTestChildren(request, result, locationInContainer, adjustedLocation, hitTestAction))
            return true;

        if (!checkChildren && hitTestExcludedChildrenInBorder(request, result, locationInContainer, adjustedLocation, hitTestAction))
            return true;
    }

    if (!hitTestBorderRadius(locationInContainer, accumulatedOffset))
        return false;

    // Now hit test our background
    if (hitTestAction == HitTestAction::BlockBackground || hitTestAction == HitTestAction::ChildBlockBackground) {
        LayoutRect boundsRect(adjustedLocation, borderBoxSize());
        if (visibleToHitTesting(request) && locationInContainer.intersects(boundsRect)) {
            updateHitTestResult(result, flipForWritingMode(locationInContainer.point() - localOffset));
            if (result.addNodeToListBasedTestResult(protect(nodeForHitTest()).get(), request, locationInContainer, boundsRect) == HitTestProgress::Stop)
                return true;
        }
    }

    return false;
}

bool RenderBlock::hitTestContents(const HitTestRequest& request, HitTestResult& result, const HitTestLocation& locationInContainer, const LayoutPoint& accumulatedOffset, HitTestAction hitTestAction)
{
    if (childrenInline() && !isRenderTable()) {
        if (style().isSkippedRootOrSkippedContent())
            return false;
        return hitTestInlineChildren(request, result, locationInContainer, accumulatedOffset, hitTestAction);
    }

    // Hit test our children.
    HitTestAction childHitTest = hitTestAction;
    if (hitTestAction == HitTestAction::ChildBlockBackgrounds)
        childHitTest = HitTestAction::ChildBlockBackground;
    for (auto* child = lastChildBox(); child; child = child->previousSiblingBox()) {
        LayoutPoint childPoint = flipForWritingModeForChild(*child, accumulatedOffset);
        if (!child->hasSelfPaintingLayer() && !child->isFloating() && child->nodeAtPoint(request, result, locationInContainer, childPoint, childHitTest))
            return true;
    }

    return false;
}

static inline bool isEditingBoundary(RenderElement* ancestor, RenderBox& child)
{
    ASSERT(!ancestor || ancestor->nonPseudoElement());
    ASSERT(child.nonPseudoElement());
    return !ancestor || !ancestor->parent() || (ancestor->hasLayer() && ancestor->parent()->isRenderView())
        || protect(ancestor->nonPseudoElement())->hasEditableStyle() == protect(child.nonPseudoElement())->hasEditableStyle();
}

// FIXME: This function should go on RenderObject as an instance method. Then
// all cases in which positionForPoint recurs could call this instead to
// prevent crossing editable boundaries. This would require many tests.
PositionWithAffinity positionForPointRespectingEditingBoundaries(RenderBlock& parent, RenderBox& child, const LayoutPoint& pointInParentCoordinates, HitTestSource source)
{
    LayoutPoint childLocation = child.location();
    if (child.isInFlowPositioned())
        childLocation += child.offsetForInFlowPosition();

    // FIXME: This is wrong if the child's writing-mode is different from the parent's.
    LayoutPoint pointInChildCoordinates(toLayoutPoint(pointInParentCoordinates - childLocation));

    // If this is an anonymous renderer, we just recur normally
    RefPtr childElement= child.nonPseudoElement();
    if (!childElement)
        return child.positionForPoint(pointInChildCoordinates, source, nullptr);

    // Otherwise, first make sure that the editability of the parent and child agree.
    // If they don't agree, then we return a visible position just before or after the child
    RenderElement* ancestor = &parent;
    while (ancestor && !ancestor->nonPseudoElement())
        ancestor = ancestor->parent();

    // If we can't find an ancestor to check editability on, or editability is unchanged, we recur like normal
    if (isEditingBoundary(ancestor, child))
        return child.positionForPoint(pointInChildCoordinates, source, nullptr);

    // Otherwise return before or after the child, depending on if the click was to the logical left or logical right of the child
    LayoutUnit childMiddle = parent.logicalWidthForChild(child) / 2;
    LayoutUnit logicalLeft = parent.isHorizontalWritingMode() ? pointInChildCoordinates.x() : pointInChildCoordinates.y();
    if (logicalLeft < childMiddle)
        return ancestor->createPositionWithAffinity(childElement->computeNodeIndex(), Affinity::Downstream);
    return ancestor->createPositionWithAffinity(childElement->computeNodeIndex() + 1, Affinity::Upstream);
}

PositionWithAffinity RenderBlock::positionForPointWithInlineChildren(const LayoutPoint&, HitTestSource)
{
    ASSERT_NOT_REACHED();
    return PositionWithAffinity();
}

static inline bool NODELETE isChildHitTestCandidate(const RenderBox& box, HitTestSource source)
{
    auto visibility = source == HitTestSource::Script ? box.style().visibility() : box.style().usedVisibility();
    return box.borderBoxHeight() && visibility == Visibility::Visible && !box.isOutOfFlowPositioned() && !box.isRenderFragmentedFlow();
}

// Valid candidates in a FragmentedFlow must be rendered by the fragment.
static inline bool isChildHitTestCandidate(const RenderBox& box, const RenderFragmentContainer* fragment, const LayoutPoint& point, HitTestSource source)
{
    if (!isChildHitTestCandidate(box, source))
        return false;
    if (!fragment)
        return true;
    auto& block = [&]() -> const RenderBlock& {
        if (auto* block = dynamicDowncast<RenderBlock>(box))
            return *block;
        return *box.containingBlock();
    }();
    return block.fragmentAtBlockOffset(point.y()) == fragment;
}

PositionWithAffinity RenderBlock::positionForPoint(const LayoutPoint& point, HitTestSource source, const RenderFragmentContainer* fragment)
{
    if (isRenderTable())
        return RenderBox::positionForPoint(point, source, fragment);

    if (isBlockLevelReplacedOrAtomicInline()) {
        // FIXME: This seems wrong when the object's writing-mode doesn't match the line's writing-mode.
        LayoutUnit pointLogicalLeft = isHorizontalWritingMode() ? point.x() : point.y();
        LayoutUnit pointLogicalTop = isHorizontalWritingMode() ? point.y() : point.x();

        if (pointLogicalLeft < 0)
            return createPositionWithAffinity(caretMinOffset(), Affinity::Downstream);
        if (pointLogicalLeft >= logicalWidth())
            return createPositionWithAffinity(caretMaxOffset(), Affinity::Downstream);
        if (pointLogicalTop < 0)
            return createPositionWithAffinity(caretMinOffset(), Affinity::Downstream);
        if (pointLogicalTop >= logicalHeight())
            return createPositionWithAffinity(caretMaxOffset(), Affinity::Downstream);
    }
    if (isFlexibleBoxIncludingDeprecated() || isRenderGrid())
        return RenderBox::positionForPoint(point, source, fragment);

    LayoutPoint pointInContents = point;
    offsetForContents(pointInContents);
    LayoutPoint pointInLogicalContents(pointInContents);
    if (!isHorizontalWritingMode())
        pointInLogicalContents = pointInLogicalContents.transposedPoint();

    if (childrenInline())
        return positionForPointWithInlineChildren(pointInLogicalContents, source);

    RenderBox* lastCandidateBox = lastChildBox();

    if (!fragment)
        fragment = fragmentAtBlockOffset(pointInLogicalContents.y());

    while (lastCandidateBox && !isChildHitTestCandidate(*lastCandidateBox, fragment, pointInLogicalContents, source))
        lastCandidateBox = lastCandidateBox->previousSiblingBox();

    bool blocksAreFlipped = writingMode().isBlockFlipped();
    if (lastCandidateBox) {
        if (pointInLogicalContents.y() > logicalTopForChild(*lastCandidateBox)
            || (!blocksAreFlipped && pointInLogicalContents.y() == logicalTopForChild(*lastCandidateBox)))
            return positionForPointRespectingEditingBoundaries(*this, *lastCandidateBox, pointInContents, source);

        for (auto& childBox : childrenOfType<RenderBox>(*this)) {
            if (!isChildHitTestCandidate(childBox, fragment, pointInLogicalContents, source))
                continue;
            auto childLogicalBottom = logicalTopForChild(childBox) + logicalHeightForChild(childBox);
            if (auto* blockFlow = dynamicDowncast<RenderBlockFlow>(childBox))
                childLogicalBottom = std::max(childLogicalBottom, blockFlow->lowestFloatLogicalBottom());
            // We hit child if our click is above the bottom of its padding box (like IE6/7 and FF3).
            if (pointInLogicalContents.y() < childLogicalBottom || (blocksAreFlipped && pointInLogicalContents.y() == childLogicalBottom))
                return positionForPointRespectingEditingBoundaries(*this, childBox, pointInContents, source);
        }
    }

    // We only get here if there are no hit test candidate children below the click.
    return RenderBox::positionForPoint(point, source, fragment);
}

void RenderBlock::offsetForContents(LayoutPoint& offset) const
{
    offset = flipForWritingMode(offset);
    offset += toLayoutSize(scrollPosition());
    offset = flipForWritingMode(offset);
}

bool RenderBlock::hasLineIfEmpty() const
{
    RefPtr element = this->element();
    return element && element->isRootEditableElement();
}

std::optional<LayoutUnit> RenderBlock::firstLineBaseline() const
{
    if (shouldApplyLayoutContainment())
        return { };

    if (isWritingModeRoot() && !isFlexItem())
        return { };

    auto firstInFlowBaseline = [&] -> std::optional<LayoutUnit> {
        for (CheckedPtr child = firstInFlowChildBox(); child; child = child->nextInFlowSiblingBox()) {
            if (child->isLegend() && child->isExcludedFromNormalLayout())
                continue;
            if (auto baseline = child->firstLineBaseline())
                return child->logicalTop() + *baseline;
        }
        return { };
    };
    return firstInFlowBaseline();
}

std::optional<LayoutUnit> RenderBlock::lastLineBaseline() const
{
    if (shouldApplyLayoutContainment())
        return { };

    if (isWritingModeRoot() && !isFlexItem())
        return { };

    auto lastInFlowBaseline = [&] -> std::optional<LayoutUnit> {
        for (CheckedPtr child = lastInFlowChildBox(); child; child = child->previousInFlowSiblingBox()) {
            if (child->isLegend() && child->isExcludedFromNormalLayout())
                continue;
            if (auto baseline = child->lastLineBaseline())
                return child->logicalTop() + *baseline;
        }
        return { };
    };
    return lastInFlowBaseline();
}

static inline bool NODELETE isRenderBlockFlowOrRenderButton(RenderElement& renderElement)
{
    // We include isRenderButton in this check because buttons are implemented
    // using flex box but should still support first-line|first-letter.
    // The flex box and specs require that flex box and grid do not support
    // first-line|first-letter, though.
    // FIXME: Remove when buttons are implemented with align-items instead of
    // flex box.
    return renderElement.isRenderBlockFlow() || renderElement.isRenderButton();
}

static inline RenderBlock* findFirstLetterBlock(RenderBlock* start)
{
    RenderBlock* firstLetterBlock = start;
    while (true) {
        bool canHaveFirstLetterRenderer = firstLetterBlock->style().hasPseudoStyle(PseudoElementType::FirstLetter)
            && firstLetterBlock->canHaveGeneratedChildren()
            && isRenderBlockFlowOrRenderButton(*firstLetterBlock);
        if (canHaveFirstLetterRenderer)
            return firstLetterBlock;

        RenderElement* parentBlock = firstLetterBlock->parent();
        if (firstLetterBlock->isBlockLevelReplacedOrAtomicInline() || !parentBlock || parentBlock->firstChild() != firstLetterBlock
            || !isRenderBlockFlowOrRenderButton(*parentBlock))
            return nullptr;
        firstLetterBlock = downcast<RenderBlock>(parentBlock);
    } 

    return nullptr;
}

// Whether the first line of the block around this box can be in it (CSS Pseudo-Elements 4, 2.1). It is the first block there that
// decides, also when it has no line, and it has to be in the same block formatting context.
static bool NODELETE canHaveFirstLineOfParent(const RenderElement& box)
{
    if (box.isInline() || box.isAnonymousBlock() || is<RenderMultiColumnFlow>(box))
        return true;
    auto& style = box.style();
    return is<RenderBlockFlow>(box) && !is<RenderTextControl>(box)
        && (style.display() == Style::DisplayType::BlockFlow || style.display() == Style::DisplayType::BlockFlowListItem)
        && style.overflowX() == Overflow::Visible && style.overflowY() == Overflow::Visible;
}

std::pair<RenderObject*, RenderElement*> RenderBlock::firstLetterAndContainer(RenderObject* skipThisAsFirstLetter)
{
    // Don't recur
    if (style().pseudoElementType() == PseudoElementType::FirstLetter)
        return { };
    
    RenderElement* firstLetterContainer = findFirstLetterBlock(this);
    if (!firstLetterContainer)
        return { };
    
    // Drill into inlines looking for our first text descendant.
    auto* firstLetter = firstLetterContainer->firstChild();
    auto nextAfter = [&](RenderObject& renderer) -> RenderObject* {
        for (auto* current = &renderer; current != firstLetterContainer; current = current->parent()) {
            if (auto* next = current->nextSibling())
                return next;
            // A block without a letter in it still has the first line, or comes before it.
            if (auto* parent = current->parent(); parent != firstLetterContainer && !parent->isInline() && !parent->isAnonymous())
                return nullptr;
        }
        return nullptr;
    };
    while (firstLetter) {
        if (auto* text = dynamicDowncast<RenderText>(*firstLetter)) {
            // White space that collapses has no letter. What a first letter left of its text is where that letter was.
            auto* fragment = dynamicDowncast<RenderTextFragment>(*text);
            bool isRemainingText = fragment && fragment->firstLetter();
            if (text == skipThisAsFirstLetter || (!isRemainingText && !is<RenderCounter>(*text) && text->containsOnlyCollapsibleWhitespace())) {
                firstLetter = nextAfter(*text);
                continue;
            }
            break;
        }

        RenderElement& current = downcast<RenderElement>(*firstLetter);
        // The box of a first letter is not content of its own: the text it was made from follows it.
        if (is<RenderListMarker>(current) || current.isFirstLetter() || current.isFloatingOrOutOfFlowPositioned())
            firstLetter = nextAfter(current);
        else if (current.isBlockLevelReplacedOrAtomicInline() || isAnyOf<RenderButton, RenderMenuList>(current))
            break;
        else if (current.isFlexibleBoxIncludingDeprecated() || current.isRenderGrid())
            return { };
        else if (current.style().hasPseudoStyle(PseudoElementType::FirstLetter) && current.canHaveGeneratedChildren())  {
            // We found a lower-level node with first-letter, which supersedes the higher-level style
            firstLetterContainer = &current;
            firstLetter = current.firstChild();
        } else if (!canHaveFirstLineOfParent(current))
            return { };
        else if (auto* quote = dynamicDowncast<RenderQuote>(current); quote && quote->isWaitingForText()) {
            // The quote looks for the first letter again when it has its mark.
            return { };
        } else if (!current.firstChild() && (is<RenderInline>(current) || current.isAnonymousBlock()))
            firstLetter = nextAfter(current);
        else
            firstLetter = current.firstChild();
    }
    
    if (!firstLetter)
        return { };

    return { firstLetter, firstLetterContainer };
}

RenderFragmentedFlow* RenderBlock::cachedEnclosingFragmentedFlow() const
{
    RenderBlockRareData* rareData = blockRareData();

    if (!rareData || !rareData->m_enclosingFragmentedFlow)
        return nullptr;

    return rareData->m_enclosingFragmentedFlow.value().get();
}

bool RenderBlock::cachedEnclosingFragmentedFlowNeedsUpdate() const
{
    RenderBlockRareData* rareData = blockRareData();

    if (!rareData || !rareData->m_enclosingFragmentedFlow)
        return true;

    return false;
}

void RenderBlock::setCachedEnclosingFragmentedFlowNeedsUpdate()
{
    RenderBlockRareData& rareData = ensureBlockRareData();
    rareData.m_enclosingFragmentedFlow = std::nullopt;
}

RenderFragmentedFlow* RenderBlock::updateCachedEnclosingFragmentedFlow(RenderFragmentedFlow* fragmentedFlow) const
{
    if (!fragmentedFlow) {
        if (auto* rareData = const_cast<RenderBlock&>(*this).blockRareData())
            rareData->m_enclosingFragmentedFlow = { };
        return { };
    }

    const_cast<RenderBlock&>(*this).ensureBlockRareData().m_enclosingFragmentedFlow = fragmentedFlow;
    return fragmentedFlow;
}

RenderFragmentedFlow* RenderBlock::locateEnclosingFragmentedFlow() const
{
    RenderBlockRareData* rareData = blockRareData();
    if (!rareData || !rareData->m_enclosingFragmentedFlow)
        return updateCachedEnclosingFragmentedFlow(RenderBox::locateEnclosingFragmentedFlow());

    ASSERT(rareData->m_enclosingFragmentedFlow.value() == RenderBox::locateEnclosingFragmentedFlow());
    return rareData->m_enclosingFragmentedFlow.value().get();
}

void RenderBlock::resetEnclosingFragmentedFlowAndChildInfoIncludingDescendants(RenderFragmentedFlow* fragmentedFlow)
{
    if (fragmentedFlowState() == FragmentedFlowState::NotInsideFlow)
        return;

    if (auto* cachedFragmentedFlow = cachedEnclosingFragmentedFlow())
        fragmentedFlow = cachedFragmentedFlow;
    setCachedEnclosingFragmentedFlowNeedsUpdate();
    RenderElement::resetEnclosingFragmentedFlowAndChildInfoIncludingDescendants(fragmentedFlow);
}

LayoutUnit RenderBlock::paginationStrut() const
{
    RenderBlockRareData* rareData = blockRareData();
    return rareData ? rareData->m_paginationStrut : 0_lu;
}

LayoutUnit RenderBlock::pageLogicalOffset() const
{
    RenderBlockRareData* rareData = blockRareData();
    return rareData ? rareData->m_pageLogicalOffset : 0_lu;
}

void RenderBlock::setPaginationStrut(LayoutUnit strut)
{
    RenderBlockRareData* rareData = blockRareData();
    if (!rareData) {
        if (!strut)
            return;
        rareData = &ensureBlockRareData();
    }
    rareData->m_paginationStrut = strut;
}

void RenderBlock::setPageLogicalOffset(LayoutUnit logicalOffset)
{
    RenderBlockRareData* rareData = blockRareData();
    if (!rareData) {
        if (!logicalOffset)
            return;
        rareData = &ensureBlockRareData();
    }
    rareData->m_pageLogicalOffset = logicalOffset;
}

void RenderBlock::boundingRects(Vector<LayoutRect>& rects, const LayoutPoint& accumulatedOffset) const
{
    rects.append({ accumulatedOffset, borderBoxSize() });
}

void RenderBlock::absoluteQuads(Vector<FloatQuad>& quads, bool* wasFixed) const
{
    // FIXME: This is wrong for block-flows that are horizontal.
    // https://bugs.webkit.org/show_bug.cgi?id=46781
    FloatRect logicalRect { { }, borderBoxSize() };
    CheckedPtr fragmentedFlow = enclosingFragmentedFlow();
    if (!fragmentedFlow || !fragmentedFlow->absoluteQuadsForBox(quads, wasFixed, *this))
        quads.append(localToAbsoluteQuad(logicalRect, MapCoordinatesMode::UseTransforms, wasFixed));
}

LayoutRect RenderBlock::rectWithOutlineForRepaint(const RenderLayerModelObject* repaintContainer, LayoutUnit outlineWidth) const
{
    return RenderBox::rectWithOutlineForRepaint(repaintContainer, outlineWidth);
}

const Style::ComputedStyle& RenderBlock::outlineStyleForRepaint() const
{
    return RenderElement::outlineStyleForRepaint();
}

void RenderBlock::setTrimmedMarginForChild(RenderBox& child, Style::MarginTrimSide side)
{
    switch (side) {
    case Style::MarginTrimSide::BlockStart:
        setMarginBeforeForChild(child, 0_lu);
        break;
    case Style::MarginTrimSide::BlockEnd:
        setMarginAfterForChild(child, 0_lu);
        break;
    case Style::MarginTrimSide::InlineStart:
        setMarginStartForChild(child, 0_lu);
        break;
    case Style::MarginTrimSide::InlineEnd:
        setMarginEndForChild(child, 0_lu);
        break;
    default:
        ASSERT_NOT_IMPLEMENTED_YET();
    }

    child.markMarginAsTrimmed(side);
}

LayoutUnit RenderBlock::collapsedMarginBeforeForChild(const RenderBox& child) const
{
    // If the child has the same directionality as we do, then we can just return its
    // collapsed margin.
    if (!child.isWritingModeRoot())
        return child.collapsedMarginBefore();
    
    // The child has a different directionality.  If the child is parallel, then it's just
    // flipped relative to us.  We can use the collapsed margin for the opposite edge.
    if (child.isHorizontalWritingMode() == isHorizontalWritingMode())
        return child.collapsedMarginAfter();
    
    // The child is perpendicular to us, which means its margins don't collapse but are on the
    // "logical left/right" sides of the child box.  We can just return the raw margin in this case.  
    return marginBeforeForChild(child);
}

LayoutUnit RenderBlock::collapsedMarginAfterForChild(const RenderBox& child) const
{
    // If the child has the same directionality as we do, then we can just return its
    // collapsed margin.
    if (!child.isWritingModeRoot())
        return child.collapsedMarginAfter();
    
    // The child has a different directionality.  If the child is parallel, then it's just
    // flipped relative to us.  We can use the collapsed margin for the opposite edge.
    if (child.isHorizontalWritingMode() == isHorizontalWritingMode())
        return child.collapsedMarginBefore();
    
    // The child is perpendicular to us, which means its margins don't collapse but are on the
    // "logical left/right" side of the child box.  We can just return the raw margin in this case.  
    return marginAfterForChild(child);
}

bool RenderBlock::hasMarginBeforeQuirk(const RenderBox& child) const
{
    // If the child has the same directionality as we do, then we can just return its
    // margin quirk.
    if (!child.isWritingModeRoot()) {
        auto* childBlock = dynamicDowncast<RenderBlock>(child);
        return childBlock ? childBlock->hasMarginBeforeQuirk() : child.style().marginBefore().hasQuirk();
    }

    // The child has a different directionality. If the child is parallel, then it's just
    // flipped relative to us. We can use the opposite edge.
    if (child.isHorizontalWritingMode() == isHorizontalWritingMode()) {
        auto* childBlock = dynamicDowncast<RenderBlock>(child);
        return childBlock ? childBlock->hasMarginAfterQuirk() : child.style().marginAfter().hasQuirk();
    }

    // The child is perpendicular to us and box sides are never quirky in html.css, and we don't really care about
    // whether or not authors specified quirky ems, since they're an implementation detail.
    return false;
}

bool RenderBlock::hasMarginAfterQuirk(const RenderBox& child) const
{
    // If the child has the same directionality as we do, then we can just return its
    // margin quirk.
    if (!child.isWritingModeRoot()) {
        auto* childBlock = dynamicDowncast<RenderBlock>(child);
        return childBlock ? childBlock->hasMarginAfterQuirk() : child.style().marginAfter().hasQuirk();
    }

    // The child has a different directionality. If the child is parallel, then it's just
    // flipped relative to us. We can use the opposite edge.
    if (child.isHorizontalWritingMode() == isHorizontalWritingMode()) {
        auto* childBlock = dynamicDowncast<RenderBlock>(child);
        return childBlock ? childBlock->hasMarginBeforeQuirk() : child.style().marginBefore().hasQuirk();
    }

    // The child is perpendicular to us and box sides are never quirky in html.css, and we don't really care about
    // whether or not authors specified quirky ems, since they're an implementation detail.
    return false;
}

ASCIILiteral RenderBlock::renderName() const
{
    if (isBody())
        return "RenderBody"_s; // FIXME: Temporary hack until we know that the regression tests pass.
    if (isFieldset())
        return "RenderFieldSet"_s; // FIXME: Remove eventually, but done to keep tests from breaking.
    if (isFloating())
        return "RenderBlock (floating)"_s;
    if (isOutOfFlowPositioned())
        return "RenderBlock (positioned)"_s;
    if (isAnonymousBlock())
        return "RenderBlock (anonymous)"_s;
    // FIXME: Temporary hack while the new generated content system is being implemented.
    if (isPseudoElement())
        return "RenderBlock (generated)"_s;
    if (isAnonymous())
        return "RenderBlock (generated)"_s;
    if (isRelativelyPositioned())
        return "RenderBlock (relative positioned)"_s;
    if (isStickilyPositioned())
        return "RenderBlock (sticky positioned)"_s;
    return "RenderBlock"_s;
}

String RenderBlock::debugDescription() const
{
    if (isViewTransitionPseudo()) {
        StringBuilder builder;

        builder.append(renderName(), " 0x"_s, hex(reinterpret_cast<uintptr_t>(this), Lowercase));

        builder.append(" ::view-transition"_s);
        if (style().pseudoElementType() != PseudoElementType::ViewTransition) {
            builder.append("-"_s, style().pseudoElementType() == PseudoElementType::ViewTransitionGroup ? "group("_s : "image-pair("_s);
            builder.append(style().pseudoElementNameArgument(), ')');
        }
        return builder.toString();
    }

    return RenderObject::debugDescription();
}

TextRun RenderBlock::constructTextRun(StringView stringView, const Style::ComputedStyle& style, ExpansionBehavior expansion, TextRunFlags flags)
{
    auto textDirection = TextDirection::LTR;
    bool directionalOverride = style.rtlOrdering() == Order::Visual;
    if (flags != DefaultTextRunFlags) {
        if (flags & RespectDirection)
            textDirection = style.writingMode().bidiDirection();
        if (flags & RespectDirectionOverride)
            directionalOverride |= isOverride(style.unicodeBidi());
    }

    // This works because:
    // 1. TextRun owns its text string. Its member is a String, not a StringView
    // 2. This replacement doesn't affect string indices. We're replacing a single Unicode code unit with another Unicode code unit.
    // How convenient.
    auto updatedString = RenderBlock::updateSecurityDiscCharacters(style, stringView.toStringWithoutCopying());
    return TextRun(WTF::move(updatedString), 0, 0, expansion, textDirection, directionalOverride);
}

TextRun RenderBlock::constructTextRun(const String& string, const Style::ComputedStyle& style, ExpansionBehavior expansion, TextRunFlags flags)
{
    return constructTextRun(StringView(string), style, expansion, flags);
}

TextRun RenderBlock::constructTextRun(const AtomString& atomString, const Style::ComputedStyle& style, ExpansionBehavior expansion, TextRunFlags flags)
{
    return constructTextRun(StringView(atomString), style, expansion, flags);
}

TextRun RenderBlock::constructTextRun(const RenderText& text, const Style::ComputedStyle& style, ExpansionBehavior expansion)
{
    return constructTextRun(text.stringView(), style, expansion);
}

TextRun RenderBlock::constructTextRun(const RenderText& text, unsigned offset, unsigned length, const Style::ComputedStyle& style, ExpansionBehavior expansion)
{
    unsigned stop = offset + length;
    ASSERT(stop <= text.text().length());
    return constructTextRun(text.stringView(offset, stop), style, expansion);
}

TextRun RenderBlock::constructTextRun(std::span<const Latin1Character> characters, const Style::ComputedStyle& style, ExpansionBehavior expansion)
{
    return constructTextRun(StringView { characters }, style, expansion);
}

TextRun RenderBlock::constructTextRun(std::span<const char16_t> characters, const Style::ComputedStyle& style, ExpansionBehavior expansion)
{
    return constructTextRun(StringView { characters }, style, expansion);
}

RenderBox* RenderBlock::findFieldsetLegend(FieldsetFindLegendOption option) const
{
    if (isSkippedContentRoot(*this))
        return { };

    for (auto& legend : childrenOfType<RenderBox>(*this)) {
        if (option == FieldsetIgnoreFloatingOrOutOfFlow && legend.isFloatingOrOutOfFlowPositioned())
            continue;
        if (legend.isLegend())
            return const_cast<RenderBox*>(&legend);
    }
    return { };
}

LayoutUnit RenderBlock::intrinsicBorderForFieldset() const
{
    auto* rareData = blockRareData();
    return rareData ? rareData->m_intrinsicBorderForFieldset : 0_lu;
}

void RenderBlock::setIntrinsicBorderForFieldset(LayoutUnit padding)
{
    auto* rareData = blockRareData();
    if (!rareData) {
        if (!padding)
            return;
        rareData = &ensureBlockRareData();
    }
    rareData->m_intrinsicBorderForFieldset = padding;
}

LayoutUnit RenderBlock::intrinsicMarginBeforeForFieldset() const
{
    auto* rareData = blockRareData();
    return rareData ? rareData->m_intrinsicMarginBeforeForFieldset : 0_lu;
}

void RenderBlock::setIntrinsicMarginBeforeForFieldset(LayoutUnit margin)
{
    auto* rareData = blockRareData();
    if (!rareData) {
        if (!margin)
            return;
        rareData = &ensureBlockRareData();
    }
    rareData->m_intrinsicMarginBeforeForFieldset = margin;
}

RectEdges<LayoutUnit> RenderBlock::borderWidths() const
{
    if (!intrinsicBorderForFieldset())
        return RenderBox::borderWidths();

    return {
        borderTop(),
        borderRight(),
        borderBottom(),
        borderLeft()
    };
}

LayoutUnit RenderBlock::borderTop() const
{
    if (!writingMode().isBlockTopToBottom() || !intrinsicBorderForFieldset())
        return RenderBox::borderTop();
    return RenderBox::borderTop() + intrinsicBorderForFieldset();
}

LayoutUnit RenderBlock::borderLeft() const
{
    if (!writingMode().isBlockLeftToRight() || !intrinsicBorderForFieldset())
        return RenderBox::borderLeft();
    return RenderBox::borderLeft() + intrinsicBorderForFieldset();
}

LayoutUnit RenderBlock::borderBottom() const
{
    if (writingMode().blockDirection() != FlowDirection::BottomToTop || !intrinsicBorderForFieldset())
        return RenderBox::borderBottom();
    return RenderBox::borderBottom() + intrinsicBorderForFieldset();
}

LayoutUnit RenderBlock::borderRight() const
{
    if (writingMode().blockDirection() != FlowDirection::RightToLeft || !intrinsicBorderForFieldset())
        return RenderBox::borderRight();
    return RenderBox::borderRight() + intrinsicBorderForFieldset();
}

LayoutUnit RenderBlock::borderBefore() const
{
    return RenderBox::borderBefore() + intrinsicBorderForFieldset();
}

LayoutUnit RenderBlock::marginBefore(const WritingMode writingMode) const
{
    return RenderBox::marginBefore(writingMode) + intrinsicMarginBeforeForFieldset();
}

LayoutUnit RenderBlock::adjustBorderBoxLogicalHeightForBoxSizing(LayoutUnit height) const
{
    // FIXME: We're doing this to match other browsers even though it's questionable.
    // Shouldn't height:100px mean the fieldset content gets 100px of height even if the
    // resulting fieldset becomes much taller because of the legend?
    LayoutUnit bordersPlusPadding = borderAndPaddingLogicalHeight();
    if (style().boxSizing() == BoxSizing::ContentBox)
        return height + bordersPlusPadding - intrinsicBorderForFieldset();
    return std::max(height, bordersPlusPadding);
}

LayoutUnit RenderBlock::adjustContentBoxLogicalHeightForBoxSizing(std::optional<LayoutUnit> height) const
{
    // FIXME: We're doing this to match other browsers even though it's questionable.
    // Shouldn't height:100px mean the fieldset content gets 100px of height even if the
    // resulting fieldset becomes much taller because of the legend?
    if (!height)
        return 0;
    LayoutUnit result = height.value();
    if (style().boxSizing() == BoxSizing::BorderBox)
        result -= borderAndPaddingLogicalHeight();
    else
        result -= intrinsicBorderForFieldset();
    return std::max(0_lu, result);
}

LayoutUnit RenderBlock::adjustIntrinsicLogicalHeightForBoxSizing(LayoutUnit height) const
{
    if (style().boxSizing() == BoxSizing::BorderBox)
        return height + borderAndPaddingLogicalHeight();
    return height + intrinsicBorderForFieldset();
}

bool RenderBlock::hitTestExcludedChildrenInBorder(const HitTestRequest& request, HitTestResult& result, const HitTestLocation& locationInContainer, const LayoutPoint& accumulatedOffset, HitTestAction hitTestAction)
{
    if (!isFieldset())
        return false;

    auto* legend = findFieldsetLegend();
    if (!legend || !legend->isExcludedFromNormalLayout() || legend->hasSelfPaintingLayer())
        return false;

    HitTestAction childHitTest = hitTestAction;
    if (hitTestAction == HitTestAction::ChildBlockBackgrounds)
        childHitTest = HitTestAction::ChildBlockBackground;
    LayoutPoint childPoint = flipForWritingModeForChild(*legend, accumulatedOffset);
    return legend->nodeAtPoint(request, result, locationInContainer, childPoint, childHitTest);
}

String RenderBlock::updateSecurityDiscCharacters(const Style::ComputedStyle& style, String&& string)
{
    UNUSED_PARAM(style);
    return WTF::move(string);
}

} // namespace WebCore
