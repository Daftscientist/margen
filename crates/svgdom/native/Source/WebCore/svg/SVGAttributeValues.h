// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors
#pragma once

#include "SVGParserUtilities.h"
#include "SVGPropertyTraits.h"
#include <utility>
#include <wtf/text/AtomString.h>

namespace WebCore {

class SVGElement;

// What the value of an attribute means to the object that reflects it. An attribute that is removed, or whose value does
// not match its grammar, has its initial value; the attribute itself keeps what the author wrote (SVG 2, "Types",
// https://svgwg.org/svg2-draft/types.html#InvalidValues).

inline float numberOrInitialValue(const AtomString& value, float initialValue)
{
    auto text = StringView(value).trim(isASCIIWhitespace<char16_t>);
    return parseNumber(text, SuffixSkippingPolicy::DontSkip).value_or(initialValue);
}

// One number for both, or two. A pair with one wrong number is wrong as a whole.
inline std::pair<float, float> numberPairOrInitialValue(const AtomString& value, float initialValue)
{
    auto text = StringView(value).trim(isASCIIWhitespace<char16_t>);
    return parseNumberOptionalNumber(text).value_or(std::pair { initialValue, initialValue });
}

// The keyword's value. The value 0 of every SVG enumeration means "unknown".
template<typename Enumeration> Enumeration keywordOrInitialValue(SVGElement& element, const AtomString& value, Enumeration initialValue)
{
    auto keyword = SVGPropertyTraits<Enumeration>::fromString(element, value);
    return std::to_underlying(keyword) ? keyword : initialValue;
}

} // namespace WebCore
