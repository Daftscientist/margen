// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"

#include "ResolvedStyle.h"
#include "SVGElement.h"
#include "StyleResolver.h"

namespace WebCore {
namespace Style {

// G3 C3 (custom style bodies move to the style layer): SVGElement::resolveCustomStyle, unchanged, as the entry of the
// custom-style table keyed by CustomStyleKind::SVGElement (StyleCustomStyleResolvers.cpp).
std::optional<UnadjustedStyle> resolveSVGElementStyle(Element& element, const ResolutionContext& resolutionContext, const ComputedStyle*)
{
    Ref svgElement = downcast<SVGElement>(element);
    // If the element is in a <use> tree we get the style from the definition tree.
    if (RefPtr styleElement = svgElement->correspondingElement()) {
        auto styleElementResolutionContext = resolutionContext;
        // Can't use the state since we are going to another part of the tree.
        styleElementResolutionContext.selectorMatchingState = nullptr;
        styleElementResolutionContext.isSVGUseTreeRoot = true;
        return styleElement->resolveStyle(styleElementResolutionContext);
    }

    return svgElement->resolveStyle(resolutionContext);
}

} // namespace Style
} // namespace WebCore
