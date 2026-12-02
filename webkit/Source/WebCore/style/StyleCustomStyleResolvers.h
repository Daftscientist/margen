// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/CustomStyleKind.h>
#include <optional>

namespace WebCore {

class Element;

namespace Style {

class ComputedStyle;
struct ResolutionContext;
struct UnadjustedStyle;

// G3 C3: the custom-style bodies of the elements that override Element::resolveCustomStyle today, as a style-layer
// table keyed by the dom enum CustomStyleKind (Element::customStyleKind(), N1). An element package moves its
// element's body into its own TU (style/StyleCustomStyleResolvers+<Group>.cpp: H1 text controls, H2 form controls,
// SV the SVG element) as a function of this type and registers it with one line in StyleCustomStyleResolvers.cpp.
using CustomStyleResolver = std::optional<UnadjustedStyle> (*)(Element&, const ResolutionContext&, const ComputedStyle* shadowHostStyle);

// The registered body for the kind, or null when the kind's body has not moved to the style layer yet.
CustomStyleResolver customStyleResolver(CustomStyleKind);

// Resolves the custom style of an element of the given kind: the registered body, or (transitional, design D15)
// the element's Element::resolveCustomStyle virtual while its body has not moved. Same arguments and result as
// the virtual; callers keep checking Element::hasCustomStyleResolveCallbacks() first, as StyleTreeResolver does.
std::optional<UnadjustedStyle> resolveCustomStyle(CustomStyleKind, Element&, const ResolutionContext&, const ComputedStyle* shadowHostStyle);

} // namespace Style
} // namespace WebCore
