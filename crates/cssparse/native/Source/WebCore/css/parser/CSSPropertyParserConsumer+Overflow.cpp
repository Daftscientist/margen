/*
 * Copyright (C) 2026 Suraj Thanugundla <contact@surajt.com>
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
#include "CSSPropertyParserConsumer+Overflow.h"

#include "CSSKeywordValueInlines.h"
#include "CSSParserTokenRange.h"
#include "CSSPropertyParserConsumer+CSSPrimitiveValueResolver.h"
#include "CSSPropertyParserConsumer+Ident.h"
#include "CSSPropertyParserConsumer+IntegerDefinitions.h"
#include "CSSPropertyParserConsumer+LengthDefinitions.h"
#include "CSSPropertyParserState.h"
#include "CSSPropertyParsing.h"
#include "CSSValueKeywords.h"
#include "CSSValueList.h"

namespace WebCore {
namespace CSSPropertyParserHelpers {

RefPtr<CSSValue> consumeOverflowClipMargin(CSSParserTokenRange& range, CSS::PropertyParserState& state)
{
    // <'overflow-clip-margin'> = <visual-box> || <length>
    // https://drafts.csswg.org/css-overflow-4/#overflow-clip-margin
    // The length may be negative, which draws the clip edge inside the reference box (the current draft and its
    // web-platform-tests; the first draft took <length [0,∞]>).
    RefPtr<CSSValue> visualBox;
    auto tryConsumeVisualBox = [&visualBox](CSSParserTokenRange& range) -> bool {
        if (visualBox)
            return false;
        visualBox = CSSPropertyParsing::consumeVisualBox(range);
        return !!visualBox;
    };

    RefPtr<CSSPrimitiveValue> length;
    auto tryConsumeLength = [&length](CSSParserTokenRange& range, CSS::PropertyParserState& state) -> bool {
        auto consumeLength = [](CSSParserTokenRange& range, CSS::PropertyParserState& state) -> RefPtr<CSSPrimitiveValue> {
            return CSSPrimitiveValueResolver<CSS::Length<CSS::AllUnzoomed>>::consumeAndResolve(range, state);
        };
        if (length)
            return false;
        length = consumeLength(range, state);
        return !!length;
    };

    for (size_t i = 0; i < 2 && !range.atEnd(); ++i) {
        if (tryConsumeVisualBox(range) || tryConsumeLength(range, state))
            continue;
        break;
    }

    if (!visualBox && !length)
        return nullptr;

    CSSValueListBuilder list;
    // Default value is padding-box
    if (visualBox && !isValueID(visualBox, CSSValuePaddingBox))
        list.append(visualBox.releaseNonNull());

    // Default value is 0px
    if (length && !length->isZero().value_or(false))
        list.append(length.releaseNonNull());

    if (list.isEmpty())
        return { CSSPrimitiveValue::create(0, CSSUnitType::CSS_PX) };

    if (list.size() == 1)
        return WTF::move(list[0]);

    return CSSValueList::createSpaceSeparated(WTF::move(list));
}

RefPtr<CSSValue> consumeMaxLines(CSSParserTokenRange& range, CSS::PropertyParserState& state)
{
    // <'max-lines'> = auto || <integer [1,∞]>
    // https://drafts.csswg.org/css-overflow-4/#propdef-max-lines
    // The specified value writes the number first: "auto 8" is "8 auto".
    RefPtr<CSSValue> count;
    RefPtr<CSSValue> autoKeyword;
    for (size_t i = 0; i < 2 && !range.atEnd(); ++i) {
        if (!count && (count = CSSPrimitiveValueResolver<CSS::Integer<CSS::Range { 1, CSS::Range::infinity }>>::consumeAndResolve(range, state)))
            continue;
        if (!autoKeyword && (autoKeyword = consumeIdent<CSSValueAuto>(range)))
            continue;
        break;
    }
    if (!count)
        return autoKeyword;
    if (!autoKeyword)
        return count;
    return CSSValueList::createSpaceSeparated(count.releaseNonNull(), autoKeyword.releaseNonNull());
}

} // namespace CSSPropertyParserHelpers
} // namespace WebCore
