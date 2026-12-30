/*
 * Copyright (C) 2022 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "ContainerQueryFeatures.h"

#include "BoxSides.h"
#include "CSSCustomPropertyValue.h"
#include "CSSParserContext.h"
#include "CSSParserIdioms.h"
#include "CSSParserTokenRange.h"
#include "CSSPrimitiveNumericCategory.h"
#include "CSSPropertyParserConsumer+AngleDefinitions.h"
#include "CSSPropertyParserConsumer+FrequencyDefinitions.h"
#include "CSSPropertyParserConsumer+LengthDefinitions.h"
#include "CSSPropertyParserConsumer+MetaConsumer.h"
#include "CSSPropertyParserConsumer+NumberDefinitions.h"
#include "CSSPropertyParserConsumer+PercentageDefinitions.h"
#include "CSSPropertyParserConsumer+ResolutionDefinitions.h"
#include "CSSPropertyParserConsumer+TimeDefinitions.h"
#include "CSSPropertyParserState.h"
#include "ComputedStyleDependencies.h"
#include "ContainerQueryEvaluator.h"
#include "CSSRegisteredCustomProperty.h"
#include "Color.h"
#include "ColorConversion.h"
#include "GenericMediaQueryParser.h"
#include "StyleBuilder.h"
#include "StyleColor.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleCustomProperty.h"
#include "StyleCustomPropertyRegistry.h"
#include "StyleLocalPropertyRegistry.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"
#include "StyleResolutionContexts.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore::CQ {

using namespace MQ;

namespace {

static EvaluationResult evaluateSizeFeature(const Feature& feature, const FeatureEvaluationContext& context, EvaluationResult (*evaluate)(const Feature&, const Style::ContainerQueryFacts&, const CSSToLengthConversionData&))
{
    // "If the query container does not have a principal box, or the principal box is not a layout containment box,
    // or the query container does not support container size queries on the relevant axes, then the result of
    // evaluating the size feature is unknown."
    // https://drafts.csswg.org/css-contain-3/#size-container
    //
    // The container facts say which of those holds: no container or no renderer, a renderer that is not a box
    // (contentBoxSize unset), a box that is not in the render tree yet, or a box without eligible containment are all
    // Unknown. A laid-out zero-sized box has a present content size of zero and is evaluated.
    if (!context.container || !context.container->hasRenderer || !context.container->contentBoxSize)
        return EvaluationResult::Unknown;

    // RenderLayerScrollableArea resolves the scroll corner and resizer pseudo-element styles from
    // RenderLayer::styleChanged(), which for a new renderer runs from initializeStyle() before it
    // is in the render tree. Such a box has no layout to query.
    if (!context.container->hasParent)
        return EvaluationResult::Unknown;

    if (!context.container->hasEligibleContainmentForSizeQuery)
        return EvaluationResult::Unknown;

    return evaluate(feature, *context.container, context.conversionData);
}

// A container's size keeps its fraction, unlike the whole pixels that script gets for a box.
static LayoutUnit adjustSizeForAbsoluteZoom(LayoutUnit size, float absoluteZoom)
{
    return absoluteZoom == 1 ? size : LayoutUnit { size / absoluteZoom };
}

static EvaluationResult evaluateWidth(const MQ::Feature& feature, const Style::ContainerQueryFacts& container, const CSSToLengthConversionData& conversionData)
{
    auto width = adjustSizeForAbsoluteZoom(container.contentBoxSize->width(), container.absoluteZoom);
    return evaluateLengthFeature(feature, width, conversionData);
}

static EvaluationResult evaluateHeight(const MQ::Feature& feature, const Style::ContainerQueryFacts& container, const CSSToLengthConversionData& conversionData)
{
    auto height = adjustSizeForAbsoluteZoom(container.contentBoxSize->height(), container.absoluteZoom);
    return evaluateLengthFeature(feature, height, conversionData);
}

static EvaluationResult evaluateInlineSize(const MQ::Feature& feature, const Style::ContainerQueryFacts& container, const CSSToLengthConversionData& conversionData)
{
    auto logicalWidth = adjustSizeForAbsoluteZoom(*container.contentBoxLogicalWidth, container.absoluteZoom);
    return evaluateLengthFeature(feature, logicalWidth, conversionData);
}

static EvaluationResult evaluateBlockSize(const MQ::Feature& feature, const Style::ContainerQueryFacts& container, const CSSToLengthConversionData& conversionData)
{
    auto logicalHeight = adjustSizeForAbsoluteZoom(*container.contentBoxLogicalHeight, container.absoluteZoom);
    return evaluateLengthFeature(feature, logicalHeight, conversionData);
}

static EvaluationResult evaluateAspectRatio(const MQ::Feature& feature, const Style::ContainerQueryFacts& container, const CSSToLengthConversionData& conversionData)
{
    return evaluateRatioFeature(feature, *container.contentBoxSize, conversionData);
}

static EvaluationResult evaluateOrientation(const MQ::Feature& feature, const Style::ContainerQueryFacts& container, const CSSToLengthConversionData& conversionData)
{
    bool isPortrait = container.contentBoxSize->height() >= container.contentBoxSize->width();
    return evaluateIdentifierFeature(feature, isPortrait ? CSSValuePortrait : CSSValueLandscape, conversionData);
}

// https://drafts.csswg.org/css-conditional-5/#typedef-style-range
enum class StyleRangeCategory : uint8_t { Number, Length, Percentage, Angle, Time, Frequency, Resolution };

struct StyleRangeValue {
    StyleRangeCategory category;
    double value; // In the canonical unit of the category.
    bool isUnitlessZero { false };
};

// Evaluates the (already substituted) computed value of a <style-range-value> into one of
// <number>, <length>, <percentage>, <angle>, <time>, <frequency> or <resolution>, computed
// with respect to the query container. Returns nullopt if it doesn't parse as a single value.
static std::optional<StyleRangeValue> evaluateStyleRangeValue(const Vector<CSSParserToken>& tokens, const FeatureEvaluationContext& context, const Style::ComputedStyle& style)
{
    using namespace CSSPropertyParserHelpers;

    CSSParserTokenRange range { tokens };
    range.consumeWhitespace();
    if (range.atEnd())
        return { };

    auto& conversionData = context.conversionData;
    auto parserState = CSS::PropertyParserState { .context = protect(context.document.get())->cssParserContext() };
    // In if() the values are part of a declaration for the element, where sibling-index() and sibling-count() count.
    if (conversionData.context() && conversionData.context()->hasBuilderState())
        parserState.currentProperty = CSSPropertyCustom;

    auto isFullyConsumed = [](CSSParserTokenRange consumed) {
        consumed.consumeWhitespace();
        return consumed.atEnd();
    };

    // <number> is tried first so that a unitless zero is categorized as a number (and can act as a
    // zero <length> when compared against a length).
    if (auto subrange = range; auto value = MetaConsumer<CSS::Number<>>::consume(subrange, parserState)) {
        if (isFullyConsumed(subrange)) {
            auto number = Style::evaluate<double>(Style::toStyle(*value, conversionData));
            return StyleRangeValue { StyleRangeCategory::Number, number, !number };
        }
    }
    // overrideParserMode matches MQ::consumeValue's <length> parsing so quirky/quirks-mode lengths behave
    // identically here. See the FIXME there.
    if (auto subrange = range; auto value = MetaConsumer<CSS::Length<CSS::AllUnzoomed>>::consume(subrange, parserState, { .overrideParserMode = HTMLStandardMode })) {
        if (isFullyConsumed(subrange))
            return StyleRangeValue { StyleRangeCategory::Length, Style::evaluate<double>(Style::toStyle(*value, conversionData), style.usedZoomForLength()) };
    }
    if (auto subrange = range; auto value = MetaConsumer<CSS::Percentage<>>::consume(subrange, parserState)) {
        if (isFullyConsumed(subrange))
            return StyleRangeValue { StyleRangeCategory::Percentage, Style::evaluate<double>(Style::toStyle(*value, conversionData)) };
    }
    if (auto subrange = range; auto value = MetaConsumer<CSS::Angle<>>::consume(subrange, parserState)) {
        if (isFullyConsumed(subrange))
            return StyleRangeValue { StyleRangeCategory::Angle, Style::evaluate<double>(Style::toStyle(*value, conversionData)) };
    }
    if (auto subrange = range; auto value = MetaConsumer<CSS::Time<>>::consume(subrange, parserState)) {
        if (isFullyConsumed(subrange))
            return StyleRangeValue { StyleRangeCategory::Time, Style::evaluate<double>(Style::toStyle(*value, conversionData)) };
    }
    if (auto subrange = range; auto value = MetaConsumer<CSS::Frequency<>>::consume(subrange, parserState)) {
        if (isFullyConsumed(subrange))
            return StyleRangeValue { StyleRangeCategory::Frequency, Style::evaluate<double>(Style::toStyle(*value, conversionData)) };
    }
    if (auto subrange = range; auto value = MetaConsumer<CSS::Resolution<>>::consume(subrange, parserState)) {
        if (isFullyConsumed(subrange))
            return StyleRangeValue { StyleRangeCategory::Resolution, Style::evaluate<double>(Style::toStyle(*value, conversionData)) };
    }

    return { };
}

// "If each <style-range-value> from the range have the same type" — a unitless zero is treated as a
// zero <length> when compared against a <length>.
static bool styleRangeValuesShareCategory(std::initializer_list<const std::optional<StyleRangeValue>*> operands)
{
    std::optional<StyleRangeCategory> category;
    bool hasUnitlessZero = false;
    for (auto* operand : operands) {
        if (!*operand)
            continue;
        if ((*operand)->isUnitlessZero) {
            hasUnitlessZero = true;
            continue;
        }
        if (!category)
            category = (*operand)->category;
        else if (*category != (*operand)->category)
            return false;
    }
    if (hasUnitlessZero && category && *category != StyleRangeCategory::Number && *category != StyleRangeCategory::Length)
        return false;
    return true;
}

static EvaluationResult evaluateStyleRange(const MQ::Feature&, const FeatureEvaluationContext&, const Style::ComputedStyle&);

// FeatureSchema conformance

// Container evaluation builds its conversion data with Style::conversionDataForStyle, so the
// context, when present, is a Style::LengthResolutionContext (checked by Style::lengthResolutionContext).
static const Style::LengthResolutionContext* lengthResolutionContext(const FeatureEvaluationContext& context)
{
    return Style::lengthResolutionContext(context.conversionData);
}

static const Style::ComputedStyle* containerStyle(const FeatureEvaluationContext& context)
{
    auto* resolutionContext = lengthResolutionContext(context);
    return resolutionContext ? resolutionContext->style() : nullptr;
}

static const Style::ComputedStyle* containerParentStyle(const FeatureEvaluationContext& context)
{
    auto* resolutionContext = lengthResolutionContext(context);
    return resolutionContext ? resolutionContext->parentStyle() : nullptr;
}

static const Style::ComputedStyle* containerRootStyle(const FeatureEvaluationContext& context)
{
    auto* resolutionContext = lengthResolutionContext(context);
    return resolutionContext ? resolutionContext->rootStyle() : nullptr;
}

static const Element* containerElement(const FeatureEvaluationContext& context)
{
    auto* resolutionContext = lengthResolutionContext(context);
    return resolutionContext ? resolutionContext->elementForContainerUnitResolution() : nullptr;
}

struct ComparableColor {
    ColorSpace colorSpace;
    ColorComponents<float, 4> components; // NaN for a missing component (`none`).
};

static ComparableColor comparableColor(const Color& color)
{
    return color.callOnUnderlyingType([]<typename ColorType>(const ColorType& underlyingColor) -> ComparableColor {
        if constexpr (std::same_as<typename ColorType::ComponentType, float>)
            return { ColorSpaceFor<ColorType>, asColorComponents(underlyingColor.unresolved()) };
        else
            return { ColorSpaceFor<SRGBA<float>>, asColorComponents(convertColor<SRGBA<float>>(underlyingColor).unresolved()) };
    });
}

// The hue of a gray has no meaning, so two grays are the same color whatever hue they are written with.
// https://drafts.csswg.org/css-color-4/#powerless-color-component
static void dropPowerlessHue(ComparableColor& color)
{
    constexpr float maximumLCHChroma = 0.0015f;
    constexpr float maximumOKLCHChroma = 0.000004f;
    if ((color.colorSpace == ColorSpace::LCH && color.components[1] <= maximumLCHChroma)
        || (color.colorSpace == ColorSpace::OKLCH && color.components[1] <= maximumOKLCHChroma))
        color.components[2] = std::numeric_limits<float>::quiet_NaN();
}

static bool areComponentsClose(const ColorComponents<float, 4>& a, const ColorComponents<float, 4>& b)
{
    for (size_t i = 0; i < 4; ++i) {
        if (std::isnan(a[i]) || std::isnan(b[i])) {
            if (std::isnan(a[i]) != std::isnan(b[i]))
                return false;
            continue;
        }
        if (std::abs(a[i] - b[i]) > 0.00001f)
            return false;
    }
    return true;
}

// Whether two colors are the same color, in whichever color space each of them is written.
// https://drafts.csswg.org/css-color-4/#comparing-color-values
static bool areEquivalentColors(const Color& a, const Color& b)
{
    if (!a.isValid() || !b.isValid())
        return a == b;

    auto first = comparableColor(a);
    auto second = comparableColor(b);
    if (first.colorSpace == second.colorSpace) {
        dropPowerlessHue(first);
        dropPowerlessHue(second);
        return areComponentsClose(first.components, second.components);
    }
    // A color with a missing component depends on where it is used, so it equals no color of another space.
    if (a.anyComponentIsNone() || b.anyComponentIsNone())
        return false;
    return areComponentsClose(asColorComponents(a.toColorTypeLossy<OKLab<float>>().resolved()), asColorComponents(b.toColorTypeLossy<OKLab<float>>().resolved()));
}

// Like CustomProperty::valueEquals(), except that colors are compared as colors and not by how they are written.
static bool matchesInStyleQuery(const Style::CustomProperty& a, const Style::CustomProperty& b)
{
    auto matches = [](const Style::CustomProperty::Value& first, const Style::CustomProperty::Value& second) {
        auto* firstColor = std::get_if<Style::Color>(&first);
        auto* secondColor = std::get_if<Style::Color>(&second);
        if (firstColor && secondColor && firstColor->isResolvedColor() && secondColor->isResolvedColor())
            return areEquivalentColors(firstColor->resolvedColor(), secondColor->resolvedColor());
        return first == second;
    };

    if (a.isValue() && b.isValue())
        return matches(std::get<Style::CustomProperty::Value>(a.value()), std::get<Style::CustomProperty::Value>(b.value()));
    if (a.isValueList() && b.isValueList()) {
        auto& first = std::get<Style::CustomProperty::ValueList>(a.value());
        auto& second = std::get<Style::CustomProperty::ValueList>(b.value());
        return first.separator == second.separator && std::ranges::equal(first.values, second.values, matches);
    }
    return a.valueEquals(b);
}

static EvaluationResult evaluateStyle(const MQ::Feature& feature, const FeatureEvaluationContext& context)
{
    CheckedPtr style = containerStyle(context);
    if (!style || !containerParentStyle(context))
        return EvaluationResult::False;

    if (feature.syntax == Syntax::Range)
        return evaluateStyleRange(feature, context, *style);

    RefPtr customPropertyValue = style->customPropertyValue(feature.name);
    if (!feature.rightComparison)
        return toEvaluationResult(customPropertyValue && !customPropertyValue->isGuaranteedInvalid());

    auto resolvedFeatureValue = [&] -> RefPtr<const Style::CustomProperty> {
        auto* featureValue = std::get_if<Ref<CSSCustomPropertyValue>>(&*feature.rightComparison->value);
        ASSERT(featureValue);

        // Resolve the queried custom property value for var() references, css-wide keywords and registered properties.
        auto builderContext = Style::BuilderContext {
            context.document.get(),
            containerParentStyle(context),
            containerRootStyle(context),
            containerElement(context)
        };

        // In a custom function the queried property can be a local one, with the type of the function's parameter.
        Style::LocalPropertyRegistry localRegistrations;
        auto* builderState = lengthResolutionContext(context)->styleBuilderState();
        if (builderState && builderState->callingContextBuilder()) {
            if (auto* registered = builderState->registeredPropertyForStyleQuery(feature.name))
                localRegistrations.add(CSSRegisteredCustomProperty { *registered });
            builderContext.localPropertyRegistry = &localRegistrations;
        }

        auto dummyStyle = Style::ComputedStyle::clone(*style);
        auto dummyMatchResult = Style::MatchResult::create();

        auto styleBuilder = Style::Builder { dummyStyle, WTF::move(builderContext), dummyMatchResult };
        return styleBuilder.resolveCustomPropertyForContainerQueries(*featureValue);
    }();

    if (!resolvedFeatureValue)
        return EvaluationResult::False;

    // In if() a reference without a value does not match, not even a property without a value.
    auto& featureValue = std::get<Ref<CSSCustomPropertyValue>>(*feature.rightComparison->value);
    bool isInIf = lengthResolutionContext(context)->styleBuilderState();
    if (isInIf && resolvedFeatureValue->isGuaranteedInvalid() && std::holds_alternative<Ref<CSSSubstitutionValue>>(featureValue->value()))
        return EvaluationResult::False;

    // Guaranteed-invalid values match guaranteed-invalid values.
    if (resolvedFeatureValue->isGuaranteedInvalid())
        return toEvaluationResult(!customPropertyValue || customPropertyValue->isGuaranteedInvalid());

    ASSERT(feature.rightComparison->op == ComparisonOperator::Equal);
    return toEvaluationResult(customPropertyValue && matchesInStyleQuery(*customPropertyValue, *resolvedFeatureValue));
}

// https://drafts.csswg.org/css-conditional-5/#ref-for-typedef-style-range
static EvaluationResult evaluateStyleRange(const MQ::Feature& feature, const FeatureEvaluationContext& context, const Style::ComputedStyle& style)
{
    // A builder is only needed to resolve var()/attr() substitutions and css-wide keywords against
    // the container. It is created lazily so literal-only ranges like style(10px < 10em) skip it.
    std::unique_ptr<Style::ComputedStyle> dummyStyle;
    RefPtr<Style::MatchResult> dummyMatchResult;
    std::optional<Style::Builder> styleBuilder;
    auto ensureBuilder = [&]() -> Style::Builder& {
        if (!styleBuilder) {
            auto builderContext = Style::BuilderContext {
                context.document.get(),
                containerParentStyle(context),
                containerRootStyle(context),
                containerElement(context)
            };
            dummyStyle = Style::ComputedStyle::clonePtr(style);
            dummyMatchResult = Style::MatchResult::create();
            styleBuilder.emplace(protect(*dummyStyle), WTF::move(builderContext), *dummyMatchResult);
        }
        return *styleBuilder;
    };

    auto resolveValue = [&](const CSSCustomPropertyValue& value) -> RefPtr<const Style::CustomProperty> {
        // A bare <custom-property-name> is substituted as if wrapped in var(): read it from the container.
        if (auto name = MQ::bareCustomPropertyName(value.tokens().span()); !name.isNull())
            return style.customPropertyValue(name);
        // Plain values (literals, calc()) are already final; only var()/attr()/css-wide keywords need resolution.
        if (auto* data = std::get_if<Ref<CSSVariableData>>(&value.value()))
            return Style::CustomProperty::createForVariableData(value.name(), data->copyRef());
        return ensureBuilder().resolveCustomPropertyForContainerQueries(value);
    };

    auto resolveOperand = [&](const std::optional<Value>& operandValue, const AtomString& centerName) -> std::optional<StyleRangeValue> {
        RefPtr<const Style::CustomProperty> customProperty;
        if (!centerName.isNull())
            customProperty = style.customPropertyValue(centerName);
        else {
            if (!operandValue)
                return { };
            auto* value = std::get_if<Ref<CSSCustomPropertyValue>>(&*operandValue);
            if (!value)
                return { };
            customProperty = resolveValue(value->get());
        }
        if (!customProperty || customProperty->isGuaranteedInvalid())
            return { };
        return evaluateStyleRangeValue(customProperty->tokens(), context, style);
    };

    auto center = resolveOperand(feature.subject, feature.name);
    if (!center)
        return EvaluationResult::False;

    std::optional<StyleRangeValue> leftValue;
    if (feature.leftComparison) {
        leftValue = resolveOperand(feature.leftComparison->value, nullAtom());
        if (!leftValue)
            return EvaluationResult::False;
    }

    std::optional<StyleRangeValue> rightValue;
    if (feature.rightComparison) {
        rightValue = resolveOperand(feature.rightComparison->value, nullAtom());
        if (!rightValue)
            return EvaluationResult::False;
    }

    if (!styleRangeValuesShareCategory({ &center, &leftValue, &rightValue }))
        return EvaluationResult::False;

    if (feature.leftComparison && !compare(feature.leftComparison->op, leftValue->value, center->value))
        return EvaluationResult::False;
    if (feature.rightComparison && !compare(feature.rightComparison->op, center->value, rightValue->value))
        return EvaluationResult::False;

    return EvaluationResult::True;
}

static EvaluationResult evaluateScrollState(const MQ::Feature&, const FeatureEvaluationContext&)
{
    // FIXME: Evaluate the actual scroll state. For now the feature is recognized and
    // evaluates to false (no active scroll state); real evaluation is a follow-up.
    return EvaluationResult::False;
}

static const bool containerFeatureEvaluatorsInstalled = [] {
    featureEvaluators[featureIndex(FeatureID::ContainerWidth)] = [](const Feature& feature, const FeatureEvaluationContext& context) {
        return evaluateSizeFeature(feature, context, evaluateWidth);
    };
    featureEvaluators[featureIndex(FeatureID::ContainerHeight)] = [](const Feature& feature, const FeatureEvaluationContext& context) {
        return evaluateSizeFeature(feature, context, evaluateHeight);
    };
    featureEvaluators[featureIndex(FeatureID::ContainerInlineSize)] = [](const Feature& feature, const FeatureEvaluationContext& context) {
        return evaluateSizeFeature(feature, context, evaluateInlineSize);
    };
    featureEvaluators[featureIndex(FeatureID::ContainerBlockSize)] = [](const Feature& feature, const FeatureEvaluationContext& context) {
        return evaluateSizeFeature(feature, context, evaluateBlockSize);
    };
    featureEvaluators[featureIndex(FeatureID::ContainerAspectRatio)] = [](const Feature& feature, const FeatureEvaluationContext& context) {
        return evaluateSizeFeature(feature, context, evaluateAspectRatio);
    };
    featureEvaluators[featureIndex(FeatureID::ContainerOrientation)] = [](const Feature& feature, const FeatureEvaluationContext& context) {
        return evaluateSizeFeature(feature, context, evaluateOrientation);
    };
    featureEvaluators[featureIndex(FeatureID::ContainerStyle)] = evaluateStyle;
    featureEvaluators[featureIndex(FeatureID::ContainerScrollable)] = evaluateScrollState;
    featureEvaluators[featureIndex(FeatureID::ContainerScrolled)] = evaluateScrollState;
    featureEvaluators[featureIndex(FeatureID::ContainerStuck)] = evaluateScrollState;
    featureEvaluators[featureIndex(FeatureID::ContainerSnapped)] = evaluateScrollState;
    return true;
}();

} // namespace

EvaluationResult evaluateFeatureWithStyle(const Feature& feature, const FeatureEvaluationContext& context)
{
    return MQ::evaluateFeature(feature, context);
}

} // namespace WebCore::CQ
