/*
 * Copyright (C) 2006-2024 Apple Inc. All rights reserved.
 * Copyright (C) 2014 Google Inc. All rights reserved.
 *               2009 Torch Mobile Inc. All rights reserved. (http://www.torchmobile.com/)
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer. 
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution. 
 * 3.  Neither the name of Apple Inc. ("Apple") nor the names of
 *     its contributors may be used to endorse or promote products derived
 *     from this software without specific prior written permission. 
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE AND ITS CONTRIBUTORS "AS IS" AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

// RenderListBox's paint half (G5 C1): the rows (text in the foreground phase, backgrounds in the child
// background phases), the scrollbar (in the foreground or the background phase, depending on whether it
// overlays the content) and the children. These are RenderListBox member definitions moved here unchanged
// from rendering/RenderListBox.cpp, which forwards paintObject to them through IntegratedNativeControlPaint
// (paint/g5/c/NativeControlPaintFamily.cpp), where it is RenderListBox::paintObjectImplementation. The other
// members are called only from there and keep their names.

#include "config.h"
#include "RenderListBox.h"

#include "AXNotificationSink.h"
#include <wtf/Borrow.h>
#include "CSSFontSelector.h"
#include "DocumentInlines.h"
#include "DocumentInteraction.h"
#include "FontCascadeInlines.h"
#include "GraphicsContext.h"
#include "HTMLNames.h"
#include "HTMLOptionElement.h"
#include "HTMLOptGroupElement.h"
#include "HTMLSelectElement.h"
#include "HitTestResult.h"
#include "LocalFrameViewBase.h"
#include "NodeRenderStyle.h"
#include "PaintInfo.h"
#include "PostResolutionCallbackScope.h"
#include "RenderBoxInlines.h"
#include "RenderBoxModelObjectInlines.h"
#include "RenderElementStyleInlines.h"
#include "RenderFlexibleBox.h"
#include "RenderLayer.h"
#include "RenderLayerScrollableArea.h"
#include "RenderLayoutState.h"
#include "RenderObjectInlines.h"
#include "RenderScrollbar.h"
#include "RenderText.h"
#include "RenderTheme.h"
#include "RenderView.h"
#include "ScrollAnimator.h"
#include "Scrollbar.h"
#include "ScrollbarTheme.h"
#include "Settings.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleResolver.h"
#include "UnicodeBidi.h"
#include <math.h>
#include <wtf/StackStats.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/MakeString.h>
#include <WebCore/NativeControlStageClients.h>
#include <WebCore/NativeControlSharedMetrics.h>

namespace WebCore {

using namespace HTMLNames;

void RenderListBox::paintItem(PaintInfo& paintInfo, const LayoutPoint& paintOffset, const PaintFunction& paintFunction)
{
    int listItemsSize = numItems();
    int firstVisibleItem = m_indexOfFirstVisibleItemInsidePaddingBeforeArea.value_or(indexOffset());
    int endIndex = firstVisibleItem + numVisibleItems(ConsiderPadding::Yes);
    for (int i = firstVisibleItem; i < listItemsSize && i < endIndex; ++i)
        paintFunction(paintInfo, paintOffset, i);
}

void RenderListBox::paintObjectImplementation(PaintInfo& paintInfo, const LayoutPoint& paintOffset)
{
    if (style().usedVisibility() != Visibility::Visible)
        return;
    
    if (paintInfo.phase == PaintPhase::Foreground) {
        paintItem(paintInfo, paintOffset, [this](PaintInfo& paintInfo, const LayoutPoint& paintOffset, int listItemIndex) {
            paintItemForeground(paintInfo, paintOffset, listItemIndex);
        });
    }

    // Paint the children.
    RenderBlockFlow::paintObject(paintInfo, paintOffset);

    switch (paintInfo.phase) {
    // Depending on whether we have overlay scrollbars they
    // get rendered in the foreground or background phases
    case PaintPhase::Foreground:
        if (protect(m_scrollbar)->isOverlayScrollbar())
            paintScrollbar(paintInfo, paintOffset, protect(*m_scrollbar));
        break;
    case PaintPhase::BlockBackground:
        if (!protect(m_scrollbar)->isOverlayScrollbar())
            paintScrollbar(paintInfo, paintOffset, protect(*m_scrollbar));
        break;
    case PaintPhase::ChildBlockBackground:
    case PaintPhase::ChildBlockBackgrounds: {
        paintItem(paintInfo, paintOffset, [this](PaintInfo& paintInfo, const LayoutPoint& paintOffset, int listItemIndex) {
            paintItemBackground(paintInfo, paintOffset, listItemIndex);
        });
        break;
    }
    default:
        break;
    }
}

void RenderListBox::paintScrollbar(PaintInfo& paintInfo, const LayoutPoint& paintOffset, Scrollbar& scrollbar)
{
    auto scrollRect = rectForScrollbar(scrollbar);
    scrollRect.moveBy(paintOffset);
    scrollbar.setFrameRect(snappedIntRect(scrollRect));
    scrollbar.paint(paintInfo.context(), snappedIntRect(paintInfo.rect));
}

static LayoutSize itemOffsetForAlignment(TextRun textRun, const Style::ComputedStyle& elementStyle, const Style::ComputedStyle* itemStyle, FontCascade itemFont, LayoutRect itemBoundingBox)
{
    Style::TextAlign actualAlignment = itemStyle->textAlign();
    // FIXME: Firefox doesn't respect Style::TextAlign::Justify. Should we?
    // FIXME: Handle Style::TextAlign::End here
    if (actualAlignment == Style::TextAlign::Start || actualAlignment == Style::TextAlign::Justify)
        actualAlignment = itemStyle->writingMode().isLogicalLeftInlineStart() ? Style::TextAlign::Left : Style::TextAlign::Right;

    bool isHorizontalWritingMode = elementStyle.writingMode().isHorizontal();

    auto itemBoundingBoxLogicalWidth = isHorizontalWritingMode ? itemBoundingBox.width() : itemBoundingBox.height();
    auto itemBoundingBoxLogicalHeight = isHorizontalWritingMode ? itemBoundingBox.height() : itemBoundingBox.width();
    auto offset = LayoutSize(0, itemFont.metricsOfPrimaryFont().intAscent());
    if (actualAlignment == Style::TextAlign::Right || actualAlignment == Style::TextAlign::WebKitRight) {
        float textWidth = itemFont.width(textRun);
        offset.setWidth(itemBoundingBoxLogicalWidth - textWidth - optionsSpacingInlineStart);
    } else if (actualAlignment == Style::TextAlign::Center || actualAlignment == Style::TextAlign::WebKitCenter) {
        float textWidth = itemFont.width(textRun);
        offset.setWidth((itemBoundingBoxLogicalWidth - textWidth) / 2);
    } else
        offset.setWidth(optionsSpacingInlineStart);

    if (elementStyle.writingMode().isLineOverLeft()) {
        offset.setWidth(offset.width() + itemFont.width(textRun));
        offset.setHeight(itemBoundingBoxLogicalHeight - offset.height());
    }

    if (!isHorizontalWritingMode)
        return LayoutSize { -offset.height(), offset.width() };

    return offset;
}

void RenderListBox::paintItemForeground(PaintInfo& paintInfo, const LayoutPoint& paintOffset, int listIndex)
{
    Ref element = selectElement();
    const auto& listItems = element->listItems();
    RefPtr listItemElement = listItems[listIndex].get();

    auto itemStyle = listItemElement->computedStyleForEditability();
    if (!itemStyle)
        return;

    if (itemStyle->usedVisibility() == Visibility::Hidden)
        return;

    String itemText;
    RefPtr optionElement = dynamicDowncast<HTMLOptionElement>(*listItemElement);
    RefPtr optGroupElement = dynamicDowncast<HTMLOptGroupElement>(*listItemElement);
    if (optionElement)
        itemText = optionElement->textIndentedToRespectGroupLabel();
    else if (optGroupElement)
        itemText = optGroupElement->groupLabelText();
    itemText = applyTextTransform(style(), itemText);

    if (itemText.isNull())
        return;

    Color textColor = itemStyle->visitedDependentColorApplyingColorFilter();
    if (optionElement && optionElement->selected()) {
        if (editing().isFocusedAndActive() && document().focusedElement() == &selectElement())
            textColor = theme().activeListBoxSelectionForegroundColor(styleColorOptions());
        // Honor the foreground color for disabled items
        else if (!listItemElement->isDisabledFormControl() && !selectElement().isDisabledFormControl())
            textColor = theme().inactiveListBoxSelectionForegroundColor(styleColorOptions());
    }

    GraphicsContextStateSaver stateSaver(paintInfo.context());

    paintInfo.context().setFillColor(textColor);

    TextRun textRun(itemText, 0, 0, ExpansionBehavior::allowRightOnly(), itemStyle->writingMode().bidiDirection(), isOverride(itemStyle->unicodeBidi()), true);
    FontCascade itemFont = style().fontCascade();
    LayoutRect r = itemBoundingBoxRect(paintOffset, listIndex);
    r.move(itemOffsetForAlignment(textRun, style(), itemStyle, itemFont, r));

    bool isHorizontalWritingMode = writingMode().isHorizontal();
    if (!isHorizontalWritingMode) {
        auto rotationOrigin = roundedIntPoint(r.maxXMinYCorner());
        paintInfo.context().translate(rotationOrigin);
        if (writingMode().isLineOverLeft())
            paintInfo.context().rotate(-piOverTwoFloat);
        else
            paintInfo.context().rotate(piOverTwoFloat);
        paintInfo.context().translate(-rotationOrigin);
    }

    if (optGroupElement) {
        auto description = itemFont.fontDescription();
        description.setWeight(description.bolderWeight());
        itemFont = FontCascade(WTF::move(description), itemFont);
        itemFont.update(protect(document())->fontSelector());
    }

    // Draw the item text
    paintInfo.context().drawBidiText(itemFont, textRun, roundedIntPoint(isHorizontalWritingMode ? r.location() : r.maxXMinYCorner()));
}

void RenderListBox::paintItemBackground(PaintInfo& paintInfo, const LayoutPoint& paintOffset, int listIndex)
{
    Ref element = selectElement();
    const auto& listItems = element->listItems();
    RefPtr listItemElement = listItems[listIndex].get();
    auto itemStyle = listItemElement->computedStyleForEditability();
    if (!itemStyle)
        return;

    Color backColor;
    if (RefPtr option = dynamicDowncast<HTMLOptionElement>(*listItemElement); option && option->selected()) {
        if (editing().isFocusedAndActive() && document().focusedElement() == &selectElement())
            backColor = theme().activeListBoxSelectionBackgroundColor(styleColorOptions());
        else
            backColor = theme().inactiveListBoxSelectionBackgroundColor(styleColorOptions());
    } else
        backColor = itemStyle->visitedDependentBackgroundColorApplyingColorFilter();

    // Draw the background for this list box item
    if (itemStyle->usedVisibility() == Visibility::Hidden)
        return;

    LayoutRect itemRect = itemBoundingBoxRect(paintOffset, listIndex);
    itemRect.intersect(controlClipRect(paintOffset));
    paintInfo.context().fillRect(snappedIntRect(itemRect), backColor);
}

} // namespace WebCore
