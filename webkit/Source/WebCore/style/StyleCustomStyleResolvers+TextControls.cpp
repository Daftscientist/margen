// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "StyleCustomStyleResolvers+TextControls.h"

#include "CSSPrimitiveValue.h"
#include "CSSToLengthConversionData.h"
#include "ContainerNodeInlines.h"
#include "DOMLayerRegistry.h"
#include "DOMRenderLayer.h"
#include "DataListButtonElement.h"
#include "DateTimeFieldElement.h"
#include "ElementInlines.h"
#include "FontCascade.h"
#include "FormControlTheme.h"
#include "HTMLInputElement.h"
#include "HTMLTextAreaElement.h"
#include "HTMLTextFormControlElement.h"
#include "MutableStyleProperties.h"
#include "ResolvedStyle.h"
#include "ShadowRoot.h"
#include "SliderThumbElement.h"
#include "StyleAppearance.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+InitialInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleGradientImage.h"
#include "StyleKeyword+Mappings.h"
#include "StyleLengthResolution.h"
#include "StyleResolver.h"
#include "StyleTheme.h"
#include "TextRun.h"
#include "TextControlInnerElements.h"

namespace WebCore {
namespace Style {

using namespace CSS::Literals;

// G3 C3 (H1): the resolveCustomStyle bodies of the text controls' shadow parts, the slider thumb, the data list button and the
// date-time fields, moved unchanged from html/shadow; and the inner text styles of HTMLInputElement and HTMLTextAreaElement
// (createInnerTextStyle, adjustInnerTextStyle). The element classes keep only their customStyleKind().

// MARK: Shared helpers

// The width of the text caret, as rendering/CaretRectComputation.cpp's caretWidth() gives it on the platforms Margen builds
// for (it is 2 on Apple platforms only). Style needs it only for the minimum width of a 'field-sizing: content' control.
static constexpr int textCaretWidth = 1;

static bool isStrongPasswordTextField(const WebCore::Element* element)
{
    auto* inputElement = dynamicDowncast<HTMLInputElement>(element);
    return inputElement && inputElement->hasAutofillStrongPasswordButton();
}

static bool searchFieldStyleHasExplicitlySpecifiedTextFieldAppearance(const ComputedStyle& style)
{
    auto appearance = style.appearance();
    return appearance == StyleAppearance::TextField && appearance == style.usedAppearance();
}

// MARK: Text control inner elements

std::optional<UnadjustedStyle> resolveTextControlInnerContainerStyle(Element& element, const ResolutionContext& resolutionContext, const ComputedStyle* shadowHostStyle)
{
    RefPtr shadowHost = element.shadowHost();
    auto elementStyle = element.resolveStyle(resolutionContext);
    CheckedRef elementStyleStyle = *elementStyle.style;
    if (isStrongPasswordTextField(shadowHost.get())) {
        elementStyleStyle->setFlexWrap(FlexWrap::Wrap);
        elementStyleStyle->setOverflowX(Overflow::Hidden);
        elementStyleStyle->setOverflowY(Overflow::Hidden);
    }

    if (shadowHostStyle)
        defaultStyleTheme().adjustTextControlInnerContainerStyle(elementStyleStyle.get(), *shadowHostStyle, shadowHost.get());

    return elementStyle;
}

std::optional<UnadjustedStyle> resolveTextControlInnerElementStyle(Element& element, const ResolutionContext&, const ComputedStyle* shadowHostStyle)
{
    auto newStyle = ComputedStyle::createPtr();
    newStyle->inheritFrom(*shadowHostStyle);
    newStyle->setFlexGrow(1);

    // Needed for correct shrinking.
    newStyle->setLogicalMinWidth(0_css_px);

    newStyle->setDisplay(DisplayType::BlockFlow);
    newStyle->setDirection(TextDirection::LTR);
    // We don't want the shadow DOM to be editable, so we set this block to read-only in case the input itself is editable.
    newStyle->setUserModify(UserModify::ReadOnly);

    if (isStrongPasswordTextField(element.shadowHost())) {
        newStyle->setFlexShrink(0);
        newStyle->setTextOverflow(TextOverflow::Clip);
        newStyle->setOverflowX(Overflow::Hidden);
        newStyle->setOverflowY(Overflow::Hidden);
        newStyle->setFlexBasis(FlexBasis::Fixed { static_cast<float>(emToPx<int>(1, *newStyle)) });
    }

    return UnadjustedStyle { WTF::move(newStyle) };
}

std::optional<UnadjustedStyle> resolveTextControlInnerTextElementStyle(Element& element, const ResolutionContext&, const ComputedStyle* shadowHostStyle)
{
    Ref shadowHost = *element.shadowHost();
    auto style = createTextControlInnerTextStyle(downcast<HTMLTextFormControlElement>(shadowHost.get()), *shadowHostStyle);

    if (shadowHostStyle)
        defaultStyleTheme().adjustTextControlInnerTextStyle(style, *shadowHostStyle, shadowHost.ptr());

    return UnadjustedStyle { makeUnique<ComputedStyle>(WTF::move(style)) };
}

std::optional<UnadjustedStyle> resolveTextControlPlaceholderElementStyle(Element& element, const ResolutionContext& resolutionContext, const ComputedStyle* shadowHostStyle)
{
    auto style = element.resolveStyle(resolutionContext);

    Ref controlElement = downcast<HTMLTextFormControlElement>(*element.containingShadowRoot()->host());
    CheckedRef styleStyle = *style.style;
    styleStyle->setDisplay(controlElement->isPlaceholderVisible() ? DisplayType::BlockFlow : DisplayType::None);

    if (RefPtr inputElement = dynamicDowncast<HTMLInputElement>(controlElement)) {
        styleStyle->setTextOverflow(inputElement->shouldTruncateText(*shadowHostStyle) ? TextOverflow::Ellipsis : TextOverflow::Clip);
        styleStyle->setPaddingTop(0_css_px);
        styleStyle->setPaddingBottom(0_css_px);
    }

    if (shadowHostStyle)
        defaultStyleTheme().adjustTextControlInnerPlaceholderStyle(styleStyle.get(), *shadowHostStyle, protect(element.shadowHost()).get());

    return style;
}

std::optional<UnadjustedStyle> resolveSearchFieldResultsButtonElementStyle(Element& element, const ResolutionContext& resolutionContext, const ComputedStyle* shadowHostStyle)
{
    auto& resultsButton = static_cast<SearchFieldResultsButtonElement&>(element);
    resultsButton.setCanAdjustStyleForAppearance(true);

    RefPtr input = downcast<HTMLInputElement>(element.shadowHost());
    if (input && input->maxResults() >= 0)
        return std::nullopt;

    if (!shadowHostStyle)
        return std::nullopt;

    if (searchFieldStyleHasExplicitlySpecifiedTextFieldAppearance(*shadowHostStyle)) {
        auto elementStyle = element.resolveStyle(resolutionContext);
        elementStyle.style->setDisplay(DisplayType::None);
        return elementStyle;
    }

    // By default, input[type=search] can use either the searchfield or textfield appearance depending
    // on the platform and writing mode. Only adjust the style when that default is used.
    auto usedAppearance = shadowHostStyle->usedAppearance();
    if (usedAppearance != StyleAppearance::SearchField && usedAppearance != StyleAppearance::TextField) {
        resultsButton.setCanAdjustStyleForAppearance(false);
        return element.resolveStyle(resolutionContext);
    }

    return std::nullopt;
}

std::optional<UnadjustedStyle> resolveSearchFieldCancelButtonElementStyle(Element& element, const ResolutionContext& resolutionContext, const ComputedStyle* shadowHostStyle)
{
    auto elementStyle = element.resolveStyle(resolutionContext);
    Ref inputElement = downcast<HTMLInputElement>(*element.shadowHost());
    elementStyle.style->setVisibility(elementStyle.style->usedVisibility() == Visibility::Hidden || inputElement->value()->isEmpty() ? Visibility::Hidden : Visibility::Visible);

    if (shadowHostStyle && searchFieldStyleHasExplicitlySpecifiedTextFieldAppearance(*shadowHostStyle))
        elementStyle.style->setDisplay(DisplayType::None);

    return elementStyle;
}

// MARK: Slider thumb and data list button

std::optional<UnadjustedStyle> resolveSliderThumbElementStyle(Element& element, const ResolutionContext& resolutionContext, const ComputedStyle* hostStyle)
{
    if (!hostStyle)
        return std::nullopt;

    auto elementStyle = element.resolveStyle(resolutionContext);
    switch (hostStyle->usedAppearance()) {
    case StyleAppearance::SliderVertical:
        protect(elementStyle.style)->setUsedAppearance(StyleAppearance::SliderThumbVertical);
        break;
    case StyleAppearance::SliderHorizontal:
        protect(elementStyle.style)->setUsedAppearance(StyleAppearance::SliderThumbHorizontal);
        break;
    default:
        break;
    }

    return elementStyle;
}

std::optional<UnadjustedStyle> resolveDataListButtonElementStyle(Element& element, const ResolutionContext& resolutionContext, const ComputedStyle* shadowHostStyle)
{
    auto& button = static_cast<DataListButtonElement&>(element);
    button.setCanAdjustStyleForAppearance(true);

    if (!shadowHostStyle)
        return std::nullopt;

    auto usedAppearance = shadowHostStyle->usedAppearance();
    if (usedAppearance == StyleAppearance::None) {
        button.setCanAdjustStyleForAppearance(false);
        return element.resolveStyle(resolutionContext);
    }

    return std::nullopt;
}

// MARK: Date-time fields

// DateTimeNumericFieldElement::adjustMinInlineSize and DateTimeSymbolicFieldElement::adjustMinInlineSize: the widest of the
// strings the field can show (the field supplies them: its localized digits, or its symbols).
static void adjustMinInlineSize(const DateTimeFieldElement& field, ComputedStyle& style)
{
    CheckedRef font = style.fontCascade();

    float inlineSize = 0;
    for (auto& sample : field.minInlineSizeSamples()) {
        // The run RenderBlock::constructTextRun(sample, style) builds with its default flags: left to right, with a directional
        // override only for 'rtl-ordering: visual'. (RenderBlock also swaps password discs, but only on Apple platforms.)
        TextRun textRun(sample, 0, 0, ExpansionBehavior::defaultBehavior(), TextDirection::LTR, style.rtlOrdering() == WebCore::Order::Visual);
        inlineSize = std::max(inlineSize, font->width(protect(textRun)));
    }

    style.setLogicalMinWidth(MinimumSize::Fixed { inlineSize / style.usedZoomForLength().value });
}

std::optional<UnadjustedStyle> resolveDateTimeFieldElementStyle(Element& element, const ResolutionContext& resolutionContext, const ComputedStyle* shadowHostStyle)
{
    auto& field = static_cast<DateTimeFieldElement&>(element);
    auto elementStyle = element.resolveStyle(resolutionContext);

    CheckedRef elementStyleStyle = *elementStyle.style;
    adjustMinInlineSize(field, elementStyleStyle.get());

    if (!field.hasValue() && shadowHostStyle) {
        auto textColor = shadowHostStyle->visitedDependentColorApplyingColorFilter();
        auto backgroundColor = shadowHostStyle->visitedDependentBackgroundColorApplyingColorFilter();
        elementStyleStyle->setColor(DOMLayerRegistry::render().formControlTheme().datePlaceholderTextColor(textColor, backgroundColor));
    }

    return elementStyle;
}

// MARK: Inner text styles of the text controls

static void adjustInnerTextStyle(const HTMLTextFormControlElement& element, const ComputedStyle& parentStyle, ComputedStyle& textBlockStyle)
{
    // The inner block, if present, always has its direction set to LTR,
    // so we need to inherit the direction and unicode-bidi style from the element.
    textBlockStyle.setDirection(parentStyle.writingMode().computedTextDirection());
    textBlockStyle.setUnicodeBidi(parentStyle.unicodeBidi());

    if (auto innerText = element.innerTextElement()) {
        if (RefPtr properties = innerText->presentationalHintStyle()) {
            if (auto value = properties->propertyAsValueID(CSSPropertyWebkitUserModify))
                textBlockStyle.setUserModify(fromCSSValueID<UserModify>(*value));
        }
    }

    if (parentStyle.fieldSizing() == FieldSizing::Content)
        textBlockStyle.setLogicalMinWidth(MinimumSize::Fixed { static_cast<float>(textCaretWidth) });

#if PLATFORM(IOS_FAMILY)
    if (textBlockStyle.textSecurity() != TextSecurity::None && textBlockStyle.writingMode().isBidiRTL()) {
        // Preserve the alignment but force the direction to LTR so that the last-typed, unmasked character
        // (which cannot have RTL directionality) will appear to the right of the masked characters. See <rdar://problem/7024375>.

        switch (textBlockStyle.textAlign()) {
        case TextAlign::Start:
        case TextAlign::Justify:
            textBlockStyle.setTextAlign(TextAlign::Right);
            break;
        case TextAlign::End:
            textBlockStyle.setTextAlign(TextAlign::Left);
            break;
        case TextAlign::Left:
        case TextAlign::Right:
        case TextAlign::Center:
        case TextAlign::WebKitLeft:
        case TextAlign::WebKitRight:
        case TextAlign::WebKitCenter:
            break;
        }

        textBlockStyle.setDirection(TextDirection::LTR);
    }
#endif
}

static Ref<GradientImage> autoFillStrongPasswordMaskImage()
{
    return GradientImage::create(
        FunctionNotation<CSSValueLinearGradient, LinearGradient> {
            .parameters = {
                .colorInterpolationMethod = GradientColorInterpolationMethod::legacyMethod(AlphaPremultiplication::Unpremultiplied),
                .gradientLine = 90_css_deg,
                .stops = {
                    { Color { WebCore::Color::black },            50_css_percentage },
                    { Color { WebCore::Color::transparentBlack }, 100_css_percentage },
                }
            }
        }
    );
}

static ComputedStyle createInputInnerTextStyle(const HTMLInputElement& input, const ComputedStyle& style)
{
    auto textBlockStyle = ComputedStyle::create();
    textBlockStyle.inheritFrom(style);
    adjustInnerTextStyle(input, style, textBlockStyle);

    textBlockStyle.setWhiteSpaceCollapse(WhiteSpaceCollapse::Preserve);
    textBlockStyle.setTextWrapMode(TextWrapMode::NoWrap);
    textBlockStyle.setOverflowWrap(OverflowWrap::Normal);
    textBlockStyle.setOverflowX(Overflow::Hidden);
    textBlockStyle.setOverflowY(Overflow::Hidden);
    textBlockStyle.setTextOverflow(input.shouldTruncateText(style) ? TextOverflow::Ellipsis : TextOverflow::Clip);

    textBlockStyle.setDisplay(DisplayType::BlockFlow);

    if (input.hasAutofillStrongPasswordButton() && input.isMutable()) {
        textBlockStyle.setDisplay(DisplayType::InlineFlowRoot);
        textBlockStyle.setLogicalMaxWidth(100_css_percentage);
        textBlockStyle.setColor(WebCore::Color::black.colorWithAlphaByte(153));
        textBlockStyle.setTextOverflow(TextOverflow::Clip);
        textBlockStyle.setMaskLayers(MaskLayer { autoFillStrongPasswordMaskImage() });
        // A stacking context is needed for the mask.
        if (textBlockStyle.usedZIndex().isAuto())
            textBlockStyle.setUsedZIndex(0);
    }

    auto shouldUseInitialLineHeight = [&] {
        // Do not allow line-height to be smaller than our default.
        if (textBlockStyle.metricsOfPrimaryFont().intLineSpacing() > style.computedLineHeight())
            return true;
        return input.isText() && !style.logicalHeight().isAuto() && !input.hasAutofillStrongPasswordButton();
    };
    if (shouldUseInitialLineHeight())
        textBlockStyle.setLineHeight(ComputedStyle::initialLineHeight());

    return textBlockStyle;
}

static ComputedStyle createTextAreaInnerTextStyle(const HTMLTextAreaElement& textArea, const ComputedStyle& style)
{
    auto textBlockStyle = ComputedStyle::create();
    textBlockStyle.inheritFrom(style);
    adjustInnerTextStyle(textArea, style, textBlockStyle);
    textBlockStyle.setDisplay(DisplayType::BlockFlow);
    return textBlockStyle;
}

ComputedStyle createTextControlInnerTextStyle(const HTMLTextFormControlElement& element, const ComputedStyle& style)
{
    if (auto* input = dynamicDowncast<HTMLInputElement>(element))
        return createInputInnerTextStyle(*input, style);
    return createTextAreaInnerTextStyle(downcast<HTMLTextAreaElement>(element), style);
}

} // namespace Style
} // namespace WebCore
