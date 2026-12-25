// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include <WebCore/StyleGapRules.h>

#include "CSSFunctionValue.h"
#include "CSSKeywordValueInlines.h"
#include "CSSPrimitiveValue.h"
#include "CSSValueList.h"
#include "CSSValuePool.h"
#include "StyleBuilderChecking.h"
#include "StyleComputedStyle.h"
#include "StyleForVisitedLink.h"
#include "StyleInterpolationContext.h"
#include "StyleKeyword+CSSValueConversion.h"
#include "StyleKeyword+CSSValueCreation.h"
#include "StyleKeyword+Logging.h"
#include "StyleKeyword+Serialization.h"
#include "StylePrimitiveNumericTypes+Blending.h"
#include "StylePrimitiveNumericTypes+CSSValueConversion.h"
#include "StylePrimitiveNumericTypes+CSSValueCreation.h"
#include "StylePrimitiveNumericTypes+Logging.h"
#include "StylePrimitiveNumericTypes+Serialization.h"
#include <numeric>
#include <wtf/text/TextStream.h>

namespace WebCore {
namespace Style {

// MARK: - Conversion

// Builds a list from the specified value, which has the form that CSSPropertyParserConsumer+GapRules.h describes.
template<GapRuleListDerived List, typename ValueConverter> static List convertList(BuilderState& state, const CSSValue& value, NOESCAPE const ValueConverter& convertValue)
{
    using Part = typename List::Part;
    using Count = Integer<CSS::Range { 1, CSS::Range::infinity }>;

    RefPtr list = dynamicDowncast<CSSValueList>(value);
    if (!list && !is<CSSFunctionValue>(value))
        return List { convertValue(value) };

    Vector<Part, 1> parts;
    // Values that are not in a repeat() share a part with the ones next to them.
    bool canAppendToLastPart = false;
    auto appendItem = [&](const CSSValue& item) {
        RefPtr function = dynamicDowncast<CSSFunctionValue>(item);
        if (!function) {
            if (!canAppendToLastPart)
                parts.append(Part { });
            parts.last().values.append(convertValue(item));
            canAppendToLastPart = true;
            return;
        }

        canAppendToLastPart = false;
        if (function->name() != CSSValueRepeat || function->size() < 2) {
            state.setCurrentPropertyInvalidAtComputedValueTime();
            return;
        }
        Part part { .isRepeat = true, .values = { } };
        Ref count = *function->item(0);
        if (isValueID(count.get(), CSSValueAuto))
            part.repetitions = Part::autoRepeat;
        else
            part.repetitions = std::max(1, static_cast<int>(toStyleFromCSSValue<Count>(state, count.get()).value));
        part.values.reserveInitialCapacity(function->size() - 1);
        for (unsigned i = 1; i < function->size(); ++i)
            part.values.append(convertValue(*function->item(i)));
        parts.append(WTF::move(part));
    };

    if (list) {
        for (Ref item : *list)
            appendItem(item);
    } else
        appendItem(value);

    if (parts.isEmpty()) {
        state.setCurrentPropertyInvalidAtComputedValueTime();
        return List { convertValue(value) };
    }
    return List { WTF::move(parts) };
}

auto CSSValueConversion<GapRuleWidths>::operator()(BuilderState& state, const CSSValue& value) -> GapRuleWidths
{
    return convertList<GapRuleWidths>(state, value, [&](const CSSValue& item) {
        return toStyleFromCSSValue<LineWidth>(state, item);
    });
}

auto CSSValueConversion<GapRuleStyles>::operator()(BuilderState& state, const CSSValue& value) -> GapRuleStyles
{
    return convertList<GapRuleStyles>(state, value, [&](const CSSValue& item) {
        return toStyleFromCSSValue<BorderStyle>(state, item);
    });
}

auto CSSValueConversion<GapRuleColors>::operator()(BuilderState& state, const CSSValue& value, ForVisitedLink forVisitedLink) -> GapRuleColors
{
    return convertList<GapRuleColors>(state, value, [&](const CSSValue& item) {
        return toStyleFromCSSValue<Color>(state, item, forVisitedLink);
    });
}

auto CSSValueConversion<GapRuleColors>::operator()(BuilderState& state, const CSSValue& value) -> GapRuleColors
{
    return this->operator()(state, value, ForVisitedLink::No);
}

template<GapRuleListDerived List> static Ref<CSSValue> createListValue(CSSValuePool& pool, const Style::ComputedStyle& style, const List& list)
{
    CSSValueListBuilder items;
    for (auto& part : list.parts()) {
        if (!part.isRepeat) {
            for (auto& value : part.values)
                items.append(createCSSValue(pool, style, value));
            continue;
        }
        CSSValueListBuilder arguments;
        if (part.isAutoRepeat())
            arguments.append(CSSKeywordValue::create(CSSValueAuto));
        else
            arguments.append(CSSPrimitiveValue::createInteger(part.repetitions));
        for (auto& value : part.values)
            arguments.append(createCSSValue(pool, style, value));
        items.append(CSSFunctionValue::create(CSSValueRepeat, WTF::move(arguments)));
    }
    if (items.size() == 1 && !is<CSSFunctionValue>(items[0]))
        return WTF::move(items[0]);
    return CSSValueList::createCommaSeparated(WTF::move(items));
}

auto CSSValueCreation<GapRuleWidths>::operator()(CSSValuePool& pool, const Style::ComputedStyle& style, const GapRuleWidths& list) -> Ref<CSSValue>
{
    return createListValue(pool, style, list);
}

auto CSSValueCreation<GapRuleStyles>::operator()(CSSValuePool& pool, const Style::ComputedStyle& style, const GapRuleStyles& list) -> Ref<CSSValue>
{
    return createListValue(pool, style, list);
}

auto CSSValueCreation<GapRuleColors>::operator()(CSSValuePool& pool, const Style::ComputedStyle& style, const GapRuleColors& list) -> Ref<CSSValue>
{
    return createListValue(pool, style, list);
}

// MARK: - Serialization

template<GapRuleListDerived List, typename Append> static void appendList(const List& list, NOESCAPE const Append& appendValue, NOESCAPE const auto& appendText)
{
    bool isFirstItem = true;
    for (auto& part : list.parts()) {
        if (part.isRepeat) {
            if (!std::exchange(isFirstItem, false))
                appendText(", "_s);
            appendText("repeat("_s);
            if (part.isAutoRepeat())
                appendText("auto"_s);
            else
                appendText(part.repetitions);
        }
        for (auto& value : part.values) {
            if (part.isRepeat || !std::exchange(isFirstItem, false))
                appendText(", "_s);
            appendValue(value);
        }
        if (part.isRepeat)
            appendText(")"_s);
    }
}

template<GapRuleListDerived List> static void serializeList(StringBuilder& builder, const CSS::SerializationContext& context, const Style::ComputedStyle& style, const List& list)
{
    appendList(list, [&](auto& value) {
        serializationForCSS(builder, context, style, value);
    }, [&](auto text) {
        builder.append(text);
    });
}

void Serialize<GapRuleWidths>::operator()(StringBuilder& builder, const CSS::SerializationContext& context, const Style::ComputedStyle& style, const GapRuleWidths& list)
{
    serializeList(builder, context, style, list);
}

void Serialize<GapRuleStyles>::operator()(StringBuilder& builder, const CSS::SerializationContext& context, const Style::ComputedStyle& style, const GapRuleStyles& list)
{
    serializeList(builder, context, style, list);
}

void Serialize<GapRuleColors>::operator()(StringBuilder& builder, const CSS::SerializationContext& context, const Style::ComputedStyle& style, const GapRuleColors& list)
{
    serializeList(builder, context, style, list);
}

// MARK: - Blending

// The longest list that an animation produces. Two lists with coprime lengths need the product of the lengths, and that
// again and again while the animation runs; beyond this they change from one to the other without steps in between.
static constexpr uint64_t maximumBlendedSize = 4096;

// The number of values that a list has before, in and after its repeat(auto), with every other repeat() written out.
// Without a repeat(auto) all values count as `before`.
struct ExpandedSizes {
    uint64_t before { 0 };
    uint64_t inAutoRepeat { 0 };
    uint64_t after { 0 };
};

template<GapRuleListDerived List> static std::optional<ExpandedSizes> expandedSizes(const List& list)
{
    ExpandedSizes sizes;
    for (auto& part : list.parts()) {
        auto size = part.isAutoRepeat() ? part.values.size() : part.expandedSize();
        if (size > maximumBlendedSize)
            return std::nullopt;
        (part.isAutoRepeat() ? sizes.inAutoRepeat : sizes.inAutoRepeat ? sizes.after : sizes.before) += size;
        if (sizes.before > maximumBlendedSize || sizes.after > maximumBlendedSize)
            return std::nullopt;
    }
    return sizes;
}

// The sizes of the list that blending `a` and `b` gives, or nothing if they can only be exchanged for each other.
template<GapRuleListDerived List> static std::optional<ExpandedSizes> blendedSizes(const List& a, const List& b)
{
    auto aSizes = expandedSizes(a);
    auto bSizes = expandedSizes(b);
    if (!aSizes || !bSizes || !aSizes->inAutoRepeat != !bSizes->inAutoRepeat)
        return std::nullopt;

    ExpandedSizes result;
    if (aSizes->inAutoRepeat) {
        if (aSizes->before != bSizes->before || aSizes->after != bSizes->after)
            return std::nullopt;
        result = { aSizes->before, std::lcm(aSizes->inAutoRepeat, bSizes->inAutoRepeat), aSizes->after };
    } else
        result.before = std::lcm(aSizes->before, bSizes->before);
    if (result.before + result.inAutoRepeat + result.after > maximumBlendedSize)
        return std::nullopt;
    return result;
}

template<GapRuleListDerived List, typename ValueBlender> static List blendLists(const List& a, const List& b, const BlendingContext& context, NOESCAPE const ValueBlender& blendValues)
{
    auto sizes = context.isDiscrete ? std::nullopt : blendedSizes(a, b);
    if (!sizes)
        return context.progress < 0.5 ? a : b;

    // With as many gaps as the blended list has values, both lists give gap i the value that belongs at position i.
    size_t size = sizes->before + sizes->inAutoRepeat + sizes->after;
    GapRuleAssignment<typename List::Value> aValues { a };
    GapRuleAssignment<typename List::Value> bValues { b };

    Vector<typename List::Part, 1> parts;
    size_t position = 0;
    auto appendPart = [&](size_t partSize, unsigned repetitions) {
        if (!partSize)
            return;
        typename List::Part part { .repetitions = repetitions, .isRepeat = repetitions == List::Part::autoRepeat, .values = { } };
        part.values.reserveInitialCapacity(partSize);
        for (auto end = position + partSize; position < end; ++position)
            part.values.append(blendValues(aValues.valueFor(position, size), bValues.valueFor(position, size)));
        parts.append(WTF::move(part));
    };
    appendPart(sizes->before, 1);
    appendPart(sizes->inAutoRepeat, List::Part::autoRepeat);
    appendPart(sizes->after, 1);
    return List { WTF::move(parts) };
}

auto Blending<GapRuleWidths>::canBlend(const GapRuleWidths& a, const GapRuleWidths& b) -> bool
{
    return !!blendedSizes(a, b);
}

auto Blending<GapRuleWidths>::blend(const GapRuleWidths& a, const GapRuleWidths& b, const Style::ComputedStyle& aStyle, const Style::ComputedStyle& bStyle, const Interpolation::Context& context) -> GapRuleWidths
{
    return blendLists(a, b, context, [&](const LineWidth& aWidth, const LineWidth& bWidth) {
        return Style::blend(aWidth, bWidth, aStyle, bStyle, context);
    });
}

auto Blending<GapRuleColors>::equals(const GapRuleColors& a, const GapRuleColors& b, const Style::ComputedStyle& aStyle, const Style::ComputedStyle& bStyle) -> bool
{
    return std::ranges::equal(a.parts(), b.parts(), [&](auto& aPart, auto& bPart) {
        return aPart.repetitions == bPart.repetitions
            && std::ranges::equal(aPart.values, bPart.values, [&](auto& aColor, auto& bColor) {
                return Style::equalsForBlending(aColor, bColor, aStyle, bStyle);
            });
    });
}

auto Blending<GapRuleColors>::canBlend(const GapRuleColors& a, const GapRuleColors& b) -> bool
{
    // As for a single color, a change of `color` alone does not start a transition here.
    auto hasOtherColor = [](const GapRuleColors& colors) {
        return colors.containsIf([](auto& color) { return !color.isCurrentColor(); });
    };
    return (hasOtherColor(a) || hasOtherColor(b)) && blendedSizes(a, b);
}

auto Blending<GapRuleColors>::blend(const GapRuleColors& a, const GapRuleColors& b, const Style::ComputedStyle& aStyle, const Style::ComputedStyle& bStyle, const Interpolation::Context& context) -> GapRuleColors
{
    return blendLists(a, b, context, [&](const Color& aColor, const Color& bColor) {
        return Style::blend(aColor, bColor, aStyle, bStyle, context);
    });
}

// MARK: - Logging

template<GapRuleListDerived List> static TextStream& logList(TextStream& ts, const List& list)
{
    appendList(list, [&](auto& value) { ts << value; }, [&](auto text) { ts << text; });
    return ts;
}

TextStream& operator<<(TextStream& ts, const GapRuleWidths& list)
{
    return logList(ts, list);
}

TextStream& operator<<(TextStream& ts, const GapRuleStyles& list)
{
    return logList(ts, list);
}

TextStream& operator<<(TextStream& ts, const GapRuleColors& list)
{
    return logList(ts, list);
}

} // namespace Style
} // namespace WebCore
