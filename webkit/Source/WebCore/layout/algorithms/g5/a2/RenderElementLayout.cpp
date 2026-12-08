/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2005 Allan Sandfeld Jensen (kde@carewolf.com)
 * Copyright (C) 2005-2026 Samuel Weinig (sam@webkit.org)
 * Copyright (C) 2005-2026 Apple Inc. All rights reserved.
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
 */


// G5 A2 (boxlayout stage): the layout-facing half of RenderElement.
//
// These are the original bodies, moved unchanged out of rendering/RenderElement.cpp: the
// layout-box accessors, child layout recursion, the line-layout style notifications and
// the anchor rectangles that read inline geometry. RenderElement reaches them only through
// RenderElementLayoutClient.

#include "config.h"
#include <WebCore/RenderElementStageClients.h>

#include "InlineIteratorLineBox.h"
#include "InlineIteratorTextBox.h"
#include "LayoutElementBox.h"
#include "LayoutIntegrationLineLayout.h"
#include "LocalFrameViewBase.h"
#include "RenderBlock.h"
#include "RenderBlockFlowInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderChildIterator.h"
#include "RenderDescendantIterator.h"
#include "RenderElementInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderObjectInlines.h"
#include "RenderText.h"
#include "RenderView.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "TextAutoSizing.h"
#include <wtf/RefCounted.h>
#include <wtf/StackStats.h>
#include <wtf/text/TextStream.h>

