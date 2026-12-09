/*
 * Copyright (C) 2022 Igalia S.L.
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "ComputedStylePropertyMapReadOnly.h"

#include "CSSComputedStyleDeclaration.h"
#include "CSSPropertyParser.h"
#include "CSSSerializationContext.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "Document.h"
#include "Element.h"
#include "NodeDocument.h"
#include "StylePropertyShorthand.h"
#include <ranges>
#include <wtf/KeyValuePair.h>

namespace WebCore {

Ref<ComputedStylePropertyMapReadOnly> ComputedStylePropertyMapReadOnly::create(Element& element)
{
    return adoptRef(*new ComputedStylePropertyMapReadOnly(element));
}

ComputedStylePropertyMapReadOnly::ComputedStylePropertyMapReadOnly(Element& element)
    : m_element(element)
{
}

// The Style::Extractor of every read below is constructed over the element alone: the visited-style flag is off and there is no pseudo-element.
static DOMStyleLayer::ComputedStyleTarget computedTarget(Element& element)
{
    static const std::optional<Style::PseudoElementIdentifier> noPseudoElement;
    return { element, false, noPseudoElement };
}

RefPtr<CSSValue> ComputedStylePropertyMapReadOnly::propertyValue(CSSPropertyID propertyID) const
{
    return DOMLayerRegistry::style().computedPropertyValue(computedTarget(*m_element.get()), propertyID, DOMStyleLayer::ComputedStyleLayout::Yes, DOMStyleLayer::ComputedStyleValueType::Computed);
}

String ComputedStylePropertyMapReadOnly::shorthandPropertySerialization(CSSPropertyID propertyID) const
{
    return DOMLayerRegistry::style().computedPropertyValueSerialization(computedTarget(*m_element.get()), propertyID, CSS::defaultSerializationContext(), DOMStyleLayer::ComputedStyleLayout::Yes, DOMStyleLayer::ComputedStyleValueType::Computed);
}

RefPtr<CSSValue> ComputedStylePropertyMapReadOnly::customPropertyValue(const AtomString& property) const
{
    return DOMLayerRegistry::style().computedCustomPropertyValue(computedTarget(*m_element.get()), property);
}

unsigned ComputedStylePropertyMapReadOnly::size() const
{
    // https://drafts.css-houdini.org/css-typed-om-1/#dom-stylepropertymapreadonly-size
    RefPtr element = m_element.get();
    if (!element)
        return 0;

    // Updates style first; the exposed properties are counted only for an element with a computed style.
    auto customPropertyCount = DOMLayerRegistry::style().computedCustomPropertyCount(*element, std::nullopt);
    if (!element->computedStyle())
        return 0;

    return protect(element->document())->exposedComputedCSSPropertyIDs().size() + customPropertyCount;
}

Vector<StylePropertyMapReadOnly::StylePropertyMapEntry> ComputedStylePropertyMapReadOnly::entries(ScriptExecutionContext*) const
{
    RefPtr element = m_element.get();
    if (!element)
        return { };

    // https://drafts.css-houdini.org/css-typed-om-1/#the-stylepropertymap
    Vector<StylePropertyMapReadOnly::StylePropertyMapEntry> values;

    // The custom properties of the computed style (the style is updated first so that the counts are correct); none without a style.
    auto customProperties = DOMLayerRegistry::style().computedCustomPropertyEntries(*element);
    if (!customProperties)
        return values;

    Ref document = element->document();
    const auto& exposedComputedCSSPropertyIDs = document->exposedComputedCSSPropertyIDs();
    values.reserveInitialCapacity(exposedComputedCSSPropertyIDs.size() + customProperties->size());

    auto target = computedTarget(*element);
    values.appendContainerWithMapping(exposedComputedCSSPropertyIDs, [&](auto propertyID) {
        auto value = DOMLayerRegistry::style().computedPropertyValue(target, propertyID, DOMStyleLayer::ComputedStyleLayout::No, DOMStyleLayer::ComputedStyleValueType::Computed);
        return makeKeyValuePair(
            nameString(propertyID),
            StylePropertyMapReadOnly::reifyValueToVector(
                document,
                WTF::move(value),
                propertyID
            )
        );
    });

    for (auto& custom : *customProperties) {
        values.append(
            makeKeyValuePair(
                custom.key,
                StylePropertyMapReadOnly::reifyValueToVector(
                    document,
                    DOMLayerRegistry::style().computedCustomPropertyValue(target, custom.name),
                    custom.name
                )
            )
        );
    }

    std::ranges::sort(values, [](const auto& a, const auto& b) {
        const auto& nameA = a.key;
        const auto& nameB = b.key;
        if (nameA.startsWith("--"_s))
            return nameB.startsWith("--"_s) && codePointCompareLessThan(nameA, nameB);

        if (nameA.startsWith('-'))
            return nameB.startsWith("--"_s) || (nameB.startsWith('-') && codePointCompareLessThan(nameA, nameB));

        return nameB.startsWith('-') || codePointCompareLessThan(nameA, nameB);
    });

    return values;
}

} // namespace WebCore
