/*
 * Copyright (C) 2024-2026 Samuel Weinig <sam@webkit.org>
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
#include "StylePosition.h"

#include "CSSPositionValue.h"
#include "StyleBuilderChecking.h"
#include "StyleCalculationTree.h"
#include "StyleComputedStyle.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"

namespace WebCore {
namespace Style {

auto CSSValueConversion<Position>::operator()(BuilderState& state, const CSSValue& value) -> Position
{
    RefPtr positionValue = requiredDowncast<CSSPositionValue>(state, value);
    if (!positionValue)
        return { 0_css_px, 0_css_px };
    return toStyle(positionValue->position(), state);
}

auto CSSValueConversion<PositionX>::operator()(BuilderState& state, const CSSValue& value) -> PositionX
{
    RefPtr positionXValue = requiredDowncast<CSSPositionXValue>(state, value);
    if (!positionXValue)
        return 0_css_px;
    return toStyle(positionXValue->position(), state);
}

auto CSSValueConversion<PositionY>::operator()(BuilderState& state, const CSSValue& value) -> PositionY
{
    RefPtr positionYValue = requiredDowncast<CSSPositionYValue>(state, value);
    if (!positionYValue)
        return 0_css_px;
    return toStyle(positionYValue->position(), state);
}

} // namespace Style
} // namespace WebCore
