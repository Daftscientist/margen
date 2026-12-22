// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "ElementRendererFactory.h"

#include "ContainerNodeInlines.h"
#include "Decimal.h"
#include "ElementInlines.h"
#include "HTMLInputElement.h"
#include "HTMLParserIdioms.h"
#include "HTMLTextAreaElement.h"
#include "InputType.h"
#include "NodeRendererInlines.h"
#include "RenderBox.h"
#include "RenderBoxInlines.h"
#include "RenderButton.h"
#include "RenderElement.h"
#include "RenderFileUploadControl.h"
#include "RenderFlexibleBox.h"
#include "RenderImage.h"
#include "RenderObjectInlines.h"
#include "RenderSearchField.h"
#include "RenderSlider.h"
#include "RenderTextControl.h"
#include "RenderTextControlMultiLine.h"
#include "RenderTextControlSingleLine.h"
#include "FormControlTheme.h"
#include "RenderTreeTheme.h"
#include "RenderTreePosition.h"
#include "SliderThumbElement.h"
#include "StepRange.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "TextControlInnerElements.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

// G3 H1 (C4a): the renderer creation of the input elements, text areas and the shadow parts of the text controls and sliders,
// moved unchanged from HTMLInputElement, InputType and its subclasses, HTMLTextAreaElement, TextControlInnerElements and
// SliderThumbElement. The dispatch is the element's rendererKind() (ElementRendererFactory.cpp); the input type's own choice
// is the switch below, which replaces the virtual InputType::createInputRenderer (each case names the class whose override
// it replaces).

// MARK: SliderContainerElement's renderer

static Decimal sliderPositionOfInput(HTMLInputElement& element)
{
    const StepRange stepRange(element.createStepRange(AnyStepHandling::Reject));
    const Decimal oldValue = parseToDecimalForNumberType(element.value().get(), stepRange.defaultValue());
    return stepRange.proportionFromValue(stepRange.clampValue(oldValue));
}

static bool NODELETE hasVerticalAppearance(HTMLInputElement& input)
{
    ASSERT(input.renderer());
    return !input.renderer()->isHorizontalWritingMode() || input.renderer()->style().usedAppearance() == StyleAppearance::SliderVertical;
}

// FIXME: Find a way to cascade appearance and adjust heights, and get rid of this class.
// http://webkit.org/b/62535
class RenderSliderContainer final : public RenderFlexibleBox {
    WTF_MAKE_TZONE_ALLOCATED(RenderSliderContainer);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(RenderSliderContainer);
public:
    RenderSliderContainer(SliderContainerElement& element, Style::ComputedStyle&& style)
        : RenderFlexibleBox(Type::SliderContainer, element, WTF::move(style))
    {
    }

public:
    RenderBox::LogicalExtentComputedValues computeLogicalHeight(LayoutUnit logicalHeight, LayoutUnit logicalTop) const override;

private:
    void layout() override;
    bool NODELETE isFlexibleBoxImpl() const override { return true; }
};

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderSliderContainer);

RenderBox::LogicalExtentComputedValues RenderSliderContainer::computeLogicalHeight(LayoutUnit logicalHeight, LayoutUnit logicalTop) const
{
    ASSERT(element()->shadowHost());
    Ref input = downcast<HTMLInputElement>(*element()->shadowHost());
    bool isVertical = hasVerticalAppearance(input);

    if (input->renderer()->isRenderSlider() && !isVertical && input->hasDataList()) {
        int offsetFromCenter = RenderTreeTheme::singleton().formControlTheme().sliderTickOffsetFromTrackCenter();
        LayoutUnit trackHeight;
        if (offsetFromCenter < 0)
            trackHeight = -2 * offsetFromCenter;
        else {
            int tickLength = RenderTreeTheme::singleton().formControlTheme().sliderTickSize().height();
            trackHeight = 2 * (offsetFromCenter + tickLength);
        }
        float zoomFactor = style().usedZoom();
        if (zoomFactor != 1.0)
            trackHeight *= zoomFactor;

        return RenderBox::computeLogicalHeight(trackHeight, logicalTop);
    }
    if (isVertical && writingMode().isHorizontal())
        logicalHeight = RenderSlider::defaultTrackLength;
    return RenderBox::computeLogicalHeight(logicalHeight, logicalTop);
}

