// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <wtf/Vector.h>

namespace WebCore {

class Element;

// G3 D3 (O4): what selector matching reports about the elements it looked at (was Style::Relation, StyleRelations.h). The
// style layer commits them to the computed style; querySelector ignores them.
struct SelectorRelation {
    enum Type {
        AffectedByEmpty,
        AffectedByPreviousSibling,
        DescendantsAffectedByPreviousSibling,
        // For AffectsNextSibling 'value' tells how many element siblings to mark starting with 'element'.
        AffectsNextSibling,
        ChildrenAffectedByForwardPositionalRules,
        DescendantsAffectedByForwardPositionalRules,
        ChildrenAffectedByBackwardPositionalRules,
        DescendantsAffectedByBackwardPositionalRules,
        ChildrenAffectedByFirstChildRules,
        ChildrenAffectedByLastChildRules,
        FirstChild,
        LastChild,
        NthChildIndex,
        AffectedByHasWithBackwardSiblingRelationship,
        AffectedByHasWithForwardSiblingRelationship,
        AffectedByHasWithAdjacentSiblingRelationship,
    };
    const Element* element;
    Type type;
    unsigned value;

    SelectorRelation(const Element& element, Type type, unsigned value = 1)
        : element(&element)
        , type(type)
        , value(value)
    { }
};

using SelectorRelations = Vector<SelectorRelation, 8>;

} // namespace WebCore
