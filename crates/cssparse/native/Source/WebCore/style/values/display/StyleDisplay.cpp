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
#include "CSSValueList.h"
#include "CSSValuePool.h"
#include "StyleKeyword+CSSValueCreation.h"
#include "StyleKeyword+Logging.h"
#include "StyleKeyword+Serialization.h"
#include <wtf/EnumeratedArray.h>
#include <wtf/text/TextStream.h>

namespace WebCore {
namespace Style {

// MARK: - Serialization

// The keywords of a display value that has flags, in their shortest form; empty when it has none.
static Vector<CSSValueID, 3> keywordsForFlags(Display display)
{
    Vector<CSSValueID, 3> keywords;
    if (display.flags.isEmpty())
        return keywords;

    if (display.isRunIn())
        keywords.append(CSSValueRunIn);
    else if (display.flags.contains(DisplayFlag::InlineListItem))
        keywords.append(CSSValueInline);

    switch (display.value) {
    case DisplayType::BlockFlowRoot:
    case DisplayType::InlineFlowRoot:
        keywords.append(CSSValueFlowRoot);
        break;
    case DisplayType::BlockTable:
        keywords.append(CSSValueTable);
        break;
    case DisplayType::BlockFlex:
        keywords.append(CSSValueFlex);
        break;
    case DisplayType::BlockGrid:
        keywords.append(CSSValueGrid);
        break;
    case DisplayType::BlockGridLanes:
        keywords.append(CSSValueGridLanes);
        break;
    case DisplayType::BlockRuby:
        keywords.append(CSSValueRuby);
        break;
    case DisplayType::BlockFlowListItem:
        if (display.flags.contains(DisplayFlag::FlowRootListItem))
            keywords.append(CSSValueFlowRoot);
        break;
    default:
        break;
    }

    if (display.value == DisplayType::BlockFlowListItem || display.flags.contains(DisplayFlag::InlineListItem))
        keywords.append(CSSValueListItem);
    return keywords;
}

Ref<CSSValue> CSSValueCreation<Display>::operator()(CSSValuePool& pool, const ComputedStyle& style, const Display& value)
{
    auto keywords = keywordsForFlags(value);
    if (keywords.isEmpty())
        return createCSSValue(pool, style, value.value);
    if (keywords.size() == 1)
        return CSSKeywordValue::create(keywords[0]);

    CSSValueListBuilder list;
    for (auto keyword : keywords)
        list.append(CSSKeywordValue::create(keyword));
    return CSSValueList::createSpaceSeparated(WTF::move(list));
}

void Serialize<Display>::operator()(StringBuilder& builder, const CSS::SerializationContext& context, const ComputedStyle& style, const Display& value)
{
    auto keywords = keywordsForFlags(value);
    if (keywords.isEmpty()) {
        serializationForCSS(builder, context, style, value.value);
        return;
    }
    builder.append(interleave(keywords, [](auto& builder, CSSValueID keyword) { builder.append(nameLiteralForSerialization(keyword)); }, ' '));
}

WTF::TextStream& operator<<(WTF::TextStream& ts, const Display& value)
{
    auto keywords = keywordsForFlags(value);
    if (keywords.isEmpty())
        return ts << value.value;
    for (size_t i = 0; i < keywords.size(); ++i)
        ts << (i ? " " : "") << nameLiteral(keywords[i]);
    return ts;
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