void RenderSliderContainer::layout()
{
    ASSERT(element()->shadowHost());
    Ref input = downcast<HTMLInputElement>(*element()->shadowHost());
    bool isVertical = hasVerticalAppearance(input);
    CheckedRef mutableStyle = this->mutableStyle();
    mutableStyle->setFlexDirection(isVertical && writingMode().isHorizontal() ? FlexDirection::Column : FlexDirection::Row);
    auto oldTextDirection = writingMode().computedTextDirection();
    if (isVertical) {
        // FIXME: Work around rounding issues in RTL vertical sliders. We want them to
        // render identically to LTR vertical sliders. We can remove this work around when
        // subpixel rendering is enabled on all ports.
        mutableStyle->setDirection(TextDirection::LTR);
    }

    CheckedPtr thumb = input->sliderThumbElement() ? input->sliderThumbElement()->renderBox() : nullptr;
    CheckedPtr track = input->sliderTrackElement() ? input->sliderTrackElement()->renderBox() : nullptr;
    // Force a layout to reset the position of the thumb so the code below doesn't move the thumb to the wrong place.
    // FIXME: Make a custom Render class for the track and move the thumb positioning code there.
    if (track)
        track->setChildNeedsLayout(MarkingBehavior::MarkOnlyThis);

    RenderFlexibleBox::layout();

    mutableStyle->setDirection(oldTextDirection);
    // These should always exist, unless someone mutates the shadow DOM (e.g., in the inspector).
    if (!thumb || !track)
        return;

    double percentageOffset = sliderPositionOfInput(input).toDouble();
    LayoutUnit availableExtent = isVertical ? track->contentBoxHeight() : track->contentBoxWidth();
    availableExtent -= isVertical ? thumb->borderBoxHeight() : thumb->borderBoxWidth();
    LayoutUnit offset { percentageOffset * availableExtent };
    LayoutPoint thumbLocation = thumb->location();
    if (isVertical) {
        // appearance: slider-vertical in horizontal writing mode.
        if (writingMode().isHorizontal())
            thumbLocation.setY(thumbLocation.y() + track->contentBoxHeight() - thumb->borderBoxHeight() - offset);
        else {
            if (writingMode().isInlineTopToBottom())
                thumbLocation.setY(thumbLocation.y() + offset);
            else
                thumbLocation.setY(thumbLocation.y() - offset);
        }
    } else {
        if (writingMode().isInlineLeftToRight())
            thumbLocation.setX(thumbLocation.x() + offset);
        else
            thumbLocation.setX(thumbLocation.x() - offset);
    }
    thumb->setLocation(thumbLocation);
    track->repaint();
    thumb->repaint();
}

RenderPtr<RenderElement> createRendererForSliderContainerElement(SliderContainerElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    return createRenderer<RenderSliderContainer>(element, WTF::move(style));
}

// MARK: HTMLInputElement

RenderPtr<RenderElement> createRendererForHTMLInputElement(HTMLInputElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    RefPtr inputType = element.inputType();
    switch (inputType->type()) {
    case InputType::Type::Button: // BaseButtonInputType::createInputRenderer
    case InputType::Type::Reset:
    case InputType::Type::Submit:
        // FIXME: https://github.com/llvm/llvm-project/pull/142471 Moving style is not unsafe.
        SUPPRESS_UNCOUNTED_ARG return createRenderer<RenderButton>(element, WTF::move(style));
    case InputType::Type::File: // FileInputType::createInputRenderer
        SUPPRESS_UNCOUNTED_ARG return createRenderer<RenderFileUploadControl>(element, WTF::move(style));
    case InputType::Type::Hidden: // HiddenInputType::createInputRenderer
        ASSERT_NOT_REACHED();
        return nullptr;
    case InputType::Type::Image: // ImageInputType::createInputRenderer
        SUPPRESS_UNCOUNTED_ARG return createRenderer<RenderImage>(RenderObject::Type::Image, element, WTF::move(style));
    case InputType::Type::Range: // RangeInputType::createInputRenderer
        SUPPRESS_UNCOUNTED_ARG return createRenderer<RenderSlider>(element, WTF::move(style));
    case InputType::Type::Search: // SearchInputType::createInputRenderer
        SUPPRESS_UNCOUNTED_ARG return createRenderer<RenderSearchField>(element, WTF::move(style));
    case InputType::Type::Email: // TextFieldInputType::createInputRenderer (through BaseTextInputType and NumberInputType)
    case InputType::Type::Number:
    case InputType::Type::Password:
    case InputType::Type::Telephone:
    case InputType::Type::Text:
    case InputType::Type::URL:
        SUPPRESS_UNCOUNTED_ARG return createRenderer<RenderTextControlSingleLine>(RenderObject::Type::TextControlSingleLine, element, WTF::move(style));
    case InputType::Type::Checkbox: // InputType::createInputRenderer
    case InputType::Type::Color:
    case InputType::Type::Date:
    case InputType::Type::DateTimeLocal:
    case InputType::Type::Month:
    case InputType::Type::Radio:
    case InputType::Type::Time:
    case InputType::Type::Week:
        SUPPRESS_UNCOUNTED_ARG return RenderPtr<RenderElement>(RenderElement::createFor(element, WTF::move(style)));
    }
    RELEASE_ASSERT_NOT_REACHED();
}

// MARK: HTMLTextAreaElement and the shadow parts of the text controls

RenderPtr<RenderElement> createRendererForHTMLTextAreaElement(HTMLTextAreaElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    return createRenderer<RenderTextControlMultiLine>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForTextControlInnerContainer(Element& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    return createRenderer<RenderTextControlInnerContainer>(element, WTF::move(style));
}

RenderPtr<RenderElement> createRendererForTextControlInnerTextElement(TextControlInnerTextElement& element, Style::ComputedStyle&& style, const RenderTreePosition&)
{
    return createRenderer<RenderTextControlInnerBlock>(element, WTF::move(style));
}

} // namespace WebCore
