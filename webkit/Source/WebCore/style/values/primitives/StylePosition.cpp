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
#include "StyleCalculationTree.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes+Evaluation.h"

namespace WebCore {
namespace Style {

using namespace CSS::Literals;

auto ToCSS<TwoComponentPositionHorizontal>::operator()(const TwoComponentPositionHorizontal& value, const Style::ComputedStyle& style) -> CSS::TwoComponentPositionHorizontal
{
    return WTF::switchOn(value.offset,
        [&](const auto& value) {
            return CSS::TwoComponentPositionHorizontal { toCSS(LengthPercentage<CSS::AllUnzoomed> { value }, style) };
        }
    );
}

auto ToCSS<TwoComponentPositionVertical>::operator()(const TwoComponentPositionVertical& value, const Style::ComputedStyle& style) -> CSS::TwoComponentPositionVertical
{
    return WTF::switchOn(value.offset,
        [&](const auto& value) {
            return CSS::TwoComponentPositionVertical { toCSS(LengthPercentage<CSS::AllUnzoomed> { value }, style) };
        }
    );
}

// MARK: <position> conversion

auto ToCSS<Position>::operator()(const Position& value, const Style::ComputedStyle& style) -> CSS::Position
{
    return CSS::TwoComponentPositionHorizontalVertical {
        WTF::switchOn(value.x,
            [&](const auto& value) {
                return CSS::TwoComponentPositionHorizontal { toCSS(LengthPercentage<CSS::AllUnzoomed> { value }, style) };
            }
        ),
        WTF::switchOn(value.y,
            [&](const auto& value) {
                return CSS::TwoComponentPositionVertical { toCSS(LengthPercentage<CSS::AllUnzoomed> { value }, style) };
            }
        )
    };
}

// MARK: <position-x> conversion

auto ToCSS<PositionX>::operator()(const PositionX& value, const Style::ComputedStyle& style) -> CSS::PositionX
{
    return WTF::switchOn(value,
        [&](const auto& value) {
            return CSS::TwoComponentPositionHorizontal { toCSS(LengthPercentage<CSS::AllUnzoomed> { value }, style) };
        }
    );
}

// MARK: <position-y> conversion

auto ToCSS<PositionY>::operator()(const PositionY& value, const Style::ComputedStyle& style) -> CSS::PositionY
{
    return WTF::switchOn(value,
        [&](const auto& value) {
            return CSS::TwoComponentPositionVertical { toCSS(LengthPercentage<CSS::AllUnzoomed> { value }, style) };
        }
    );
}

// MARK: - Evaluation

auto Evaluation<Position, FloatPoint>::operator()(const Position& position, FloatSize referenceBox, ZoomFactor zoom) -> FloatPoint
{
    return {
        evaluate<float>(position.x, referenceBox.width(), zoom),
        evaluate<float>(position.y, referenceBox.height(), zoom)
    };
}
} // namespace Style
} // namespace WebCore
