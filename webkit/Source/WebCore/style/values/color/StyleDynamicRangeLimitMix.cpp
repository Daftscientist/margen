/*
 * Copyright (C) 2025 Sam Weinig. All rights reserved.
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
#include "StyleDynamicRangeLimitMix.h"

#include "CSSDynamicRangeLimitMix.h"
#include "StyleDynamicRangeLimit.h"
#include "StyleKeyword+Logging.h"
#include "StylePrimitiveNumericTypes+Conversions.h"
#include "StylePrimitiveNumericTypes+Logging.h"

namespace WebCore {
namespace Style {

using namespace CSS::Literals;

void addWeightedLimitTo(DynamicRangeLimitMixFunction& addingTo, const DynamicRangeLimit& limit, const DynamicRangeLimitMixPercentage& mixPercentage)
{
    WTF::switchOn(limit,
        [&](const CSS::Keyword::Standard&) {
            addingTo->standard.value        += mixPercentage.value; /* implicit multiplication by (100 / 100) elided */
        },
        [&](const CSS::Keyword::Constrained&) {
            addingTo->constrained.value     += mixPercentage.value; /* implicit multiplication by (100 / 100) elided */
        },
        [&](const CSS::Keyword::NoLimit&) {
            addingTo->noLimit.value         += mixPercentage.value; /* implicit multiplication by (100 / 100) elided */
        },
        [&](const DynamicRangeLimitMixFunction& innerMix) {
            if (!Style::isZero(innerMix->standard))
                addingTo->standard.value    += mixPercentage.value * (innerMix->standard.value    / 100.0);
            if (!Style::isZero(innerMix->constrained))
                addingTo->constrained.value += mixPercentage.value * (innerMix->constrained.value / 100.0);
            if (!Style::isZero(innerMix->noLimit))
                addingTo->noLimit.value     += mixPercentage.value * (innerMix->noLimit.value     / 100.0);
        }
    );
}

// MARK: - Conversion

auto ToCSS<DynamicRangeLimitMixFunction>::operator()(const DynamicRangeLimitMixFunction& mix, const Style::ComputedStyle& style) -> CSS::DynamicRangeLimitMixFunction
{
    CSS::DynamicRangeLimitMixFunction result;

    if (!Style::isZero(mix.parameters.standard))
        result->parameters.value.append({ { CSS::Keyword::Standard { } },    toCSS(mix.parameters.standard, style) });
    if (!Style::isZero(mix.parameters.constrained))
        result->parameters.value.append({ { CSS::Keyword::Constrained { } }, toCSS(mix.parameters.constrained, style) });
    if (!Style::isZero(mix.parameters.noLimit))
        result->parameters.value.append({ { CSS::Keyword::NoLimit { } },     toCSS(mix.parameters.noLimit, style) });

    return result;
}

// MARK: - Logging

TextStream& operator<<(TextStream& ts, const DynamicRangeLimitMixParameters& mix)
{
    bool needsComma = false;
    if (!Style::isZero(mix.standard)) {
        ts << "standard "_s << mix.standard;
        needsComma = true;
    }
    if (!Style::isZero(mix.constrained)) {
        if (needsComma)
            ts << ", "_s;
        ts << "constrained "_s << mix.constrained;
        needsComma = true;
    }
    if (!Style::isZero(mix.noLimit)) {
        if (needsComma)
            ts << ", "_s;
        ts << "no-limit "_s << mix.noLimit;
    }

    return ts;
}
} // namespace Style
} // namespace WebCore
