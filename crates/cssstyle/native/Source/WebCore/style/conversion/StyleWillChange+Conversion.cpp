/*
 * Copyright (C) 2025-2026 Samuel Weinig <sam@webkit.org>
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
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "StyleWillChange.h"

#include "CSSCustomIdentValue.h"
#include "CSSKeywordValue.h"
#include "CSSPropertyParser.h"
#include "Settings.h"
#include "StyleBuilderChecking.h"
#include <wtf/TZoneMallocInlines.h>
#include <wtf/ZippedRange.h>

namespace WebCore {
namespace Style {

// MARK: - Conversion

auto CSSValueConversion<WillChange>::operator()(BuilderState& state, const CSSValue& value) -> WillChange
{
    if (auto* keywordValue = dynamicDowncast<CSSKeywordValue>(value)) {
        switch (keywordValue->valueID()) {
        case CSSValueAuto:
            return CSS::Keyword::Auto { };
        case CSSValueScrollPosition:
            return WillChangeAnimatableFeatures { CSS::Keyword::ScrollPosition { } };
        case CSSValueContents:
            return WillChangeAnimatableFeatures { CSS::Keyword::Contents { } };
        default:
            state.setCurrentPropertyInvalidAtComputedValueTime();
            return CSS::Keyword::Auto { };
        }
    }

    if (RefPtr customIdentValue = dynamicDowncast<CSSCustomIdentValue>(value)) {
        auto customIdent = toStyle(customIdentValue->customIdent(), state);

        // If the <custom-ident> is a case-insensitive match for a currently enabled CSS property,
        // we store a WillChangeAnimatableFeature::CustomIdentWithCachedPropertyID, caching the
        // property lookup.
        if (auto propertyID = cssPropertyID(customIdent.value); propertyID && isExposed(propertyID, &state.document().settings())) {
            return WillChangeAnimatableFeatures { WillChangeAnimatableFeature::CustomIdentWithCachedPropertyID {
                .customIdent = WTF::move(customIdent),
                .propertyID = propertyID,
            } };
        }

        return WillChangeAnimatableFeatures { WTF::move(customIdent) };
    }

    auto list = requiredListDowncast<CSSValueList, CSSValue, 1>(state, value);
    if (!list)
        return CSS::Keyword::Auto { };

    return WillChangeAnimatableFeatures::map(*list, [&](auto& item) -> WillChangeAnimatableFeature {
        if (RefPtr keywordValue = dynamicDowncast<CSSKeywordValue>(item)) {
            switch (keywordValue->valueID()) {
            case CSSValueScrollPosition:
                return CSS::Keyword::ScrollPosition { };
            case CSSValueContents:
                return CSS::Keyword::Contents { };
            default:
                state.setCurrentPropertyInvalidAtComputedValueTime();
                return CSS::Keyword::Contents { };
            }
        }

        if (RefPtr customIdentValue = dynamicDowncast<CSSCustomIdentValue>(item)) {
            auto customIdent = toStyle(customIdentValue->customIdent(), state);

            // If the <custom-ident> is a case-insensitive match for a currently enabled CSS property,
            // we store a WillChangeAnimatableFeature::CustomIdentWithCachedPropertyID, caching the
            // property lookup.
            if (auto propertyID = cssPropertyID(customIdent.value); propertyID && isExposed(propertyID, &state.document().settings())) {
                return WillChangeAnimatableFeature::CustomIdentWithCachedPropertyID {
                    .customIdent = WTF::move(customIdent),
                    .propertyID = propertyID,
                };
            }

            return customIdent;
        }

        state.setCurrentPropertyInvalidAtComputedValueTime();
        return CSS::Keyword::Contents { };
    });
}

} // namespace Style
} // namespace WebCore
