// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "CSSPropertyParserConsumer+GapRules.h"

#include "CSSFunctionValue.h"
#include "CSSKeywordValueInlines.h"
#include "CSSParserTokenRange.h"
#include "CSSPropertyParserConsumer+CSSPrimitiveValueResolver.h"
#include "CSSPropertyParserConsumer+Color.h"
#include "CSSPropertyParserConsumer+Ident.h"
#include "CSSPropertyParserConsumer+IntegerDefinitions.h"
#include "CSSPropertyParserConsumer+Primitives.h"
#include "CSSPropertyParserState.h"
#include "CSSPropertyParsing.h"
#include "CSSValueKeywords.h"
#include "CSSValueList.h"

namespace WebCore {
namespace CSSPropertyParserHelpers {

// The lists of the N longhands that are read together: one for a longhand, three for a shorthand.
template<size_t N> using ListBuilders = std::array<CSSValueListBuilder, N>;

template<size_t N> static Ref<CSSValue> finishList(ListBuilders<N>& lists, size_t index)
{
    auto& list = lists[index];
    if (list.size() == 1 && !is<CSSFunctionValue>(list[0]))
        return WTF::move(list[0]);
    return CSSValueList::createCommaSeparated(WTF::move(list));
}

// Reads [ <value> | repeat( [ <integer [1,∞]> | auto ], <value># ) ]#, with at most one repeat(auto).
// `consumeValue` reads one value and appends it to every one of the lists.
template<size_t N, typename ValueConsumer> static bool consumeListWithRepeats(CSSParserTokenRange& range, CSS::PropertyParserState& state, ListBuilders<N>& lists, NOESCAPE const ValueConsumer& consumeValue)
{
    using CountResolver = CSSPrimitiveValueResolver<CSS::Integer<CSS::Range { 1, CSS::Range::infinity }>>;

    bool hasAutoRepeat = false;
    do {
        if (range.peek().functionId() != CSSValueRepeat) {
            if (!consumeValue(range, lists))
                return false;
            continue;
        }

        auto arguments = consumeFunction(range);
        RefPtr<CSSValue> count = consumeIdent<CSSValueAuto>(arguments);
        if (count) {
            if (hasAutoRepeat)
                return false;
            hasAutoRepeat = true;
        } else
            count = CountResolver::consumeAndResolve(arguments, state);
        if (!count)
            return false;

        ListBuilders<N> repeated;
        for (auto& list : repeated)
            list.append(Ref { *count });
        if (!consumeCommaIncludingWhitespace(arguments))
            return false;
        do {
            if (!consumeValue(arguments, repeated))
                return false;
        } while (consumeCommaIncludingWhitespace(arguments));
        if (!arguments.atEnd())
            return false;

        for (size_t i = 0; i < N; ++i)
            lists[i].append(CSSFunctionValue::create(CSSValueRepeat, WTF::move(repeated[i])));
    } while (consumeCommaIncludingWhitespace(range));
    return true;
}

template<typename ValueConsumer> static RefPtr<CSSValue> consumeLonghand(CSSParserTokenRange& range, CSS::PropertyParserState& state, NOESCAPE const ValueConsumer& consumeValue)
{
    ListBuilders<1> lists;
    bool succeeded = consumeListWithRepeats(range, state, lists, [&](CSSParserTokenRange& valueRange, ListBuilders<1>& destination) {
        RefPtr value = consumeValue(valueRange);
        if (!value)
            return false;
        destination[0].append(value.releaseNonNull());
        return true;
    });
    if (!succeeded)
        return nullptr;
    return finishList(lists, 0);
}

static RefPtr<CSSValue> consumeLineStyle(CSSParserTokenRange& range)
{
    return consumeIdent<CSSValueNone, CSSValueHidden, CSSValueDotted, CSSValueDashed, CSSValueSolid, CSSValueDouble, CSSValueGroove, CSSValueRidge, CSSValueInset, CSSValueOutset>(range);
}

RefPtr<CSSValue> consumeGapRuleWidths(CSSParserTokenRange& range, CSS::PropertyParserState& state)
{
    return consumeLonghand(range, state, [&](CSSParserTokenRange& valueRange) {
        return CSSPropertyParsing::consumeLineWidth(valueRange, state);
    });
}

RefPtr<CSSValue> consumeGapRuleStyles(CSSParserTokenRange& range, CSS::PropertyParserState& state)
{
    return consumeLonghand(range, state, [](CSSParserTokenRange& valueRange) {
        return consumeLineStyle(valueRange);
    });
}

RefPtr<CSSValue> consumeGapRuleColors(CSSParserTokenRange& range, CSS::PropertyParserState& state)
{
    return consumeLonghand(range, state, [&](CSSParserTokenRange& valueRange) -> RefPtr<CSSValue> {
        return consumeColor(valueRange, state);
    });
}

std::optional<GapRuleLists> consumeGapRules(CSSParserTokenRange& range, CSS::PropertyParserState& state)
{
    ListBuilders<3> lists;
    bool succeeded = consumeListWithRepeats(range, state, lists, [&](CSSParserTokenRange& ruleRange, ListBuilders<3>& destination) {
        RefPtr<CSSValue> width;
        RefPtr<CSSValue> style;
        RefPtr<CSSValue> color;
        while (!ruleRange.atEnd() && ruleRange.peek().type() != CommaToken) {
            if (!width && (width = CSSPropertyParsing::consumeLineWidth(ruleRange, state)))
                continue;
            if (!style && (style = consumeLineStyle(ruleRange)))
                continue;
            if (!color && (color = consumeColor(ruleRange, state)))
                continue;
            return false;
        }
        if (!width && !style && !color)
            return false;

        auto valueOrKeyword = [](RefPtr<CSSValue>&& value, CSSValueID initialKeyword) -> Ref<CSSValue> {
            if (value)
                return value.releaseNonNull();
            return CSSKeywordValue::create(initialKeyword);
        };
        destination[0].append(valueOrKeyword(WTF::move(width), CSSValueMedium));
        destination[1].append(valueOrKeyword(WTF::move(style), CSSValueNone));
        destination[2].append(valueOrKeyword(WTF::move(color), CSSValueCurrentcolor));
        return true;
    });
    if (!succeeded)
        return std::nullopt;
    return GapRuleLists { finishList(lists, 0), finishList(lists, 1), finishList(lists, 2) };
}

} // namespace CSSPropertyParserHelpers
} // namespace WebCore
