/*
 * Copyright (C) 2025 Apple Inc. All rights reserved.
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
#include "StylePositionTryFallback.h"

#include "CSSKeywordValue.h"
#include "CSSPropertyParserConsumer+Anchor.h"
#include "CSSValuePair.h"
#include "StyleCustomIdent.h"
#include "StyleKeyword+CSSValueConversion.h"
#include "StyleKeyword+CSSValueCreation.h"
#include "StyleKeyword+Logging.h"
#include "StyleKeyword+Serialization.h"
#include "StylePropertiesInlines.h"
#include "StyleValueTypes+CSSValueConversion.h"

namespace WebCore {
namespace Style {

static Ref<CSSValue> computedPositionAreaValue(const PositionTryFallback::PositionArea& value)
{
    RefPtr cssValue = protect(value.properties)->getPropertyCSSValue(CSSPropertyPositionArea);
    if (auto* pair = dynamicDowncast<CSSValuePair>(*cssValue)) {
        auto dim1 = downcast<CSSKeywordValue>(pair->first()).valueID();
        auto dim2 = downcast<CSSKeywordValue>(pair->second()).valueID();
        return CSSPropertyParserHelpers::valueForPositionArea(dim1, dim2, CSSPropertyParserHelpers::ValueType::Computed).releaseNonNull();
    }
    return cssValue.releaseNonNull();
}

bool PositionTryFallback::PositionArea::operator==(const PositionTryFallback::PositionArea& other) const
{
    if (properties && other.properties) {
        if (properties == other.properties)
            return true;

        Ref strongProperties = *properties;
        Ref strongOtherProperties = *other.properties;

        auto lhsPositionArea = strongProperties->getPropertyCSSValue(CSSPropertyPositionArea);
        ASSERT(lhsPositionArea);

        auto rhsPositionArea = strongOtherProperties->getPropertyCSSValue(CSSPropertyPositionArea);
        ASSERT(rhsPositionArea);

        return *lhsPositionArea == *rhsPositionArea;
    }

    return !properties && !other.properties;
}

bool PositionTryFallback::operator==(const PositionTryFallback& other) const
{
    if (positionArea.properties && other.positionArea.properties)
        return positionArea == other.positionArea;

    if (!positionArea.properties && !other.positionArea.properties)
        return ruleAndTactics == other.ruleAndTactics;

    // If we got here, this and other don't have the same type (e.g comparing position-area with rule + tactics)
    return false;
}

// MARK: - Serialization

void Serialize<PositionTryFallback::PositionArea>::operator()(StringBuilder& builder, const CSS::SerializationContext& context, const Style::ComputedStyle&, const PositionTryFallback::PositionArea& value)
{
    builder.append(computedPositionAreaValue(value)->cssText(context));
}

// MARK: - Logging

TextStream& operator<<(TextStream& ts, const PositionTryFallback::PositionArea& value)
{
    return ts << protect(value.properties)->getPropertyValue(CSSPropertyPositionArea);
}

} // namespace Style
} // namespace WebCore
