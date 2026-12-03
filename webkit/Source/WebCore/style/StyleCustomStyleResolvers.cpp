// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleCustomStyleResolvers.h"

#include "Element.h"
#include "ResolvedStyle.h"
#include "StyleResolver.h"

namespace WebCore {
namespace Style {

// The bodies that moved, each defined in its package's style/StyleCustomStyleResolvers+<Group>.cpp.
std::optional<UnadjustedStyle> resolveSelectFallbackButtonElementStyle(Element&, const ResolutionContext&, const ComputedStyle* shadowHostStyle); // H2, +FormControls

CustomStyleResolver customStyleResolver(CustomStyleKind kind)
{
    switch (kind) {
    // One line per kind whose body has moved to the style layer, added by the element's package (H1, H2, SV):
    // case CustomStyleKind::<Kind>: return resolve<Kind>Style;
    case CustomStyleKind::SelectFallbackButtonElement:
        return resolveSelectFallbackButtonElementStyle;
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
    // Transitional (D15): the kind's body is still the element's virtual. Z removes this path.
    return element.resolveCustomStyle(resolutionContext, shadowHostStyle);
}

} // namespace Style
} // namespace WebCore
