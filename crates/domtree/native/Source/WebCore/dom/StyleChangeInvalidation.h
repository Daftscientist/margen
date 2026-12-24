// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "StyleInvalidationClient.h"
#include <WebCore/Element.h>
#include <optional>

namespace WebCore {

// G3 D6: DOM-level RAII style invalidation scopes, with the constructors of the style classes they replace
// (Style::PseudoClassChangeInvalidation and siblings). The needsStyleInvalidation() short-circuit stays
// inline; everything else goes to DOMLayerRegistry::style().invalidation() (StyleChangeInvalidation.cpp).
// A pseudo-class change in a document without a render tree has its own path (beginWithoutRenderTree()): there is no style
// recalculation to schedule, but styles computed on demand are out of date, and the tree version does not say so.
// With no style layer registered nothing is invalidated. Lower callers switch from Style::X to X;
// the Style:: classes stay for style-internal callers (D15).
class StyleChangeInvalidationScope {
public:
    using Token = StyleInvalidationClient::Token;

    StyleChangeInvalidationScope(StyleChangeInvalidationScope&& other)
        : m_token(std::exchange(other.m_token, 0))
    {
    }
    StyleChangeInvalidationScope& operator=(StyleChangeInvalidationScope&&) = delete;
    StyleChangeInvalidationScope(const StyleChangeInvalidationScope&) = delete;
    StyleChangeInvalidationScope& operator=(const StyleChangeInvalidationScope&) = delete;

    ~StyleChangeInvalidationScope()
    {
        if (m_token)
            end(m_token);
    }

protected:
    StyleChangeInvalidationScope() = default;

    static StyleInvalidationClient& client();
    static void end(Token);

    Token m_token { 0 };
};

class PseudoClassChangeInvalidation : public StyleChangeInvalidationScope {
public:
    enum AnyValueTag { AnyValue };

    PseudoClassChangeInvalidation(Element& element, CSSSelector::PseudoClass pseudoClass, bool value, Style::InvalidationScope invalidationScope = Style::InvalidationScope::All)
    {
        if (element.needsStyleInvalidation())
            m_token = begin(element, pseudoClass, value, invalidationScope);
        else if (element.isConnected() && !element.inRenderedDocument())
            m_token = beginWithoutRenderTree(element);
    }

    PseudoClassChangeInvalidation(Element& element, CSSSelector::PseudoClass pseudoClass, AnyValueTag)
    {
        if (element.needsStyleInvalidation())
            m_token = beginAnyValue(element, pseudoClass);
        else if (element.isConnected() && !element.inRenderedDocument())
            m_token = beginWithoutRenderTree(element);
    }

    PseudoClassChangeInvalidation(Element& element, std::initializer_list<std::pair<CSSSelector::PseudoClass, bool>> pseudoClasses)
    {
        if (element.needsStyleInvalidation())
            m_token = begin(element, pseudoClasses);
        else if (element.isConnected() && !element.inRenderedDocument())
            m_token = beginWithoutRenderTree(element);
    }

    PseudoClassChangeInvalidation(Element& element, std::initializer_list<CSSSelector::PseudoClass> pseudoClasses, AnyValueTag)
    {
        if (element.needsStyleInvalidation())
            m_token = beginAnyValue(element, pseudoClasses);
        else if (element.isConnected() && !element.inRenderedDocument())
            m_token = beginWithoutRenderTree(element);
    }

private:
    static Token begin(Element&, CSSSelector::PseudoClass, bool value, Style::InvalidationScope);
    static Token beginAnyValue(Element&, CSSSelector::PseudoClass);
    static Token begin(Element&, std::initializer_list<std::pair<CSSSelector::PseudoClass, bool>>);
    static Token beginAnyValue(Element&, std::initializer_list<CSSSelector::PseudoClass>);
    static Token beginWithoutRenderTree(Element&);
};

// As Style::emplace(): std::optional::emplace cannot deduce a braced list of pairs.
inline void emplace(std::optional<PseudoClassChangeInvalidation>& invalidation, Element& element, std::initializer_list<std::pair<CSSSelector::PseudoClass, bool>> pseudoClasses)
{
    invalidation.emplace(element, pseudoClasses);
}

class AttributeChangeInvalidation : public StyleChangeInvalidationScope {
public:
    AttributeChangeInvalidation(Ref<Element>&& element, const QualifiedName& attributeName, const AtomString& oldValue, const AtomString& newValue)
    {
        if (element->needsStyleInvalidation())
            m_token = begin(WTF::move(element), attributeName, oldValue, newValue);
    }

private:
    static Token begin(Ref<Element>&&, const QualifiedName&, const AtomString& oldValue, const AtomString& newValue);
};

class ClassChangeInvalidation : public StyleChangeInvalidationScope {
public:
    ClassChangeInvalidation(Ref<Element>&& element, const SpaceSplitString& oldClasses, const SpaceSplitString& newClasses)
    {
        if (element->needsStyleInvalidation())
            m_token = begin(WTF::move(element), oldClasses, newClasses);
    }

private:
    static Token begin(Ref<Element>&&, const SpaceSplitString& oldClasses, const SpaceSplitString& newClasses);
};

class IdChangeInvalidation : public StyleChangeInvalidationScope {
public:
    IdChangeInvalidation(Ref<Element>&& element, const AtomString& oldId, const AtomString& newId)
    {
        if (element->needsStyleInvalidation())
            m_token = begin(WTF::move(element), oldId, newId);
    }

private:
    static Token begin(Ref<Element>&&, const AtomString& oldId, const AtomString& newId);
};

class ChildChangeInvalidation : public StyleChangeInvalidationScope {
public:
    ChildChangeInvalidation(ContainerNode& container, const ContainerNode::ChildChange& childChange)
    {
        // Same guard as Style::ChildChangeInvalidation: only an element parent that needs invalidation.
        if (auto* element = dynamicDowncast<Element>(container); element && element->needsStyleInvalidation())
            m_token = begin(container, childChange);
    }

    static void invalidateAfterFinishedParsingChildren(Element&);

private:
    static Token begin(ContainerNode&, const ContainerNode::ChildChange&);
};

// P0b (N1): Style::Invalidator::invalidateShadowParts(ShadowRoot&).
void invalidateShadowParts(ShadowRoot&);

} // namespace WebCore