namespace WebCore {

static RenderElementLayoutCounters& layoutCounters()
{
    static RenderElementLayoutCounters counters;
    return counters;
}
RenderElementLayoutCounters renderElementLayoutCounters() { return layoutCounters(); }

Layout::ElementBox* RenderElement::layoutBox()
{
    return downcast<Layout::ElementBox>(RenderObject::layoutBox());
}

const Layout::ElementBox* RenderElement::layoutBox() const
{
    return downcast<Layout::ElementBox>(RenderObject::layoutBox());
}

void RenderElement::layoutChildrenImplementation()
{
    StackStats::LayoutCheckPoint layoutCheckPoint;
    ASSERT(needsLayout());
    for (CheckedPtr child = firstChild(); child; child = child->nextSibling()) {
        if (child->needsLayout())
            downcast<RenderElement>(*child).layout();
        ASSERT(!child->needsLayout());
    }
    clearNeedsLayout();
}

bool RenderElement::getLeadingCorner(FloatPoint& point, bool& insideFixed) const
{
    if (isSVGRenderer()) {
        point = localToAbsoluteQuad(strokeBoundingBox(), MapCoordinatesMode::UseTransforms).boundingBox().minXMinYCorner();
        return true;
    }

    if (!isInline() || isBlockLevelReplacedOrAtomicInline()) {
        point = localToAbsolute(FloatPoint(), MapCoordinatesMode::UseTransforms, &insideFixed);
        return true;
    }

    // find the next text/image child, to get a position
    const RenderObject* o = this;
    while (o) {
        const RenderObject* p = o;
        if (RenderObject* child = o->firstChildSlow())
            o = child;
        else if (o->nextSibling())
            o = o->nextSibling();
        else {
            RenderObject* next = 0;
            while (!next && o->parent()) {
                o = o->parent();
                next = o->nextSibling();
            }
            o = next;

            if (!o)
                break;
        }
        ASSERT(o);

        if (!o->isInline() || o->isBlockLevelReplacedOrAtomicInline()) {
            point = o->localToAbsolute(FloatPoint(), MapCoordinatesMode::UseTransforms, &insideFixed);
            return true;
        }

        if (p->node() && p->node() == element() && is<RenderText>(*o) && !InlineIterator::lineLeftmostTextBoxFor(downcast<RenderText>(*o))) {
            // do nothing - skip unrendered whitespace that is a child or next sibling of the anchor
        } else if (is<RenderText>(*o) || o->isBlockLevelReplacedOrAtomicInline()) {
            point = FloatPoint();
            if (CheckedPtr textRenderer = dynamicDowncast<RenderText>(*o)) {
                if (auto run = InlineIterator::lineLeftmostTextBoxFor(*textRenderer))
                    point.move(textRenderer->linesBoundingBox().x(), run->lineBox()->contentLogicalTop());
            } else if (auto* box = dynamicDowncast<RenderBox>(*o))
                point.moveBy(box->location());
            point = o->container()->localToAbsolute(point, MapCoordinatesMode::UseTransforms, &insideFixed);
            return true;
        }
    }

    // If the target doesn't have any children or siblings that could be used to calculate the scroll position, we must be
    // at the end of the document. Scroll to the bottom. FIXME: who said anything about scrolling?
    if (!o && document().frameView()) {
        point = FloatPoint(0, protect(document())->frameView()->contentsHeight());
        return true;
    }
    return false;
}

bool RenderElement::getTrailingCorner(FloatPoint& point, bool& insideFixed) const
{
    if (isSVGRenderer()) {
        point = localToAbsoluteQuad(strokeBoundingBox(), MapCoordinatesMode::UseTransforms).boundingBox().maxXMaxYCorner();
        return true;
    }

    if (!isInline() || isBlockLevelReplacedOrAtomicInline()) {
        point = localToAbsolute(LayoutPoint(downcast<RenderBox>(*this).borderBoxSize()), MapCoordinatesMode::UseTransforms, &insideFixed);
        return true;
    }

    // find the last text/image child, to get a position
    const RenderObject* o = this;
    while (o) {
        if (RenderObject* child = o->lastChildSlow())
            o = child;
        else if (o->previousSibling())
            o = o->previousSibling();
        else {
            RenderObject* prev = 0;
            while (!prev) {
                o = o->parent();
                if (!o)
                    return false;
                prev = o->previousSibling();
            }
            o = prev;
        }
        ASSERT(o);
        if (is<RenderText>(*o) || o->isBlockLevelReplacedOrAtomicInline()) {
            point = FloatPoint();
            if (auto* textRenderer = dynamicDowncast<RenderText>(*o)) {
                LayoutRect linesBox = textRenderer->linesBoundingBox();
                if (!linesBox.maxX() && !linesBox.maxY())
                    continue;
                point.moveBy(linesBox.maxXMaxYCorner());
            } else
                point.moveBy(downcast<RenderBox>(*o).borderBoxRectInContainer().maxXMaxYCorner());
            point = o->container()->localToAbsolute(point, MapCoordinatesMode::UseTransforms, &insideFixed);
            return true;
        }
    }
    return true;
}

LayoutRect RenderElement::absoluteAnchorRectImplementation(bool* insideFixed) const
{
    FloatPoint leading, trailing;
    bool leadingInFixed = false;
    bool trailingInFixed = false;
    getLeadingCorner(leading, leadingInFixed);
    getTrailingCorner(trailing, trailingInFixed);

    FloatPoint upperLeft = leading;
    FloatPoint lowerRight = trailing;

    // Vertical writing modes might mean the leading point is not in the top left
    if (!isInline() || isBlockLevelReplacedOrAtomicInline()) {
        upperLeft = FloatPoint(std::min(leading.x(), trailing.x()), std::min(leading.y(), trailing.y()));
        lowerRight = FloatPoint(std::max(leading.x(), trailing.x()), std::max(leading.y(), trailing.y()));
    } // Otherwise, it's not obvious what to do.

    if (insideFixed) {
        // For now, just look at the leading corner. Handling one inside fixed and one not would be tricky.
        *insideFixed = leadingInFixed;
    }

    return enclosingLayoutRect(FloatRect(upperLeft, lowerRight.expandedTo(upperLeft) - upperLeft));
}

MarginRect RenderElement::absoluteAnchorRectWithScrollMarginImplementation(bool* insideFixed) const
{
    auto anchorRect = absoluteAnchorRectImplementation(insideFixed);

    auto& scrollMarginBox = style().scrollMarginBox();
    if (Style::isZero(scrollMarginBox))
        return { anchorRect, anchorRect };

    // The scroll snap specification says that the scroll-margin should be applied in the
    // coordinate system of the scroll container and applied to the rectangular bounding
    // box of the transformed border box of the target element.
    // See https://www.w3.org/TR/css-scroll-snap-1/#scroll-margin.
    auto marginRect = anchorRect;
    marginRect.expand(Style::extentForRect(scrollMarginBox, anchorRect, style().usedZoomForLength()));
    return { marginRect, anchorRect };
}

#if ENABLE(TEXT_AUTOSIZING)
static RenderObject::BlockContentHeightType includeNonFixedHeight(const RenderObject& renderer)
{
    const Style::ComputedStyle& style = renderer.style();
    if (auto fixedHeight = style.height().tryFixed()) {
        if (CheckedPtr block = dynamicDowncast<RenderBlock>(renderer)) {
            // For fixed height styles, if the overflow size of the element spills out of the specified
            // height, assume we can apply text auto-sizing.
            if (block->effectiveOverflowY() == Overflow::Visible && fixedHeight->resolveZoom(style.usedZoomForLength()) < block->layoutOverflowRect().maxY())
                return RenderObject::OverflowHeight;
        }
        return RenderObject::FixedHeight;
    }
    return RenderObject::FlexibleHeight;
}

void RenderElement::adjustComputedFontSizesOnBlocksImplementation(float size, float visibleWidth)
{
    RefPtr document = view().frameView().document();
    if (!document)
        return;

    Vector<int> depthStack;
    int currentDepth = 0;
    int newFixedDepth = 0;

    // We don't apply autosizing to nodes with fixed height normally.
    // But we apply it to nodes which are located deep enough
    // (nesting depth is greater than some const) inside of a parent block
    // which has fixed height but its content overflows intentionally.
    for (CheckedPtr descendant = traverseNext(this, includeNonFixedHeight, currentDepth, newFixedDepth); descendant; descendant = descendant->traverseNext(this, includeNonFixedHeight, currentDepth, newFixedDepth)) {
        while (!depthStack.isEmpty() && currentDepth <= depthStack.last())
            depthStack.removeLast();
        if (newFixedDepth)
            depthStack.append(newFixedDepth);

        int stackSize = depthStack.size();
        if (CheckedPtr blockFlow = dynamicDowncast<RenderBlockFlow>(*descendant); blockFlow && !blockFlow->isRenderListItem() && (!stackSize || currentDepth - depthStack[stackSize - 1] > TextAutoSizingFixedHeightDepth))
            blockFlow->adjustComputedFontSizes(size, visibleWidth);
        newFixedDepth = 0;
    }

    // Remove style from auto-sizing table that are no longer valid.
    document->textAutoSizing().updateRenderTree();
}

void RenderElement::resetTextAutosizingImplementation()
{
    RefPtr document = view().frameView().document();
    if (!document)
        return;

    LOG(TextAutosizing, "RenderElement::resetTextAutosizingImplementation()");

    document->textAutoSizing().reset();

    Vector<int> depthStack;
    int currentDepth = 0;
    int newFixedDepth = 0;

    for (CheckedPtr descendant = traverseNext(this, includeNonFixedHeight, currentDepth, newFixedDepth); descendant; descendant = descendant->traverseNext(this, includeNonFixedHeight, currentDepth, newFixedDepth)) {
        while (!depthStack.isEmpty() && currentDepth <= depthStack.last())
            depthStack.removeLast();
        if (newFixedDepth)
            depthStack.append(newFixedDepth);

        int stackSize = depthStack.size();
        if (auto* blockFlow = dynamicDowncast<RenderBlockFlow>(*descendant); blockFlow && !blockFlow->isRenderListItem() && (!stackSize || currentDepth - depthStack[stackSize - 1] > TextAutoSizingFixedHeightDepth))
            blockFlow->resetComputedFontSize();
        newFixedDepth = 0;
    }
}
#endif // ENABLE(TEXT_AUTOSIZING)

void RenderElement::layoutBoxStyleWillChangeImplementation(const Style::ComputedStyle& newStyle, Style::Difference diff)
{
    // FIXME: It is highly unlikely that a style mutation has effect on both the formatting context the box lives in
    // and the one it establishes but calling only one would require to come up with a list of properties that only affects one or the other.
    if (auto* inlineFormattingContextRoot = dynamicDowncast<RenderBlockFlow>(*this); inlineFormattingContextRoot && inlineFormattingContextRoot->inlineLayout())
        inlineFormattingContextRoot->inlineLayout()->rootStyleWillChange(*inlineFormattingContextRoot, newStyle);
    if (auto* lineLayout = LayoutIntegration::LineLayout::containing(*this))
        lineLayout->styleWillChange(*this, newStyle, diff);
}

void RenderElement::layoutBoxStyleDidChangeImplementation()
{
    LayoutIntegration::LineLayout::updateStyle(*this);
}

class IntegratedRenderElementLayout final : public RenderElementLayoutClient, public RefCounted<IntegratedRenderElementLayout> {
public:
    void ref() const final { RefCounted::ref(); }
    void deref() const final { RefCounted::deref(); }

