// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "StyleCustomStyleResolvers.h"

namespace WebCore {

class HTMLTextFormControlElement;

namespace Style {

// G3 C3 (H1): the custom-style bodies of the text controls' shadow parts, the slider thumb, the data list button and the
// date-time fields (CustomStyleKind::TextControlInnerContainer, TextControlInnerElement, TextControlInnerTextElement,
// TextControlPlaceholderElement, SearchFieldResultsButtonElement, SearchFieldCancelButtonElement, SliderThumbElement,
// DataListButtonElement, DateTimeFieldElement). Registered in StyleCustomStyleResolvers.cpp.
std::optional<UnadjustedStyle> resolveTextControlInnerContainerStyle(Element&, const ResolutionContext&, const ComputedStyle* shadowHostStyle);
std::optional<UnadjustedStyle> resolveTextControlInnerElementStyle(Element&, const ResolutionContext&, const ComputedStyle* shadowHostStyle);
std::optional<UnadjustedStyle> resolveTextControlInnerTextElementStyle(Element&, const ResolutionContext&, const ComputedStyle* shadowHostStyle);
std::optional<UnadjustedStyle> resolveTextControlPlaceholderElementStyle(Element&, const ResolutionContext&, const ComputedStyle* shadowHostStyle);
std::optional<UnadjustedStyle> resolveSearchFieldResultsButtonElementStyle(Element&, const ResolutionContext&, const ComputedStyle* shadowHostStyle);
std::optional<UnadjustedStyle> resolveSearchFieldCancelButtonElementStyle(Element&, const ResolutionContext&, const ComputedStyle* shadowHostStyle);
std::optional<UnadjustedStyle> resolveSliderThumbElementStyle(Element&, const ResolutionContext&, const ComputedStyle* shadowHostStyle);
std::optional<UnadjustedStyle> resolveDataListButtonElementStyle(Element&, const ResolutionContext&, const ComputedStyle* shadowHostStyle);
std::optional<UnadjustedStyle> resolveDateTimeFieldElementStyle(Element&, const ResolutionContext&, const ComputedStyle* shadowHostStyle);

// The style of the inner text block of an input or a textarea given the style of the control: what the virtual
// HTMLTextFormControlElement::createInnerTextStyle returned. Callers: the inner text's custom style above and
// RenderTextControl (its style-difference check).
ComputedStyle createTextControlInnerTextStyle(const HTMLTextFormControlElement&, const ComputedStyle& controlStyle);

} // namespace Style
} // namespace WebCore
