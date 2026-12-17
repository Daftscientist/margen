/*
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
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
#include "DeprecatedCSSOMValue.h"
#include "Document.h"
#include "StyleBuilderChecking.h"
#include "StyleURL.h"

#include "CSSURLValue.h"
#include "StyleBuilderState.h"
#include <wtf/text/TextStream.h>

namespace WebCore {
namespace Style {

Ref<DeprecatedCSSOMValue> DeprecatedCSSOMValueCreation<URL>::operator()(CSSValuePool& pool, const Style::ComputedStyle& style, CSSStyleDeclaration& owner, const URL& value)
{
    return CSS::createDeprecatedCSSOMValue(pool, owner, toCSS(value, style));
}

auto CSSValueConversion<URL>::operator()(BuilderState& state, const CSSValue& value) -> URL
{
    if (RefPtr url = requiredDowncast<CSSURLValue>(state, value))
        return toStyle(url->url(), state);
    return { .resolved = WTF::URL { emptyString() }, .modifiers = { } };
}

// MARK: - Conversion

auto toStyleWithScriptExecutionContext(const CSS::URL& url, const ScriptExecutionContext& context) -> URL
{
    if (url.resolved.isNull()) {
        return {
            .resolved = context.encodingParseURL(url.specified),
            .modifiers = url.modifiers,
        };
    }

    return {
        .resolved = url.resolved,
        .modifiers = url.modifiers,
    };
}

auto ToStyle<CSS::URL>::operator()(const CSS::URL& url, const BuilderState& state) -> URL
{
    return toStyleWithScriptExecutionContext(url, protect(state.document()));
}

auto CSSValueConversion<URL>::operator()(BuilderState& state, const CSSURLValue& value) -> URL
{
    return toStyle(value.url(), state);
}

} // namespace Style
} // namespace WebCore
