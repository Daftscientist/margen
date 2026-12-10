// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <cstdint>

namespace WebCore {

// G3 C3: one enumerator per element class that overrides Element::resolveCustomStyle today (10 html/shadow,
// 1 svg), plus None (Element's own body, which returns no style). Element::customStyleKind() (N1) returns it;
// the style layer's custom-style table (style/StyleCustomStyleResolvers.cpp) is keyed by it.
enum class CustomStyleKind : uint8_t {
    None,
    // html/shadow
    DataListButtonElement,
    DateTimeFieldElement,
    SearchFieldCancelButtonElement,
    SearchFieldResultsButtonElement,
    SelectFallbackButtonElement,
    SliderThumbElement,
    TextControlInnerContainer,
    TextControlInnerElement,
    TextControlInnerTextElement,
    TextControlPlaceholderElement,
    // svg
    SVGElement,
};

} // namespace WebCore
