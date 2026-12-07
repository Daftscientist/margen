/*
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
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
#include "StyleDisplay.h"

#include "AnimationUtilities.h"
#include "CSSKeywordValue.h"
#include "CSSPropertyParserConsumer+Display.h"
#include <wtf/EnumeratedArray.h>

namespace WebCore {
namespace Style {

using DisplayOutsideInsideToDisplayTypeMap = EnumeratedArray<CSSPropertyParserHelpers::DisplayOutside, EnumeratedArray<CSSPropertyParserHelpers::DisplayInside, std::optional<DisplayType>>>;

consteval DisplayOutsideInsideToDisplayTypeMap NODELETE makeDisplayOutsideInsideToDisplayTypeMap()
{
    using enum CSSPropertyParserHelpers::DisplayOutside;
    using enum CSSPropertyParserHelpers::DisplayInside;

    DisplayOutsideInsideToDisplayTypeMap result;

    result[NoOutside][NoInside]  = std::nullopt;

    result[Block][NoInside]      = DisplayType::BlockFlow;
    result[Block][Flow]          = DisplayType::BlockFlow;
    result[Block][FlowRoot]      = DisplayType::BlockFlowRoot;
    result[Block][Table]         = DisplayType::BlockTable;
    result[Block][Flex]          = DisplayType::BlockFlex;
    result[Block][Grid]          = DisplayType::BlockGrid;
    result[Block][GridLanes]     = DisplayType::BlockGridLanes;
    result[Block][Ruby]          = DisplayType::BlockRuby;

    result[Inline][NoInside]     = DisplayType::InlineFlow;
    result[Inline][Flow]         = DisplayType::InlineFlow;
    result[Inline][FlowRoot]     = DisplayType::InlineFlowRoot;
    result[Inline][Table]        = DisplayType::InlineTable;
    result[Inline][Flex]         = DisplayType::InlineFlex;
    result[Inline][Grid]         = DisplayType::InlineGrid;
    result[Inline][GridLanes]    = DisplayType::InlineGridLanes;
    result[Inline][Ruby]         = DisplayType::InlineRuby;

    result[NoOutside][Flow]      = result[Block][Flow];
    result[NoOutside][FlowRoot]  = result[Block][FlowRoot];
    result[NoOutside][Table]     = result[Block][Table];
    result[NoOutside][Flex]      = result[Block][Flex];
    result[NoOutside][Grid]      = result[Block][Grid];
    result[NoOutside][GridLanes] = result[Block][GridLanes];
    result[NoOutside][Ruby]      = result[Inline][Ruby];

    return result;
}

constexpr auto displayOutsideInsideToDisplayTypeMap = makeDisplayOutsideInsideToDisplayTypeMap();

template<CSSPropertyParserHelpers::DisplayOutside outside, CSSPropertyParserHelpers::DisplayInside inside>
consteval DisplayType NODELETE mappedDisplayType()
{
    return *displayOutsideInsideToDisplayTypeMap[outside][inside];
}

// MARK: - Blending

auto Blending<Display>::blend(Display a, Display b, const BlendingContext& context) -> Display
{
    // "In general, the display property's animation type is discrete. However, similar to interpolation of
    //  visibility, during interpolation between none and any other display value, p values between 0 and 1
    //  map to the non-none value. Additionally, the element is inert as long as its display value would
    //  compute to none when ignoring the Transitions and Animations cascade origins."
    // (https://drafts.csswg.org/css-display-4/#display-animation)

    if (a != DisplayType::None && b != DisplayType::None)
        return context.progress < 0.5 ? a : b;
    if (context.progress <= 0)
        return a;
    if (context.progress >= 1)
        return b;
    return a == DisplayType::None ? b : a;
}

} // namespace Style
} // namespace WebCore