    void willDetachRenderer(RenderObject& renderer) final
    {
        if (auto* element = dynamicDowncast<RenderElement>(renderer); element && element->m_elementStageState)
            element->m_elementStageState->layout.reset();
    }
    void layoutChildren(RenderElement& renderer) final
    {
        ++layoutCounters().layoutChildren;
        renderer.layoutChildrenImplementation();
    }
    void layoutBoxStyleWillChange(RenderElement& renderer, const Style::ComputedStyle& newStyle, Style::Difference diff) final
    {
        ++layoutCounters().boxStyleWillChange;
        renderer.layoutBoxStyleWillChangeImplementation(newStyle, diff);
    }
    void layoutBoxStyleDidChange(RenderElement& renderer) final
    {
        ++layoutCounters().boxStyleDidChange;
        renderer.layoutBoxStyleDidChangeImplementation();
    }
    LayoutRect absoluteAnchorRect(const RenderElement& renderer, bool* insideFixed) final
    {
        ++layoutCounters().anchorRects;
        return renderer.absoluteAnchorRectImplementation(insideFixed);
    }
    MarginRect absoluteAnchorRectWithScrollMargin(const RenderElement& renderer, bool* insideFixed) final
    {
        ++layoutCounters().anchorRects;
        return renderer.absoluteAnchorRectWithScrollMarginImplementation(insideFixed);
    }
#if ENABLE(TEXT_AUTOSIZING)
    void adjustComputedFontSizesOnBlocks(RenderElement& renderer, float size, float visibleWidth) final { renderer.adjustComputedFontSizesOnBlocksImplementation(size, visibleWidth); }
    void resetTextAutosizing(RenderElement& renderer) final { renderer.resetTextAutosizingImplementation(); }
#endif
};

void installRenderElementLayoutFamily(RenderStageServices& services)
{
    RELEASE_ASSERT(services.installFamily<RenderElementLayoutClient>(adoptRef(*new IntegratedRenderElementLayout), RenderStageKind::Layout) == RenderStageStatus::Ok);
}

} // namespace WebCore
