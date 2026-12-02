// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"

#include "ResolvedStyle.h"
#include "SVGElement.h"
#include "StyleResolver.h"

namespace WebCore {

// G3 C3 (custom style bodies move to the style layer): SVGElement::resolveCustomStyle, unchanged. The
// declaration stays on SVGElement as the Element::resolveCustomStyle override until IS's table keyed by
// Element::customStyleKind() replaces the virtual.
std::optional<Style::UnadjustedStyle> SVGElement::resolveCustomStyle(const Style::ResolutionContext& resolutionContext, const Style::ComputedStyle*)
{
    // If the element is in a <use> tree we get the style from the definition tree.
    if (RefPtr styleElement = this->correspondingElement()) {
        auto styleElementResolutionContext = resolutionContext;
        // Can't use the state since we are going to another part of the tree.
        styleElementResolutionContext.selectorMatchingState = nullptr;
        styleElementResolutionContext.isSVGUseTreeRoot = true;
        return styleElement->resolveStyle(styleElementResolutionContext);
    }

    return resolveStyle(resolutionContext);
}

} // namespace WebCore
