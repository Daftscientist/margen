// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "StyleChangeInvalidation.h"

#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"

namespace WebCore {

StyleInvalidationClient& StyleChangeInvalidationScope::client()
{
    return DOMLayerRegistry::style().invalidation();
}

void StyleChangeInvalidationScope::end(Token token)
{
    client().end(token);
}

auto PseudoClassChangeInvalidation::begin(Element& element, CSSSelector::PseudoClass pseudoClass, bool value, Style::InvalidationScope invalidationScope) -> Token
{
    return client().beginPseudoClassChange(element, pseudoClass, value, invalidationScope);
}

auto PseudoClassChangeInvalidation::beginAnyValue(Element& element, CSSSelector::PseudoClass pseudoClass) -> Token
{
    return client().beginPseudoClassChangeAnyValue(element, pseudoClass);
}

auto PseudoClassChangeInvalidation::begin(Element& element, std::initializer_list<std::pair<CSSSelector::PseudoClass, bool>> pseudoClasses) -> Token
{
    return client().beginPseudoClassChanges(element, pseudoClasses);
}

auto PseudoClassChangeInvalidation::beginAnyValue(Element& element, std::initializer_list<CSSSelector::PseudoClass> pseudoClasses) -> Token
{
    return client().beginPseudoClassChangesAnyValue(element, pseudoClasses);
}

auto PseudoClassChangeInvalidation::beginWithoutRenderTree(Element& element) -> Token
{
    return client().beginPseudoClassChangeWithoutRenderTree(element);
}

auto AttributeChangeInvalidation::begin(Ref<Element>&& element, const QualifiedName& attributeName, const AtomString& oldValue, const AtomString& newValue) -> Token
{
    return client().beginAttributeChange(WTF::move(element), attributeName, oldValue, newValue);
}

auto ClassChangeInvalidation::begin(Ref<Element>&& element, const SpaceSplitString& oldClasses, const SpaceSplitString& newClasses) -> Token
{
    return client().beginClassChange(WTF::move(element), oldClasses, newClasses);
}

auto IdChangeInvalidation::begin(Ref<Element>&& element, const AtomString& oldId, const AtomString& newId) -> Token
{
    return client().beginIdChange(WTF::move(element), oldId, newId);
}

auto ChildChangeInvalidation::begin(ContainerNode& container, const ContainerNode::ChildChange& childChange) -> Token
{
    return client().beginChildChange(container, childChange);
}

void ChildChangeInvalidation::invalidateAfterFinishedParsingChildren(Element& element)
{
    client().invalidateAfterFinishedParsingChildren(element);
}

void invalidateShadowParts(ShadowRoot& shadowRoot)
{
    DOMLayerRegistry::style().invalidation().invalidateShadowParts(shadowRoot);
}

} // namespace WebCore
