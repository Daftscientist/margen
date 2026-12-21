/**
 * Copyright (C) 2006-2023 Apple Inc. All rights reserved.
 *           (C) 2008 Torch Mobile Inc. All rights reserved. (http://www.torchmobile.com/) 
 * Copyright (C) 2010-2014 Google Inc. All rights reserved.
 * Copyright (C) 2010 Nokia Corporation and/or its subsidiary(-ies).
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
#include "RenderTextControlSingleLine.h"

#include "CSSFontSelector.h"
#include "CSSValueKeywords.h"
#include "ContainerNodeInlines.h"
#include "DocumentEditing.h"
#include "Font.h"
#include "FontCascadeInlines.h"
#include "HTMLNames.h"
#include "HitTestResult.h"
#include "InlineIteratorLineBox.h"
#include "LayoutScope.h"
#include "LocalFrameViewBase.h"
#include "LocalizedStrings.h"
#include "NodeRendererInlines.h"
#include "PlatformRenderTheme.h"
#include "RenderBlockFlowInlines.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderElementInlines.h"
#include "RenderLayer.h"
#include "RenderLayerScrollableArea.h"
#include "RenderObjectInlines.h"
#include "RenderScrollbar.h"
#include "RenderTheme.h"
#include "RenderView.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleResolver.h"
#include "TextControlInnerElements.h"
#include <WebCore/ControlStageState.h>
#include <WebCore/TextControlStageClients.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

using namespace HTMLNames;

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderTextControlSingleLine);
WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderTextControlInnerBlock);

RenderTextControlSingleLine::RenderTextControlSingleLine(Type type, HTMLInputElement& element, Style::ComputedStyle&& style)
    : RenderTextControl(type, element, WTF::move(style))
{
    ASSERT(isRenderTextControlSingleLine());
}

RenderTextControlSingleLine::~RenderTextControlSingleLine() = default;

inline HTMLElement* RenderTextControlSingleLine::innerSpinButtonElement() const
{
    return protect(inputElement())->innerSpinButtonElement();
}

void RenderTextControlSingleLine::layout()
{
    textControlLayoutClient(*this).layout(*this);
}

bool RenderTextControlSingleLine::nodeAtPoint(const HitTestRequest& request, HitTestResult& result, const HitTestLocation& locationInContainer, const LayoutPoint& accumulatedOffset, HitTestAction hitTestAction)
{
    if (!RenderTextControl::nodeAtPoint(request, result, locationInContainer, accumulatedOffset, hitTestAction))
        return false;

    // Say that we hit the inner text element if
    //  - we hit a node inside the inner text element,
    //  - we hit the <input> element (e.g. we're over the border or padding), or
    //  - we hit regions not in any decoration buttons.
    RefPtr container = containerElement();
    if (result.innerNode()->isDescendantOf(innerTextElement().get()) || result.innerNode() == &inputElement() || (container && container == result.innerNode())) {
        LayoutPoint pointInParent = locationInContainer.point();
        if (container && innerBlockElement()) {
            if (innerBlockElement()->renderBox())
                pointInParent -= toLayoutSize(innerBlockElement()->renderBox()->location());
            if (container->renderBox())
                pointInParent -= toLayoutSize(container->renderBox()->location());
        }
        hitInnerTextElement(result, pointInParent, accumulatedOffset);
    }
    return true;
}

void RenderTextControlSingleLine::styleDidChange(Style::Difference diff, const Style::ComputedStyle* oldStyle)
{
    RenderTextControl::styleDidChange(diff, oldStyle);

    // We may have set the width and the height in the old style in layout().
    // Reset them now to avoid getting a spurious layout hint.
    RefPtr innerBlock = innerBlockElement();
    if (auto* innerBlockRenderer = innerBlock ? innerBlock->renderer() : nullptr) {
        innerBlockRenderer->mutableStyle().setHeight(CSS::Keyword::Auto { });
        innerBlockRenderer->mutableStyle().setWidth(CSS::Keyword::Auto { });
    }
    RefPtr container = containerElement();
    if (auto* containerRenderer = container ? container->renderer() : nullptr) {
        containerRenderer->mutableStyle().setHeight(CSS::Keyword::Auto { });
        containerRenderer->mutableStyle().setWidth(CSS::Keyword::Auto { });
    }
    if (diff == Style::DifferenceResult::Layout) {
        if (CheckedPtr innerTextRenderer = this->innerTextRenderer())
            innerTextRenderer->setNeedsLayout(MarkingBehavior::MarkContainingBlockChain);
        if (RefPtr placeholder = protect(inputElement())->placeholderElement()) {
            if (placeholder->renderer())
                placeholder->renderer()->setNeedsLayout(MarkingBehavior::MarkContainingBlockChain);
        }
    }
    setHasNonVisibleOverflow(false);
}

bool RenderTextControlSingleLine::hasControlClip() const
{
    auto shouldClipInnerContent = [&] {
        // Apply control clip for text fields with decorations.
        RenderBox* innerRenderBox = nullptr;
        if (auto* containerElement = protect(inputElement())->containerElement())
            innerRenderBox = containerElement->renderBox();

        if (!innerRenderBox && protect(inputElement())->placeholderElement())
            innerRenderBox = protect(inputElement())->placeholderElement()->renderBox();

        if (!innerRenderBox && protect(inputElement())->innerTextElement())
            innerRenderBox = protect(inputElement())->innerTextElement()->renderBox();

        return !!innerRenderBox;
    };
    return shouldClipInnerContent();
}

LayoutRect RenderTextControlSingleLine::controlClipRect(const LayoutPoint& additionalOffset) const
{
    ASSERT(hasControlClip());
    auto clipRect = paddingBoxRect();
    if (auto* containerElementRenderer = containerElement() ? containerElement()->renderBox() : nullptr)
        clipRect = unionRect(clipRect, containerElementRenderer->borderBoxRectInContainer());
    clipRect.moveBy(additionalOffset);
    return clipRect;
}

bool RenderTextControlSingleLine::innerTextElementHasNonVisibleOverflow() const
{
    if (CheckedPtr innerTextRenderer = this->innerTextRenderer())
        return innerTextRenderer->hasNonVisibleOverflow();
    return false;
}

float RenderTextControlSingleLine::getAverageCharWidth()
{
    return textControlLayoutClient(*this).getAverageCharWidth(*this);
}

LayoutUnit RenderTextControlSingleLine::preferredContentLogicalWidth(float charWidth) const
{
    return textControlLayoutClient(*this).preferredContentLogicalWidth(*this, charWidth);
}

LayoutUnit RenderTextControlSingleLine::computeControlLogicalHeight(LayoutUnit lineHeight, LayoutUnit nonContentHeight) const
{
    return textControlLayoutClient(*this).computeControlLogicalHeight(*this, lineHeight, nonContentHeight);
}

void RenderTextControlSingleLine::autoscroll(const IntPoint& position)
{
    CheckedPtr innerTextRenderer = this->innerTextRenderer();
    if (!innerTextRenderer)
        return;
    if (CheckedPtr layer = innerTextRenderer->layer())
        layer->autoscroll(position);
}

int RenderTextControlSingleLine::scrollWidth() const
{
    if (CheckedPtr innerTextRenderer = this->innerTextRenderer()) {
        // Adjust scrollWidth to inculde input element horizontal paddings and decoration width.
        auto adjustment = paddingBoxWidth() - innerTextRenderer->paddingBoxWidth();
        return innerTextRenderer->scrollWidth() + adjustment;
    }
    return RenderBlockFlow::scrollWidth();
}

int RenderTextControlSingleLine::scrollHeight() const
{
    if (CheckedPtr innerTextRenderer = this->innerTextRenderer()) {
        // Adjust scrollHeight to inculde input element vertical paddings and decoration height.
        auto adjustment = paddingBoxHeight() - innerTextRenderer->paddingBoxHeight();
        return innerTextRenderer->scrollHeight() + adjustment;
    }
    return RenderBlockFlow::scrollHeight();
}

int RenderTextControlSingleLine::scrollLeft() const
{
    if (CheckedPtr innerTextRenderer = this->innerTextRenderer())
        return innerTextRenderer->scrollLeft();
    return RenderBlockFlow::scrollLeft();
}

int RenderTextControlSingleLine::scrollTop() const
{
    if (CheckedPtr innerTextRenderer = this->innerTextRenderer())
        return innerTextRenderer->scrollTop();
    return RenderBlockFlow::scrollTop();
}

void RenderTextControlSingleLine::setScrollLeft(int newLeft, const ScrollPositionChangeOptions&)
{
    if (innerTextElement())
        innerTextElement()->setScrollLeft(newLeft);
}

void RenderTextControlSingleLine::setScrollTop(int newTop, const ScrollPositionChangeOptions&)
{
    if (innerTextElement())
        innerTextElement()->setScrollTop(newTop);
}

void RenderTextControlSingleLine::setScrollPosition(const ScrollPosition& position, const ScrollPositionChangeOptions& options)
{
    if (CheckedPtr innerTextRenderer = this->innerTextRenderer())
        innerTextRenderer->setScrollPosition(position, options);
}

bool RenderTextControlSingleLine::scroll(ScrollDirection direction, ScrollGranularity granularity, unsigned stepCount, Element** stopElement, RenderBox* startBox, const IntPoint& wheelEventAbsolutePoint)
{
    CheckedPtr innerTextRenderer = this->innerTextRenderer();
    if (!innerTextRenderer)
        return false;
    CheckedPtr scrollableArea = innerTextRenderer->layer() ? innerTextRenderer->layer()->scrollableArea() : nullptr;
    if (scrollableArea && scrollableArea->scroll(direction, granularity, stepCount))
        return true;
    return RenderBlockFlow::scroll(direction, granularity, stepCount, stopElement, startBox, wheelEventAbsolutePoint);
}

bool RenderTextControlSingleLine::logicalScroll(ScrollLogicalDirection direction, ScrollGranularity granularity, unsigned stepCount, Element** stopElement)
{
    CheckedPtr innerTextRenderer = this->innerTextRenderer();
    if (!innerTextRenderer)
        return false;
    CheckedPtr layer = innerTextRenderer->layer();
    CheckedPtr scrollableArea = layer ? layer->scrollableArea() : nullptr;
    if (scrollableArea && scrollableArea->scroll(logicalToPhysical(direction, writingMode().isHorizontal(), writingMode().isBlockFlipped()), granularity, stepCount))
        return true;
    return RenderBlockFlow::logicalScroll(direction, granularity, stepCount, stopElement);
}

HTMLInputElement& RenderTextControlSingleLine::inputElement() const
{
    return downcast<HTMLInputElement>(RenderTextControl::textFormControlElement());
}

RenderTextControlInnerBlock* RenderTextControlSingleLine::innerTextRenderer() const
{
    return innerTextElement() ? downcast<RenderTextControlInnerBlock>(innerTextElement()->renderer()) : nullptr;
}

RenderTextControlInnerBlock::RenderTextControlInnerBlock(Element& element, Style::ComputedStyle&& style)
    : RenderBlockFlow(Type::TextControlInnerBlock, element, WTF::move(style))
{
    ASSERT(isRenderTextControlInnerBlock());
}

RenderTextControlInnerBlock::~RenderTextControlInnerBlock() = default;

bool RenderTextControlInnerBlock::canBeProgramaticallyScrolled() const
{
    if (auto* shadowHost = dynamicDowncast<HTMLInputElement>(element()->shadowHost()))
        return !shadowHost->hasAutofillStrongPasswordButton();
    return true;
}

}
