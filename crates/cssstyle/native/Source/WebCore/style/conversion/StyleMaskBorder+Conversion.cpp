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
#include "StyleMaskBorder.h"

#include "CSSMaskBorder.h"
#include "StyleBuilderChecking.h"
#include "StyleComputedStyle+InitialInlines.h"
#include "StyleKeyword+CSSValueCreation.h"
#include "StyleKeyword+Logging.h"
#include "StyleKeyword+Serialization.h"
#include "StylePrimitiveNumericTypes+Logging.h"
#include "StylePrimitiveNumericTypes+Serialization.h"

namespace WebCore {
namespace Style {

// MARK: - Conversion

auto ToCSS<MaskBorder>::operator()(const MaskBorder& value, const Style::ComputedStyle& style) -> CSS::MaskBorder
{
    return {
        .maskBorderSource = toCSS(value.maskBorderSource, style),
        .maskBorderSlice = toCSS(value.maskBorderSlice, style),
        .maskBorderWidth = toCSS(value.maskBorderWidth, style),
        .maskBorderOutset = toCSS(value.maskBorderOutset, style),
        .maskBorderRepeat = toCSS(value.maskBorderRepeat, style),
    };
}

auto ToStyle<CSS::MaskBorder>::operator()(const CSS::MaskBorder& value, const BuilderState& state, MaskBorderSliceOverride maskBorderSliceOverride) -> MaskBorder
{
    MaskBorder result { };

    if (value.maskBorderSource)
        result.maskBorderSource = toStyle(*value.maskBorderSource, state);
    if (value.maskBorderSlice)
        result.maskBorderSlice = toStyle(*value.maskBorderSlice, state);
    if (value.maskBorderWidth)
        result.maskBorderWidth = toStyle(*value.maskBorderWidth, state);
    if (value.maskBorderOutset)
        result.maskBorderOutset = toStyle(*value.maskBorderOutset, state);
    if (value.maskBorderRepeat)
        result.maskBorderRepeat = toStyle(*value.maskBorderRepeat, state);

    if (maskBorderSliceOverride == MaskBorderSliceOverride::AlwaysFill)
        result.maskBorderSlice.fill = CSS::Keyword::Fill { };

    return result;
}

auto CSSValueCreation<MaskBorder>::operator()(CSSValuePool& pool, const Style::ComputedStyle& style, const MaskBorder& value) -> Ref<CSSValue>
{
    return CSS::createCSSValue(pool, toCSS(value, style));
}

} // namespace Style
} // namespace WebCore
