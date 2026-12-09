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
#include "StylePrimitiveNumericTypes+Conversions.h"

#include "Settings.h"
#include "StyleBuilderState.h"
#include "StyleZoomPrimitivesInlines.h"

namespace WebCore {
namespace Style {

// MARK: - BuilderState conversion data

CSSToLengthConversionData conversionDataFromBuilderState(const BuilderState& state)
{
    return state.cssToLengthConversionData();
}

CSSToLengthConversionData conversionDataFromBuilderState(const BuilderState& state, CSS::RangeZoomOptions zoomOptions)
{
    switch (zoomOptions) {
    case CSS::RangeZoomOptions::Default:
        return state.useSVGZoomRulesForLength()
            ? state.cssToLengthConversionData().copyWithAdjustedZoom(1.0f)
            : state.cssToLengthConversionData();
    case CSS::RangeZoomOptions::Unzoomed:
        if (evaluationTimeZoomEnabled(state))
            return state.cssToLengthConversionData().copyWithAdjustedZoom(1.0f, zoomOptions);

        return state.useSVGZoomRulesForLength()
            ? state.cssToLengthConversionData().copyWithAdjustedZoom(1.0f)
            : state.cssToLengthConversionData();
    }
    RELEASE_ASSERT_NOT_REACHED();
}

// MARK: ToCSS utilities

float adjustForZoom(float value, const Style::ComputedStyle& style)
{
    return adjustFloatForAbsoluteZoom(value, style);
}

bool evaluationTimeZoomEnabled(const Style::ComputedStyle& style)
{
    return style.evaluationTimeZoomEnabled();
}

bool evaluationTimeZoomEnabled(const BuilderState& state)
{
    return state.document().settings().evaluationTimeZoomEnabled();
}

} // namespace Style
} // namespace WebCore
