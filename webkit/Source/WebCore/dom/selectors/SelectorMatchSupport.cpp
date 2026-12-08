// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "SelectorMatchSupport.h"

#include "Element.h"
#include "HTMLSlotElement.h"

namespace WebCore {

static bool NODELETE isSiblingOrSubject(SelectorMatchRelation relation)
{
    switch (relation) {
    case SelectorMatchRelation::Subject:
    case SelectorMatchRelation::IndirectSibling:
    case SelectorMatchRelation::DirectSibling:
    case SelectorMatchRelation::AnySibling:
    case SelectorMatchRelation::Host:
    case SelectorMatchRelation::HostChild:
        return true;
    case SelectorMatchRelation::Parent:
    case SelectorMatchRelation::Ancestor:
    case SelectorMatchRelation::ParentSibling:
    case SelectorMatchRelation::AncestorSibling:
    case SelectorMatchRelation::ParentAnySibling:
    case SelectorMatchRelation::AncestorAnySibling:
        return false;
    }
    ASSERT_NOT_REACHED();
    return false;
}

SelectorMatchRelation computeNextRelation(SelectorMatchRelation relation, CSSSelector::Relation selectorRelation)
{
    if (isSiblingOrSubject(relation)) {
        switch (selectorRelation) {
        case CSSSelector::Relation::Subselector:
            return relation;
        case CSSSelector::Relation::DescendantSpace:
            return SelectorMatchRelation::Ancestor;
        case CSSSelector::Relation::Child:
            return SelectorMatchRelation::Parent;
        case CSSSelector::Relation::IndirectAdjacent:
            if (relation == SelectorMatchRelation::AnySibling)
                return SelectorMatchRelation::AnySibling;
            return SelectorMatchRelation::IndirectSibling;
        case CSSSelector::Relation::DirectAdjacent:
            if (relation == SelectorMatchRelation::AnySibling)
                return SelectorMatchRelation::AnySibling;
            return relation == SelectorMatchRelation::Subject ? SelectorMatchRelation::DirectSibling : SelectorMatchRelation::IndirectSibling;
        case CSSSelector::Relation::ShadowDescendant:
        case CSSSelector::Relation::ShadowPartDescendant:
            return SelectorMatchRelation::Host;
        case CSSSelector::Relation::ShadowSlotted:
            return SelectorMatchRelation::HostChild;
        };
    }
    switch (selectorRelation) {
    case CSSSelector::Relation::Subselector:
        return relation;
    case CSSSelector::Relation::DescendantSpace:
    case CSSSelector::Relation::Child:
        return SelectorMatchRelation::Ancestor;
    case CSSSelector::Relation::IndirectAdjacent:
    case CSSSelector::Relation::DirectAdjacent:
        return relation == SelectorMatchRelation::Parent ? SelectorMatchRelation::ParentSibling : SelectorMatchRelation::AncestorSibling;
    case CSSSelector::Relation::ShadowDescendant:
    case CSSSelector::Relation::ShadowPartDescendant:
        return SelectorMatchRelation::Host;
    case CSSSelector::Relation::ShadowSlotted:
        return SelectorMatchRelation::HostChild;
    };
    ASSERT_NOT_REACHED();
    return relation;
};

static HasArgumentRelation toHasRelation(SelectorMatchRelation relation)
{
    switch (relation) {
    case SelectorMatchRelation::Parent:
        return HasArgumentRelation::Child;
    case SelectorMatchRelation::Ancestor:
        return HasArgumentRelation::Descendant;
    case SelectorMatchRelation::DirectSibling:
        return HasArgumentRelation::DirectSibling;
    case SelectorMatchRelation::IndirectSibling:
    case SelectorMatchRelation::AnySibling:
        return HasArgumentRelation::IndirectSibling;
    case SelectorMatchRelation::ParentSibling:
        return HasArgumentRelation::SiblingChild;
    case SelectorMatchRelation::AncestorSibling:
    case SelectorMatchRelation::ParentAnySibling:
    case SelectorMatchRelation::AncestorAnySibling:
        return HasArgumentRelation::SiblingDescendant;
    case SelectorMatchRelation::Subject:
    case SelectorMatchRelation::Host:
    case SelectorMatchRelation::HostChild:
        ASSERT_NOT_REACHED();
        return HasArgumentRelation::Child;
    }
    ASSERT_NOT_REACHED();
    return HasArgumentRelation::Child;
}

HasArgumentRelation computeHasArgumentRelation(const CSSSelector& hasSelector)
{
    auto relation = SelectorMatchRelation::Subject;
    for (auto* simpleSelector = &hasSelector; simpleSelector->precedingInComplexSelector(); simpleSelector = simpleSelector->precedingInComplexSelector())
        relation = computeNextRelation(relation, simpleSelector->relation());
    return toHasRelation(relation);
}

RefPtr<HTMLSlotElement> assignedSlotForScopeOrdinal(const Element& element, ScopeOrdinal scopeOrdinal)
{
    ASSERT(scopeOrdinal >= ScopeOrdinal::FirstSlot);
    auto* slot = element.assignedSlot();
    for (auto scopeDepth = ScopeOrdinal::FirstSlot; slot && scopeDepth != scopeOrdinal; ++scopeDepth)
        slot = slot->assignedSlot();
    return slot;
}

RefPtr<Element> hostForScopeOrdinal(const Element& element, ScopeOrdinal scopeOrdinal)
{
    ASSERT(scopeOrdinal <= ScopeOrdinal::ContainingHost);
    auto* host = element.shadowHost();
    for (auto scopeDepth = ScopeOrdinal::ContainingHost; host && scopeDepth != scopeOrdinal; --scopeDepth)
        host = host->shadowHost();
    return host;
}

} // namespace WebCore
