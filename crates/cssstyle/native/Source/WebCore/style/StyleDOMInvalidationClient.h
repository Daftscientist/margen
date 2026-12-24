// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/StyleInvalidationClient.h>
#include <memory>
#include <wtf/Vector.h>

namespace WebCore {

class StyleInvalidationSlot;

// G3 D6: the style layer's side of the DOM's RAII invalidation scopes (dom/StyleChangeInvalidation.h).
// begin*() constructs today's Style::*ChangeInvalidation object, unchanged, inside a pooled slot (its constructor
// runs the "before the change" half) and returns the slot's token; end(token) destroys it (its destructor runs the
// "after the change" half). The Style:: classes stay as they are and keep serving style-internal callers.
//
// Scopes end in any order (DOM scopes live in Vectors and optionals), so the pool is a free list, not a stack.
// Slots are allocated once and reused, so a scope allocates nothing after warm-up, and a slot never moves while
// its object is alive: the Style:: objects are neither copyable nor movable and hold references to their arguments.
// begin*() and end() may re-enter (invalidation can start or end other scopes): a slot is taken from the free list
// before its object is constructed and returned only after its object is destroyed.
class StyleDOMInvalidationClient final : public StyleInvalidationClient {
public:
    static StyleDOMInvalidationClient& singleton();

    Token beginPseudoClassChange(Element&, CSSSelector::PseudoClass, bool value, Style::InvalidationScope) final;
    Token beginPseudoClassChangeAnyValue(Element&, CSSSelector::PseudoClass) final;
    Token beginPseudoClassChanges(Element&, std::initializer_list<std::pair<CSSSelector::PseudoClass, bool>>) final;
    Token beginPseudoClassChangesAnyValue(Element&, std::initializer_list<CSSSelector::PseudoClass>) final;
    Token beginPseudoClassChangeWithoutRenderTree(Element&) final;
    Token beginAttributeChange(Ref<Element>&&, const QualifiedName&, const AtomString& oldValue, const AtomString& newValue) final;
    Token beginClassChange(Ref<Element>&&, const SpaceSplitString& oldClasses, const SpaceSplitString& newClasses) final;
    Token beginIdChange(Ref<Element>&&, const AtomString& oldId, const AtomString& newId) final;
    Token beginChildChange(ContainerNode&, const ContainerNode::ChildChange&) final;
    void invalidateAfterFinishedParsingChildren(Element&) final;
    void invalidateShadowParts(ShadowRoot&) final;
    void end(Token) final;

    StyleDOMInvalidationClient(); // public for NeverDestroyed; use singleton()
    ~StyleDOMInvalidationClient();

private:
    // Takes a free slot (allocating one only when none is free) and returns its token (index + 1).
    Token takeSlot();
    StyleInvalidationSlot& slot(Token);

    Vector<std::unique_ptr<StyleInvalidationSlot>> m_slots;
    Vector<Token> m_freeTokens;
};

} // namespace WebCore
