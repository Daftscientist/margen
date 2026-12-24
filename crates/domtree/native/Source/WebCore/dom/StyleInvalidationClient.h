// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/CSSSelector.h>
#include <WebCore/ContainerNode.h>
#include <initializer_list>
#include <utility>
#include <wtf/Forward.h>

namespace WebCore {

class Element;
class QualifiedName;
class ShadowRoot;
class SpaceSplitString;

namespace Style {
enum class InvalidationScope : uint8_t;
}

// G3 D6: the style layer's side of the DOM's RAII invalidation scopes (dom/StyleChangeInvalidation.h).
// begin*() runs the "before the change" half of today's Style::*ChangeInvalidation constructor and returns a
// token; end(token) runs the destructor half. Tokens may end in any order (scopes live in Vectors and
// optionals). Token 0 means there is nothing to do at end(). The callers check
// Element::needsStyleInvalidation() inline before calling begin*(), as the style classes do today.
// Each begin*() has the arguments of the Style:: constructor it replaces.
class StyleInvalidationClient {
public:
    using Token = uint32_t;

    // Style::PseudoClassChangeInvalidation's four constructors.
    virtual Token beginPseudoClassChange(Element&, CSSSelector::PseudoClass, bool value, Style::InvalidationScope) = 0;
    virtual Token beginPseudoClassChangeAnyValue(Element&, CSSSelector::PseudoClass) = 0;
    virtual Token beginPseudoClassChanges(Element&, std::initializer_list<std::pair<CSSSelector::PseudoClass, bool>>) = 0;
    virtual Token beginPseudoClassChangesAnyValue(Element&, std::initializer_list<CSSSelector::PseudoClass>) = 0;

    // A pseudo-class of a connected element changes (checked, focused, valid, ...) in a document that is not rendered. When the
    // scope ends, the styles computed on demand for that document are dropped. 0 when no such styles are kept.
    virtual Token beginPseudoClassChangeWithoutRenderTree(Element&) = 0;

    virtual Token beginAttributeChange(Ref<Element>&&, const QualifiedName&, const AtomString& oldValue, const AtomString& newValue) = 0;
    virtual Token beginClassChange(Ref<Element>&&, const SpaceSplitString& oldClasses, const SpaceSplitString& newClasses) = 0;
    virtual Token beginIdChange(Ref<Element>&&, const AtomString& oldId, const AtomString& newId) = 0;
    virtual Token beginChildChange(ContainerNode&, const ContainerNode::ChildChange&) = 0;

    // Style::ChildChangeInvalidation::invalidateAfterFinishedParsingChildren().
    virtual void invalidateAfterFinishedParsingChildren(Element&) = 0;

    // P0b (N1): Style::Invalidator::invalidateShadowParts(), run when an element's exportparts attribute changes.
    virtual void invalidateShadowParts(ShadowRoot&) = 0;

    virtual void end(Token) = 0;

protected:
    ~StyleInvalidationClient() = default;
};

} // namespace WebCore
