// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "HasSelectorFilter.h"
#include "SelectorFilter.h"
#include <wtf/HashMap.h>
#include <memory>

namespace WebCore {

class CSSSelector;
class Element;

using HasPseudoClassCacheKey = std::pair<const Element*, const CSSSelector*>;
using HasPseudoClassFilterKey = std::pair<const Element*, uint8_t>;

enum class HasPseudoClassMatch : uint8_t { None, Matches, Fails, FailsSubtree };

// G3 D3 (O4): the cross-element state that selector matching shares between the elements of one pass: the ancestor filter
// and the :has() caches. Style::SelectorMatchingState derives from it and adds the container query state; querySelector
// uses it as it is.
struct SelectorMatchCaches {
    SelectorFilter selectorFilter;

    HashMap<HasPseudoClassCacheKey, HasPseudoClassMatch> hasPseudoClassMatchCache;
    HashMap<HasPseudoClassFilterKey, std::unique_ptr<HasSelectorFilter>> hasPseudoClassSelectorFilters;
};

inline HasPseudoClassCacheKey makeHasPseudoClassCacheKey(const Element& element, const CSSSelector& selector)
{
    return { &element, &selector };
}

inline HasPseudoClassFilterKey makeHasPseudoClassFilterKey(const Element& element, HasSelectorFilter::Type type)
{
    return { &element, static_cast<uint8_t>(type) };
}

} // namespace WebCore
