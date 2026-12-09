// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleCustomStyleResolvers.h"

#include "Element.h"
#include "StyleCustomStyleResolvers+TextControls.h"
#include "ResolvedStyle.h"
#include "StyleResolver.h"

namespace WebCore {
namespace Style {

// The bodies that moved, each defined in its package's style/StyleCustomStyleResolvers+<Group>.cpp.
std::optional<UnadjustedStyle> resolveSelectFallbackButtonElementStyle(Element&, const ResolutionContext&, const ComputedStyle* shadowHostStyle); // H2, +FormControls
std::optional<UnadjustedStyle> resolveSVGElementStyle(Element&, const ResolutionContext&, const ComputedStyle* shadowHostStyle); // SV, +SVG

CustomStyleResolver customStyleResolver(CustomStyleKind kind)
{
    switch (kind) {
    // One line per kind whose body has moved to the style layer, added by the element's package (H1, H2, SV):
    // case CustomStyleKind::<Kind>: return resolve<Kind>Style;
    // H1 (style/StyleCustomStyleResolvers+TextControls.cpp):
    case CustomStyleKind::DataListButtonElement: return resolveDataListButtonElementStyle;
    case CustomStyleKind::DateTimeFieldElement: return resolveDateTimeFieldElementStyle;
    case CustomStyleKind::SearchFieldCancelButtonElement: return resolveSearchFieldCancelButtonElementStyle;
    case CustomStyleKind::SearchFieldResultsButtonElement: return resolveSearchFieldResultsButtonElementStyle;
    case CustomStyleKind::SliderThumbElement: return resolveSliderThumbElementStyle;
    case CustomStyleKind::TextControlInnerContainer: return resolveTextControlInnerContainerStyle;
    case CustomStyleKind::TextControlInnerElement: return resolveTextControlInnerElementStyle;
    case CustomStyleKind::TextControlInnerTextElement: return resolveTextControlInnerTextElementStyle;
    case CustomStyleKind::TextControlPlaceholderElement: return resolveTextControlPlaceholderElementStyle;
    // H2:
    case CustomStyleKind::SelectFallbackButtonElement:
        return resolveSelectFallbackButtonElementStyle;
    // SV (style/StyleCustomStyleResolvers+SVG.cpp):
    case CustomStyleKind::SVGElement:
        return resolveSVGElementStyle;
    case CustomStyleKind::None:
    default:
        break;
    }
    return nullptr;
}

std::optional<UnadjustedStyle> resolveCustomStyle(CustomStyleKind kind, Element& element, const ResolutionContext& resolutionContext, const ComputedStyle* shadowHostStyle)
{
    if (auto resolver = customStyleResolver(kind))
        return resolver(element, resolutionContext, shadowHostStyle);
    // Kind None: the element has no custom style (what the removed Element::resolveCustomStyle default answered).
    return std::nullopt;
}

} // namespace Style
} // namespace WebCore
