// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/CSSSelector.h>
#include <WebCore/StyleScopeOrdinal.h>
#include <wtf/Forward.h>
#include <wtf/RefPtr.h>

namespace WebCore {

class Element;
class HTMLSlotElement;

// G3 D3 (O4): the relation algebra that :has() matching and the style layer's invalidation features share. Where an element
// whose change is matched by a simple selector sits relative to the subject (was Style::MatchElement::Relation, in the
// examples '.changed' is the simple selector that is classified).
enum class SelectorMatchRelation : uint8_t {
    Subject, // .changed
    Parent, // .changed > .subject
    Ancestor, // .changed .subject
    DirectSibling, // .changed + .subject
    IndirectSibling, // .changed ~ .subject
    AnySibling, // :nth-last-child(even of .changed)
    ParentSibling, // .changed ~ .a > .subject
    AncestorSibling, // .changed ~ .a .subject
    ParentAnySibling, // :nth-last-child(even of .changed) > .subject
    AncestorAnySibling, // :nth-last-child(even of .changed) .subject
    Host, // :host(.changed) .subject
    HostChild // ::slotted(.changed)
};

// Relationship of the :has() argument subject element to the :has() scope element (was Style::MatchElement::HasRelation).
enum class HasArgumentRelation : uint8_t {
    Child, // :has(> .changed)
    Descendant, // :has(.changed)
    DirectSibling, // :has(+ .changed)
    IndirectSibling, // :has(~ .changed)
    SiblingChild, // :has(~ .a > .changed)
    SiblingDescendant, // :has(~ .a .changed)
    HostDescendant, // :host:has(...) is a shadow host, .changed is anywhere in its shadow tree (covers the Child case too).
};

SelectorMatchRelation computeNextRelation(SelectorMatchRelation, CSSSelector::Relation);
HasArgumentRelation computeHasArgumentRelation(const CSSSelector& hasSelector);

// The slot that an element is assigned to / the shadow host at the given scope ordinal (was Style::assignedSlotForScopeOrdinal
// and Style::hostForScopeOrdinal, StyleScope.h).
RefPtr<HTMLSlotElement> assignedSlotForScopeOrdinal(const Element&, ScopeOrdinal);
RefPtr<Element> hostForScopeOrdinal(const Element&, ScopeOrdinal);

} // namespace WebCore
