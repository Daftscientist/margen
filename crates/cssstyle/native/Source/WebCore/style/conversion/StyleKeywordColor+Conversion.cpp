/*
 * Copyright (C) 2024 Apple Inc. All rights reserved.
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
#include "StyleKeywordColor.h"

#include "CSSKeywordColor.h"
#include "Document.h"
#include "StyleTheme.h"
#include "StyleBuilderState.h"
#include "StyleColor.h"
#include "StyleColorResolutionState.h"
#include "StyleComputedStyle.h"
#include "ColorLuminance.h"
#include "StyleCurrentColor.h"

namespace WebCore {
namespace Style {

WebCore::Color colorFromKeyword(CSSValueID keyword, OptionSet<StyleColorOptions> options)
{
    if (CSS::isAbsoluteColorKeyword(keyword))
        return CSS::colorFromAbsoluteKeyword(keyword);

    return defaultStyleTheme().systemColor(keyword, options);
}

Color toStyleColor(const CSS::KeywordColor& unresolved, ColorResolutionState& state)
{
    Ref protectedDocument = state.document;

    switch (unresolved.valueID) {
    case CSSValueInternalDocumentTextColor:
        return { protectedDocument->textColor() };
    case CSSValueWebkitLink:
        return { state.forVisitedLink == ForVisitedLink::Yes ? protectedDocument->visitedLinkColor(state.style) : protectedDocument->linkColor(state.style) };
    case CSSValueWebkitActivelink:
        return { protectedDocument->activeLinkColor(state.style) };
    case CSSValueWebkitFocusRingColor:
        return { defaultStyleTheme().focusRingColor(protectedDocument->styleColorOptions(state.style.ptr())) };
    case CSSValueCurrentcolor:
        return { CurrentColor() };
    case CSSValueAccentcolor:
    case CSSValueAccentcolortext: {
        // These follow the accent-color of the element, which the builder applies before the properties that can use them.
        // With `accent-color: auto` they are the colors of the theme.
        auto options = protectedDocument->styleColorOptions(state.style.ptr());
        auto accentColor = state.style->usedAccentColor(options);
        if (!accentColor.isValid())
            return { Style::colorFromKeyword(unresolved.valueID, options) };
        if (unresolved.valueID == CSSValueAccentcolor)
            return { WTF::move(accentColor) };
        bool whiteIsClearer = contrastRatio(accentColor, WebCore::Color::white) > contrastRatio(accentColor, WebCore::Color::black);
        return { WebCore::Color { whiteIsClearer ? WebCore::Color::white : WebCore::Color::black } };
    }
    default:
        return { Style::colorFromKeyword(unresolved.valueID, protectedDocument->styleColorOptions(state.style.ptr())) };
    }
}

} // namespace Style
} // namespace WebCore
