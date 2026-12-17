/*
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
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
#include "StyleTextIndent.h"

#include "CSSKeywordValue.h"
#include "StylePrimitiveNumericTypes+Blending.h"
#include "StylePrimitiveNumericTypes+CSSValueConversion.h"

namespace WebCore {
namespace Style {

using namespace CSS::Literals;

// MARK: - Conversion

auto CSSValueConversion<TextIndent>::operator()(BuilderState& state, const CSSValue& value) -> TextIndent
{
    if (RefPtr primitiveValue = dynamicDowncast<CSSPrimitiveValue>(value))
        return toStyleFromCSSValue<TextIndent::Amount>(state, *primitiveValue);

    auto list = requiredListDowncast<CSSValueList, CSSValue>(state, value);
    if (!list)
        return 0_css_px;

    std::optional<TextIndent::Amount> amount;
    std::optional<CSS::Keyword::Hanging> hanging;
    std::optional<CSS::Keyword::EachLine> eachLine;

    for (Ref item : *list) {
        if (RefPtr primitiveValue = dynamicDowncast<CSSPrimitiveValue>(item)) {
            if (amount) {
                state.setCurrentPropertyInvalidAtComputedValueTime();
                return 0_css_px;
            }
            amount = toStyleFromCSSValue<TextIndent::Amount>(state, *primitiveValue);
        } else if (RefPtr keywordValue = dynamicDowncast<CSSKeywordValue>(item)) {
            switch (keywordValue->valueID()) {
            case CSSValueHanging:
                if (hanging) {
                    state.setCurrentPropertyInvalidAtComputedValueTime();
                    return 0_css_px;
                }
                hanging = CSS::Keyword::Hanging { };
                break;
            case CSSValueEachLine:
                if (eachLine) {
                    state.setCurrentPropertyInvalidAtComputedValueTime();
                    return 0_css_px;
                }
                eachLine = CSS::Keyword::EachLine { };
                break;
            default:
                state.setCurrentPropertyInvalidAtComputedValueTime();
                return 0_css_px;
            }
        } else {
            state.setCurrentPropertyInvalidAtComputedValueTime();
            return 0_css_px;
        }
    }

    if (!amount) {
        state.setCurrentPropertyInvalidAtComputedValueTime();
        return 0_css_px;
    }

    return TextIndent { WTF::move(*amount), hanging, eachLine };
}

} // namespace Style
} // namespace WebCore
