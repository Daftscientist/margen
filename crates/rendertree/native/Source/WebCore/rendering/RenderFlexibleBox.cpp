/*
 * Copyright (C) 2011 Google Inc. All rights reserved.
 * Copyright (C) 2025 Apple Inc. All rights reserved.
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
#include "RenderFlexibleBox.h"

#include "ContentWidthMeasurement.h"
#include "HitTestResult.h"
#include "LayoutUnit.h"
#include "RenderBlockInlines.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderChildIterator.h"
#include "RenderElementStyleInlines.h"
#include "RenderObjectEnums.h"
#include "RenderObjectInlines.h"
#include "RenderReplaced.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+InitialInlines.h"
#include "WritingMode.h"
#include <WebCore/RenderFlexibleBoxStageClients.h>
#include <WebCore/RenderFlexibleBoxStageState.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/TypeCasts.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderFlexibleBox);

static bool canSetFlexItemContentLogicalHeight(const RenderBox& flexItem)
{
    return !flexItem.isFloatingOrOutOfFlowPositioned() && !flexItem.shouldComputeLogicalHeightFromAspectRatio() && !is<RenderReplaced>(flexItem);
}

RenderFlexibleBox::RenderFlexibleBox(Type type, Element& element, Style::ComputedStyle&& style)
    : RenderBlock(type, element, WTF::move(style), TypeFlag::IsFlexibleBox)
{
    ASSERT(isRenderFlexibleBox());
    setChildrenInline(false); // All of our children must be block-level.
}

RenderFlexibleBox::RenderFlexibleBox(Type type, Document& document, Style::ComputedStyle&& style)
    : RenderBlock(type, document, WTF::move(style), TypeFlag::IsFlexibleBox)
{
    ASSERT(isRenderFlexibleBox());
    setChildrenInline(false); // All of our children must be block-level.
}

RenderFlexibleBox::~RenderFlexibleBox() = default;

ASCIILiteral RenderFlexibleBox::renderName() const
{
    return "RenderFlexibleBox"_s;
}

RenderFlexibleBoxStageBundle::RenderFlexibleBoxStageBundle(RenderStageServices& services)
    : context(services)
    , layout(services.family<RenderFlexibleBoxLayoutClient>())
    , paint(services.family<RenderFlexibleBoxPaintClient>())
{
}

// The typed clients are shared by the renderers of a services context (a few bundles at most, the last
// used one is remembered): a request resolves the renderer's services, then the bundle of those, then
// asks the handle, which yields no client once its service was detached, shut down or replaced.
// Executing a family operation without its service stops explicitly: a required layout or paint
// operation is never replaced by a silent default.
static RenderFlexibleBoxStageBundle& renderFlexibleBoxStageBundle(RenderStageServices& services)
{
    static NeverDestroyed<Vector<std::unique_ptr<RenderFlexibleBoxStageBundle>>> bundles;
    static RenderFlexibleBoxStageBundle* last = nullptr;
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
    bundles->append(makeUnique<RenderFlexibleBoxStageBundle>(services));
    last = bundles->last().get();
    return *last;
}

static RenderFlexibleBoxLayoutClient* renderFlexibleBoxLayoutClientIfAvailable(const RenderFlexibleBox& renderer)
{
    auto* services = renderStageServices(renderer);
    return services ? renderFlexibleBoxStageBundle(*services).layout.get() : nullptr;
}

static RenderFlexibleBoxLayoutClient& renderFlexibleBoxLayoutClient(const RenderFlexibleBox& renderer)
{
    auto* client = renderFlexibleBoxLayoutClientIfAvailable(renderer);
    RELEASE_ASSERT_WITH_MESSAGE(client, "RenderFlexibleBox layout capability is unavailable");
    return *client;
}

static RenderFlexibleBoxPaintClient& renderFlexibleBoxPaintClient(const RenderFlexibleBox& renderer)
{
    auto* services = renderStageServices(renderer);
    auto* client = services ? renderFlexibleBoxStageBundle(*services).paint.get() : nullptr;
    RELEASE_ASSERT_WITH_MESSAGE(client, "RenderFlexibleBox paint capability is unavailable");
    return *client;
}

// A flex container's baselines come from the flex lines its last layout formed. In a context that never had
// a layout service no line was ever formed, so "no baseline" is the truthful answer: it is what the original
// bodies answer for a container that was not laid out yet. A context whose layout service was detached while
// the tree lives may hold lines nothing can read any more: that is a lifetime violation (a layout service
// must outlive the renderers it laid out), and it stops instead of answering wrongly. A renderer that left
// its context cannot be told apart from one that never had one; that happens only while the tree itself is
// being destroyed.
static void assertNoDetachedRenderFlexibleBoxLayoutService(const RenderFlexibleBox& renderer)
{
    auto* services = renderStageServices(renderer);
    RELEASE_ASSERT_WITH_MESSAGE(!services || !services->wasDetached(RenderStageKind::Layout), "RenderFlexibleBox baselines need the layout service that was detached");
}

// Forwarding members: the original signatures stay here (vtable slots and every caller outside the two
// halves); the bodies are RenderFlexibleBox::<name>Implementation in
// layout/algorithms/g5/f/RenderFlexibleBoxLayout.cpp and paint/g5/f/RenderFlexibleBoxPaint.cpp.

void RenderFlexibleBox::layoutBlock(RelayoutChildren relayoutChildren, LayoutUnit pageLogicalHeight)
{
    renderFlexibleBoxLayoutClient(*this).layoutBlock(*this, relayoutChildren, pageLogicalHeight);
}

std::optional<LayoutUnit> RenderFlexibleBox::firstLineBaseline() const
{
    if (auto* client = renderFlexibleBoxLayoutClientIfAvailable(*this))
        return client->firstLineBaseline(*this);
    assertNoDetachedRenderFlexibleBoxLayoutService(*this);
    return { };
}

std::optional<LayoutUnit> RenderFlexibleBox::lastLineBaseline() const
{
    if (auto* client = renderFlexibleBoxLayoutClientIfAvailable(*this))
        return client->lastLineBaseline(*this);
    assertNoDetachedRenderFlexibleBoxLayoutService(*this);
    return { };
}

bool RenderFlexibleBox::willStretchItem(const RenderBox& item, LogicalBoxAxis containingAxis, StretchingMode mode) const
{
    return renderFlexibleBoxLayoutClient(*this).willStretchItem(*this, item, containingAxis, mode);
}

std::pair<LayoutUnit, LayoutUnit> RenderFlexibleBox::computeIntrinsicLogicalWidths() const
{
    ContentWidthMeasurement measurement { *this };
    return renderFlexibleBoxLayoutClient(*this).computeIntrinsicLogicalWidths(*this);
}

bool RenderFlexibleBox::isChildEligibleForMarginTrim(Style::MarginTrimSide marginTrimSide, const RenderBox& flexItem) const
{
    return renderFlexibleBoxLayoutClient(*this).isChildEligibleForMarginTrim(*this, marginTrimSide, flexItem);
}

std::optional<LayoutUnit> RenderFlexibleBox::usedFlexItemOverridingLogicalHeightForPercentageResolution(const RenderBox& flexItem)
{
    return renderFlexibleBoxLayoutClient(*this).usedFlexItemOverridingLogicalHeightForPercentageResolution(*this, flexItem);
}

bool RenderFlexibleBox::canUseFlexItemForPercentageResolution(const RenderBox& flexItem)
{
    return renderFlexibleBoxLayoutClient(*this).canUseFlexItemForPercentageResolution(*this, flexItem);
}

LayoutUnit RenderFlexibleBox::staticPositionOffsetForPositionedChild(const RenderBox& child, LogicalBoxAxis axis, LayoutUnit freeSpace) const
{
    return renderFlexibleBoxLayoutClient(*this).staticPositionOffsetForPositionedChild(*this, child, axis, freeSpace);
}

bool RenderFlexibleBox::hasSafeStaticPosition(const RenderBox& child, LogicalBoxAxis axis) const
{
    return renderFlexibleBoxLayoutClient(*this).hasSafeStaticPosition(*this, child, axis);
}

bool RenderFlexibleBox::useContentBasedMinimumBlockSize(const RenderBox& flexItem) const
{
    return renderFlexibleBoxLayoutClient(*this).useContentBasedMinimumBlockSize(*this, flexItem);
}

bool RenderFlexibleBox::hasStretchedFlexItemWithAspectRatio() const
{
    return renderFlexibleBoxLayoutClient(*this).hasStretchedFlexItemWithAspectRatio(*this);
}

bool RenderFlexibleBox::isHorizontalFlow() const
{
    return renderFlexibleBoxLayoutClient(*this).isHorizontalFlow(*this);
}

bool RenderFlexibleBox::isMultiline() const
{
    return renderFlexibleBoxLayoutClient(*this).isMultiline(*this);
}

bool RenderFlexibleBox::mainAxisIsFlexItemInlineAxis(const RenderBox& flexItem) const
{
    return renderFlexibleBoxLayoutClient(*this).mainAxisIsFlexItemInlineAxis(*this, flexItem);
}

Style::FlexBasis RenderFlexibleBox::flexBasisForFlexItem(const RenderBox& flexItem) const
{
    return renderFlexibleBoxLayoutClient(*this).flexBasisForFlexItem(*this, flexItem);
}

ItemPosition RenderFlexibleBox::alignmentForFlexItem(const RenderBox& flexItem) const
{
    return renderFlexibleBoxLayoutClient(*this).alignmentForFlexItem(*this, flexItem);
}

bool RenderFlexibleBox::hasDefiniteCrossSizeForFlexItem(const RenderBox& flexItem) const
{
    return renderFlexibleBoxLayoutClient(*this).hasDefiniteCrossSizeForFlexItem(*this, flexItem);
}

void RenderFlexibleBox::paintChildren(PaintInfo& paintInfo, const LayoutPoint& paintOffset, PaintInfo& paintInfoForFlexItem, bool usePrintRect)
{
    renderFlexibleBoxPaintClient(*this).paintChildren(*this, paintInfo, paintOffset, paintInfoForFlexItem, usePrintRect);
}

void RenderFlexibleBox::styleDidChange(Style::Difference diff, const Style::ComputedStyle* oldStyle)
{
    RenderBlock::styleDidChange(diff, oldStyle);
    if (!oldStyle || diff != Style::DifferenceResult::Layout)
        return;

    auto oldAlignItems = oldStyle->alignItems().resolve().position();
    auto newAlignItems = style().alignItems().resolve().position();
    auto alignItemsStretchChanged = (oldAlignItems == ItemPosition::Normal || oldAlignItems == ItemPosition::Stretch) != (newAlignItems == ItemPosition::Normal || newAlignItems == ItemPosition::Stretch);
    for (auto& flexItem : childrenOfType<RenderBox>(*this)) {
        // Flex items that were previously stretching need to be relayed out so we
        // can compute new available cross axis space. This is only necessary for
        // stretching since other alignment values don't change the size of the
        // box.
        if (alignItemsStretchChanged && flexItem.style().alignSelf().isAuto())
            flexItem.setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);
    }
}

bool RenderFlexibleBox::hitTestChildren(const HitTestRequest& request, HitTestResult& result, const HitTestLocation& locationInContainer, const LayoutPoint& adjustedLocation, HitTestAction hitTestAction)
{
    if (hitTestAction != HitTestAction::Foreground)
        return false;

    LayoutPoint scrolledOffset = hasNonVisibleOverflow() ? adjustedLocation - toLayoutSize(scrollPosition()) : adjustedLocation;

    auto hitTestChild = [&](RenderBox& child) {
        if (child.hasSelfPaintingLayer())
            return false;
        auto location = flipForWritingModeForChild(child, scrolledOffset);
        if (!child.hitTest(request, result, locationInContainer, location))
            return false;
        updateHitTestResult(result, flipForWritingMode(toLayoutPoint(locationInContainer.point() - adjustedLocation)));
        return true;
    };

    // Hit-testing visits children front-to-back, i.e. the reverse of paint order.
    for (size_t i = m_flexItems.size(); i--;) {
        if (CheckedPtr flexItem = m_flexItems[i].get(); flexItem && hitTestChild(*flexItem))
            return true;
    }

    // A fieldset's legend is excluded from normal layout (placed in the border), so it is not a flex item and is
    // not in m_flexItems; hit-test it separately.
    if (CheckedPtr legend = isFieldset() ? findFieldsetLegend() : nullptr; legend && legend->isExcludedFromNormalLayout())
        return hitTestChild(*legend);

    return false;
}

LayoutOptionalOutsets RenderFlexibleBox::allowedLayoutOverflow() const
{
    LayoutOptionalOutsets allowance = RenderBox::allowedLayoutOverflow();

    bool isColumnar = style().isColumnFlexDirection();
    if (isHorizontalWritingMode()) {
        allowance.top() = isColumnar ? m_justifyContentStartOverflow : m_alignContentStartOverflow;
        if (writingMode().isInlineLeftToRight())
            allowance.left() = isColumnar ? m_alignContentStartOverflow : m_justifyContentStartOverflow;
        else
            allowance.right() = isColumnar ? m_alignContentStartOverflow : m_justifyContentStartOverflow;
    } else {
        allowance.left() = isColumnar ? m_justifyContentStartOverflow : m_alignContentStartOverflow;
        if (writingMode().isInlineTopToBottom())
            allowance.top() = isColumnar ? m_alignContentStartOverflow : m_justifyContentStartOverflow;
        else
            allowance.bottom() = isColumnar ? m_alignContentStartOverflow : m_justifyContentStartOverflow;
    }

    return allowance;
}

void RenderFlexibleBox::invalidateBlockAxisSizeForFlexItem(const RenderBox& flexItem)
{
    m_blockAxisSize.remove(flexItem);
}

void RenderFlexibleBox::flexItemWillBeRemoved(const RenderBox& flexItem)
{
    m_contentLogicalHeights.remove(flexItem);
    m_blockAxisSize.remove(flexItem);
}

// https://drafts.csswg.org/css-flexbox/#min-size-auto

LayoutUnit RenderFlexibleBox::flexItemContentLogicalHeight(const RenderBox& flexItem) const
{
    if (CheckedPtr renderReplaced = dynamicDowncast<RenderReplaced>(flexItem))
        return renderReplaced->intrinsicLogicalHeight();

    if (auto logicalHeight = m_contentLogicalHeights.getOptional(flexItem))
        return *logicalHeight;

    return flexItem.contentBoxLogicalHeight();
}

void RenderFlexibleBox::setFlexItemContentLogicalHeightIfNeeded(const RenderBox& flexItem, LayoutUnit height)
{
    // Captures a flex item's content logical height mid-layout, before computeLogicalHeight
    // applies fixed/min/max or any overridingBorderBoxLogicalHeight set by the flex
    // container for stretch alignment.
    // Reading logicalHeight() at the end of the flex item's layout would give the constrained/overridden value,
    // not the content height the flex algorithm needs.
    if (!canSetFlexItemContentLogicalHeight(flexItem))
        return;
    if (flexItem.overridingBorderBoxLogicalHeight())
        return;
    m_contentLogicalHeights.set(flexItem, height);
}

void RenderFlexibleBox::cacheFlexItemContentLogicalHeightIfAllowed(const RenderBox& flexItem, LayoutUnit height)
{
    if (canSetFlexItemContentLogicalHeight(flexItem))
        m_contentLogicalHeights.set(flexItem, height);
}

}
