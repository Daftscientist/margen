/*
 * Copyright (C) 2024-2025 Apple Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "TimelineRangeValue.h"

#include "CSSCalcValue.h"
#include "CSSKeywordValue.h"
#include "CSSNumericFactory.h"
#include "CSSPrimitiveValue.h"
#include "CSSPropertyParserConsumer+Timeline.h"
#include "CSSSerializationContext.h"
#include "CSSValuePair.h"
#include "CSSValuePool.h"
#include "ComputedStyleDependencies.h"
#include "Document.h"
#include "NodeDocument.h"
#include "StyleCalculationValue.h"
#include "StyleComputedStyle.h"
#include "StyleSingleAnimationRange.h"
#include <wtf/text/MakeString.h>

namespace WebCore {

// An offset that is a calculation (calc(10% + 5px)), as a CSS calculation. The edge of a range is a computed value: its lengths are
// in pixels, so no style is asked for a font size.
static Ref<CSSCalc::Value> toCSSCalculation(const Style::SingleAnimationRangeEdgeOffset::Calc& calculation)
{
    return CSSCalc::Value::create(CSS::Category::LengthPercentage, CSS::AllUnzoomed, protect(calculation.calculation()), Style::ComputedStyle::create());
}

static RefPtr<CSSNumericValue> toCSSNumericValue(const Style::SingleAnimationRangeEdgeOffset& offset, Style::ZoomFactor zoom)
{
    if (auto calculation = offset.tryCalc()) {
        auto value = CSSNumericValue::reifyMathExpression(toCSSCalculation(*calculation)->tree());
        if (value.hasException())
            return nullptr;
        return value.releaseReturnValue();
    }
    if (auto percentage = offset.tryPercentage())
        return CSSNumericFactory::percent(percentage->value);
    return CSSNumericFactory::px(offset.tryFixed()->resolveZoom(zoom));
}

template<typename Edge> static TimelineRangeValue edgeToTimelineRangeValue(const Edge& edge, Style::ZoomFactor zoom)
{
    if (edge.name() == Style::SingleAnimationRangeName::Normal)
        return Style::convertSingleAnimationRangeNameToRangeString(edge.name());

    return TimelineRangeOffset {
        Style::convertSingleAnimationRangeNameToRangeString(edge.name()),
        toCSSNumericValue(edge.offset(), zoom),
    };
}

TimelineRangeValue toTimelineRangeValue(const Style::SingleAnimationRangeStart& edge, Style::ZoomFactor zoom)
{
    return edgeToTimelineRangeValue(edge, zoom);
}

TimelineRangeValue toTimelineRangeValue(const Style::SingleAnimationRangeEnd& edge, Style::ZoomFactor zoom)
{
    return edgeToTimelineRangeValue(edge, zoom);
}

template<typename Edge> static String edgeToText(const Edge& edge, Style::ZoomFactor zoom)
{
    auto name = Style::convertSingleAnimationRangeNameToRangeString(edge.name());
    if (edge.name() == Style::SingleAnimationRangeName::Normal)
        return name;

    String offset;
    if (auto calculation = edge.offset().tryCalc())
        offset = toCSSCalculation(*calculation)->cssText(CSS::defaultSerializationContext());
    else
        offset = toCSSNumericValue(edge.offset(), zoom)->toString();
    if (edge.name() == Style::SingleAnimationRangeName::Omitted)
        return offset;
    return makeString(name, ' ', offset);
}

String timelineRangeText(const Style::SingleAnimationRangeStart& edge, Style::ZoomFactor zoom)
{
    return edgeToText(edge, zoom);
}

String timelineRangeText(const Style::SingleAnimationRangeEnd& edge, Style::ZoomFactor zoom)
{
    return edgeToText(edge, zoom);
}

ExceptionOr<RefPtr<CSSValue>> convertToCSSValue(TimelineRangeValue&& value, Document& document, Style::SingleAnimationRangeType type)
{
    auto invalidRange = [] {
        return Exception { ExceptionCode::TypeError, "This is not an animation range: it is 'normal', or the name of a timeline range, a length or percentage, or both"_s };
    };

    auto offsetValue = [](CSSNumericValue& offset) -> RefPtr<CSSValue> {
        return offset.toCSSValue();
    };

    RefPtr<CSSValue> result;
    if (auto* text = std::get_if<String>(&value)) {
        if (text->isNull())
            return RefPtr<CSSValue> { };
        result = CSSPropertyParserHelpers::parseSingleAnimationRange(*text, document.cssParserContext(), type);
    } else if (auto* range = std::get_if<TimelineRangeOffset>(&value)) {
        if (range->rangeName.isNull() && !range->offset)
            return RefPtr<CSSValue> { };
        RefPtr<CSSValue> name;
        if (!range->rangeName.isNull()) {
            // The name stands alone here: an offset has a member of its own.
            name = CSSPropertyParserHelpers::parseSingleAnimationRange(range->rangeName, document.cssParserContext(), type);
            if (!is<CSSKeywordValue>(name))
                return invalidRange();
        }
        if (!range->offset)
            result = WTF::move(name);
        else if (RefPtr offset = offsetValue(*range->offset))
            result = name ? RefPtr<CSSValue> { CSSValuePair::createNoncoalescing(name.releaseNonNull(), offset.releaseNonNull()) } : WTF::move(offset);
    } else if (auto* keyword = std::get_if<Ref<CSSOMKeywordValue>>(&value))
        result = CSSPropertyParserHelpers::parseSingleAnimationRange((*keyword)->value(), document.cssParserContext(), type);
    else
        result = offsetValue(std::get<Ref<CSSNumericValue>>(value));

    if (!result)
        return invalidRange();

    // An animation without a target has no font to measure "em" with, so the range of an animation takes only lengths that mean
    // the same for every element.
    ComputedStyleDependencies dependencies;
    if (RefPtr pair = dynamicDowncast<CSSValuePair>(result))
        protect(pair->second())->collectComputedStyleDependencies(dependencies);
    else
        result->collectComputedStyleDependencies(dependencies);
    if (!dependencies.isComputationallyIndependent())
        return Exception { ExceptionCode::TypeError, "The range of an animation cannot use units that depend on an element, such as em"_s };
    return result;
}

} // namespace WebCore
