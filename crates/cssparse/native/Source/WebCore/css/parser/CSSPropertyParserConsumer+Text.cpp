// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "CSSPropertyParserConsumer+Text.h"

#include "CSSKeywordValueInlines.h"
#include "CSSParserTokenRange.h"
#include "CSSPrimitiveValue.h"
#include "CSSPropertyParserConsumer+CSSPrimitiveValueResolver.h"
#include "CSSPropertyParserConsumer+Ident.h"
#include "CSSPropertyParserConsumer+IntegerDefinitions.h"
#include "CSSPropertyParserState.h"
#include "CSSValueKeywords.h"
#include "CSSValueList.h"

namespace WebCore {
namespace CSSPropertyParserHelpers {

RefPtr<CSSValue> consumeHyphenateLimitChars(CSSParserTokenRange& range, CSS::PropertyParserState& state)
{
    // <'hyphenate-limit-chars'> = [ auto | <integer [1,∞]> ]{1,3}
    // https://drafts.csswg.org/css-text-4/#propdef-hyphenate-limit-chars
    // The values are the shortest word that is hyphenated, the fewest characters before a hyphen and the fewest after
    // one. "If the third value is missing, it is the same as the second. If the second is missing, then it is auto."
    // The specified value is the shortest list that means the same: "5 2 2" is "5 2", "auto auto" is "auto".

    auto consumeValue = [&](CSSParserTokenRange& range) -> RefPtr<CSSValue> {
        if (range.peek().id() == CSSValueAuto)
            return consumeIdent(range);
        return CSSPrimitiveValueResolver<CSS::Integer<CSS::Range { 1, CSS::Range::infinity }>>::consumeAndResolve(range, state);
    };

    CSSValueListBuilder values;
    while (values.size() < 3 && !range.atEnd()) {
        auto value = consumeValue(range);
        if (!value)
            break;
        values.append(value.releaseNonNull());
    }
    if (values.isEmpty())
        return nullptr;

    if (values.size() == 3 && values[2]->equals(values[1].get()))
        values.removeLast();
    if (values.size() == 2 && isValueID(values[1], CSSValueAuto))
        values.removeLast();

    return CSSValueList::createSpaceSeparated(WTF::move(values));
}

RefPtr<CSSValue> consumeWordSpaceTransform(CSSParserTokenRange& range, CSS::PropertyParserState&)
{
    // <'word-space-transform'> = none | [ space | ideographic-space ] && auto-phrase?
    // https://drafts.csswg.org/css-text-4/#word-space-transform
    // The keywords are kept in the order they were written ("auto-phrase space" stays as it is); the computed value
    // writes them in the order of the grammar.

    if (range.peek().id() == CSSValueNone)
        return consumeIdent(range);

    RefPtr<CSSValue> space;
    RefPtr<CSSValue> autoPhrase;
    CSSValueListBuilder values;
    while (!range.atEnd()) {
        if (!space) {
            if (auto value = consumeIdent<CSSValueSpace, CSSValueIdeographicSpace>(range)) {
                space = value;
                values.append(value.releaseNonNull());
                continue;
            }
        }
        if (!autoPhrase) {
            if (auto value = consumeIdent<CSSValueAutoPhrase>(range)) {
                autoPhrase = value;
                values.append(value.releaseNonNull());
                continue;
            }
        }
        break;
    }
    if (!space)
        return nullptr;

    return CSSValueList::createSpaceSeparated(WTF::move(values));
}

} // namespace CSSPropertyParserHelpers
} // namespace WebCore
