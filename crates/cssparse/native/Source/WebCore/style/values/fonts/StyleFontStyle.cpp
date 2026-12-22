/*
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
 * Copyright (C) 2026 Apple Inc. All rights reserved.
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
#include "StyleFontStyle.h"

#include "AnimationUtilities.h"
#include "CSSFontStyleWithAngleValue.h"
#include "CSSKeywordValue.h"
#include "CSSPropertyParserConsumer+Font.h"
#include "StyleKeyword+CSSValueCreation.h"
#include "StylePrimitiveNumericTypes+Blending.h"

namespace WebCore {
namespace Style {

// MARK: - Blending

auto Blending<FontStyle>::canBlend(const FontStyle& a, const FontStyle& b) -> bool
{
    return a.platformAxis() != FontStyleAxis::ital && b.platformAxis() != FontStyleAxis::ital;
}

auto Blending<FontStyle>::blend(const FontStyle& a, const FontStyle& b, const BlendingContext& context) -> FontStyle
{
    if (context.isDiscrete)
        return context.progress < 0.5 ? a : b;

    if (!a.platformSlope() && !b.platformSlope())
        return CSS::Keyword::Normal { };

    // Blending goes through the angle, which would turn the keyword `oblique` into `oblique 14deg`. The endpoints, and every
    // point between two equal values, keep the form they were written in; the points between two different values are angles.
    if (context.isReplace()) {
        if (!context.progress || a == b)
            return a;
        if (context.progress == 1)
            return b;
    }

    return Style::blend(a.angle().value_or(FontStyle::Angle { 0 }), b.angle().value_or(FontStyle::Angle { 0 }), context);
}

} // namespace Style
} // namespace WebCore
