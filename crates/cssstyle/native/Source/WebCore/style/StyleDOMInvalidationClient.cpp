// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "StyleDOMInvalidationClient.h"

#include "AttributeChangeInvalidation.h"
#include "ChildChangeInvalidation.h"
#include "ClassChangeInvalidation.h"
#include "ElementInlines.h"
#include "IdChangeInvalidation.h"
#include "PseudoClassChangeInvalidation.h"
#include "RendererFreeDocumentUpdateDriver.h"
#include "StyleDocumentScope.h"
#include "StyleInvalidator.h"
#include <variant>
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

// A state of an element changes in a document that no render tree can exist for. Such a document keeps the styles it computed
// until its tree version, an inline style or a style sheet changes; a state (:checked, :focus) is none of these.
class RendererFreeStateChange {
    WTF_MAKE_NONCOPYABLE(RendererFreeStateChange);
public:
    explicit RendererFreeStateChange(Document& document)
        : m_document(document)
    {
    }
    ~RendererFreeStateChange() { Style::documentScope(m_document.get()).discardRendererFreeComputedStyles(); }

private:
    const Ref<Document> m_document;
};

// One pooled scope: empty (std::monostate) or one of today's style invalidation objects, constructed in place, or the
// change of a state in a document without a render tree.
class StyleInvalidationSlot {
    WTF_MAKE_TZONE_ALLOCATED(StyleInvalidationSlot);
public:
    std::variant<std::monostate,
        Style::PseudoClassChangeInvalidation,
        Style::AttributeChangeInvalidation,
        Style::ClassChangeInvalidation,
        Style::IdChangeInvalidation,
        Style::ChildChangeInvalidation,
        RendererFreeStateChange> invalidation;
};

WTF_MAKE_TZONE_ALLOCATED_IMPL(StyleInvalidationSlot);

StyleDOMInvalidationClient& StyleDOMInvalidationClient::singleton()
{
    static NeverDestroyed<StyleDOMInvalidationClient> client;
    return client;
}

StyleDOMInvalidationClient::StyleDOMInvalidationClient() = default;
StyleDOMInvalidationClient::~StyleDOMInvalidationClient() = default;

auto StyleDOMInvalidationClient::takeSlot() -> Token
{
    if (!m_freeTokens.isEmpty())
        return m_freeTokens.takeLast();
    m_slots.append(makeUnique<StyleInvalidationSlot>());
    return m_slots.size();
}

StyleInvalidationSlot& StyleDOMInvalidationClient::slot(Token token)
{
    RELEASE_ASSERT(token && token <= m_slots.size());
    return *m_slots[token - 1];
}

auto StyleDOMInvalidationClient::beginPseudoClassChange(Element& element, CSSSelector::PseudoClass pseudoClass, bool value, Style::InvalidationScope invalidationScope) -> Token
{
    auto token = takeSlot();
    slot(token).invalidation.emplace<Style::PseudoClassChangeInvalidation>(element, pseudoClass, value, invalidationScope);
    return token;
}

auto StyleDOMInvalidationClient::beginPseudoClassChangeAnyValue(Element& element, CSSSelector::PseudoClass pseudoClass) -> Token
{
    auto token = takeSlot();
    slot(token).invalidation.emplace<Style::PseudoClassChangeInvalidation>(element, pseudoClass, Style::PseudoClassChangeInvalidation::AnyValue);
    return token;
}

auto StyleDOMInvalidationClient::beginPseudoClassChanges(Element& element, std::initializer_list<std::pair<CSSSelector::PseudoClass, bool>> pseudoClasses) -> Token
{
    auto token = takeSlot();
    slot(token).invalidation.emplace<Style::PseudoClassChangeInvalidation>(element, pseudoClasses);
    return token;
}

auto StyleDOMInvalidationClient::beginPseudoClassChangesAnyValue(Element& element, std::initializer_list<CSSSelector::PseudoClass> pseudoClasses) -> Token
{
    auto token = takeSlot();
    slot(token).invalidation.emplace<Style::PseudoClassChangeInvalidation>(element, pseudoClasses, Style::PseudoClassChangeInvalidation::AnyValue);
    return token;
}

auto StyleDOMInvalidationClient::beginPseudoClassChangeWithoutRenderTree(Element& element) -> Token
{
    Ref document = element.document();
    if (!isRendererFree(document))
        return 0;
    auto token = takeSlot();
    slot(token).invalidation.emplace<RendererFreeStateChange>(document);
    return token;
}

auto StyleDOMInvalidationClient::beginAttributeChange(Ref<Element>&& element, const QualifiedName& attributeName, const AtomString& oldValue, const AtomString& newValue) -> Token
{
    auto token = takeSlot();
    slot(token).invalidation.emplace<Style::AttributeChangeInvalidation>(WTF::move(element), attributeName, oldValue, newValue);
    return token;
}

auto StyleDOMInvalidationClient::beginClassChange(Ref<Element>&& element, const SpaceSplitString& oldClasses, const SpaceSplitString& newClasses) -> Token
{
    auto token = takeSlot();
    slot(token).invalidation.emplace<Style::ClassChangeInvalidation>(WTF::move(element), oldClasses, newClasses);
    return token;
}

auto StyleDOMInvalidationClient::beginIdChange(Ref<Element>&& element, const AtomString& oldId, const AtomString& newId) -> Token
{
    auto token = takeSlot();
    slot(token).invalidation.emplace<Style::IdChangeInvalidation>(WTF::move(element), oldId, newId);
    return token;
}

// Style::ChildChangeInvalidation keeps a reference to the ChildChange; the DOM scope's caller keeps the
// ChildChange alive until the scope ends, as it does for the style object today.
auto StyleDOMInvalidationClient::beginChildChange(ContainerNode& container, const ContainerNode::ChildChange& childChange) -> Token
{
    auto token = takeSlot();
    slot(token).invalidation.emplace<Style::ChildChangeInvalidation>(container, childChange);
    return token;
}

void StyleDOMInvalidationClient::invalidateAfterFinishedParsingChildren(Element& element)
{
    Style::ChildChangeInvalidation::invalidateAfterFinishedParsingChildren(element);
}

void StyleDOMInvalidationClient::invalidateShadowParts(ShadowRoot& shadowRoot)
{
    Style::Invalidator::invalidateShadowParts(shadowRoot);
}

void StyleDOMInvalidationClient::end(Token token)
{
    auto& endingSlot = slot(token);
    RELEASE_ASSERT(!std::holds_alternative<std::monostate>(endingSlot.invalidation));
    // Runs the style object's destructor (the "after the change" half).
    endingSlot.invalidation.emplace<std::monostate>();
    m_freeTokens.append(token);
}

} // namespace WebCore
