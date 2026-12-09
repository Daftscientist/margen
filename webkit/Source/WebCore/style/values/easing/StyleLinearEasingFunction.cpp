/*
 * Copyright (C) 2024 Samuel Weinig <sam@webkit.org>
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
#include "StyleLinearEasingFunction.h"

#include "StyleLinearEasingFunction+Resolution.h"

#include "CSSPrimitiveNumericTypes+ComputedStyleDependencies.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "TimingFunction.h"
#include <wtf/IndexedRange.h>

namespace WebCore {
namespace Style {

CSS::LinearEasingFunction toCSSLinearEasingFunction(const LinearTimingFunction& function, const Style::ComputedStyle& style)
{
    return CSS::LinearEasingFunction {
        .parameters = {
            .stops = {
                function.points().map([&](const auto& point) {
                    return CSS::LinearEasingParameters::Stop {
                        .output = toCSS(Number<> { point.value }, style),
                        .input = CSS::LinearEasingParameters::Stop::Length {
                            .input = toCSS(Percentage<> { point.progress * 100 }, style),
                            .extra = std::nullopt
                        }
                    };
                })
            }
        }
    };
}

Ref<TimingFunction> createTimingFunctionDeprecated(const CSS::LinearEasingFunction& function)
{
    if (!CSS::collectComputedStyleDependencies(function).canResolveDependenciesWithConversionData({ }))
        return LinearTimingFunction::create();

    return createTimingFunctionWithResolver(function, [&](const auto& value) -> double {
        return toStyleNoConversionDataRequired(value).value;
    });
}
} // namespace Style
} // namespace WebCore
