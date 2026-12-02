// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"

#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "NodeDocument.h"
#include "ResolvedStyle.h"
#include "ShadowRoot.h"
#include "StyleDocumentScope.h"
#include "StyleResolver.h"
#include "StyleScope.h"

namespace WebCore {

// G3 N1 (C3): the style-resolver members of Element, defined in the style layer. dom/Element.cpp does not call them (the
// style layer and the custom-style table do), so Element.cpp includes no style header for them. Bodies unchanged.

Style::Resolver& Element::styleResolver()
{
    if (RefPtr shadowRoot = containingShadowRoot())
        return shadowRoot->styleScope().resolver();

    return document().styleScope().resolver();
}

Style::UnadjustedStyle Element::resolveStyle(const Style::ResolutionContext& resolutionContext)
{
    return styleResolver().unadjustedStyleForElement(*this, resolutionContext);
}

// Transitional (D15): the default of Element::resolveCustomStyle stays a virtual until H1, H2 and SV move their overrides into
// the custom-style table (style/StyleCustomStyleResolvers.cpp) and Z removes the virtual. It is defined here because
// std::optional<Style::UnadjustedStyle> needs the complete style type.
std::optional<Style::UnadjustedStyle> Element::resolveCustomStyle(const Style::ResolutionContext&, const Style::ComputedStyle*)
{
    ASSERT(hasCustomStyleResolveCallbacks());
    return std::nullopt;
}

} // namespace WebCore
