// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "G4StyleServices.h"

#include "CSSSerializationContext.h"
#include "DeprecatedCSSOMValue.h"
#include "DOMStyleLayer.h"
#include "Document.h"
#include "Element.h"
#include "ElementInlines.h"
#include "MutableStyleProperties.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleCustomProperty.h"
#include "StyleDOMServices.h"
#include "StyleUsedValueExtractor.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore::StyleCompose {

// The computed-value operations of the style layer (getComputedStyle() and computedStyleMap()), installed into it by
// registerComputedStyleServices(). They live here, not in the style layer, because the used-value extractor reads the
// render tree. Bodies moved unchanged from style/StyleDOMServices+ComputedStyle.cpp (G3 Z, P0b): the StyleUsedValueExtractor
// reads and the custom property walks of CSSComputedStyleDeclaration and ComputedStylePropertyMapReadOnly (dom/cssom keeps
// the guards, the sorting and the property-id arithmetic).

namespace {

class ComputedStyleServices final : public StyleComputedValueProvider {
public:
    RefPtr<CSSValue> computedPropertyValue(const ComputedStyleTarget&, CSSPropertyID, ComputedStyleLayout, ComputedStyleValueType) final;
    String computedPropertyValueSerialization(const ComputedStyleTarget&, CSSPropertyID, const CSS::SerializationContext&, ComputedStyleLayout, ComputedStyleValueType) final;
    RefPtr<DeprecatedCSSOMValue> computedPropertyDeprecatedCSSOMValue(const ComputedStyleTarget&, CSSPropertyID, CSSStyleDeclaration&) final;
    RefPtr<CSSValue> computedCustomPropertyValue(const ComputedStyleTarget&, const AtomString&) final;
    String computedCustomPropertyValueSerialization(const ComputedStyleTarget&, const AtomString&, const CSS::SerializationContext&) final;
    RefPtr<DeprecatedCSSOMValue> computedCustomPropertyDeprecatedCSSOMValue(const ComputedStyleTarget&, const AtomString&, CSSStyleDeclaration&) final;
    Ref<MutableStyleProperties> computedCopyProperties(const ComputedStyleTarget&) final;
    unsigned computedCustomPropertyCount(Element&, const std::optional<Style::PseudoElementIdentifier>&) final;
    String computedCustomPropertyKeyAt(Element&, const std::optional<Style::PseudoElementIdentifier>&, unsigned index) final;
    std::optional<Vector<ComputedCustomPropertyEntry>> computedCustomPropertyEntries(Element&) final;
};

} // namespace

static StyleUsedValueExtractor extractorFor(const DOMStyleLayer::ComputedStyleTarget& target)
{
    return StyleUsedValueExtractor(&target.element, target.allowVisitedStyle, target.pseudoElementIdentifier);
}

static StyleUsedValueExtractor::UpdateLayout toUpdateLayout(DOMStyleLayer::ComputedStyleLayout layout)
{
    return layout == DOMStyleLayer::ComputedStyleLayout::Yes ? StyleUsedValueExtractor::UpdateLayout::Yes : StyleUsedValueExtractor::UpdateLayout::No;
}

static Style::ExtractorState::PropertyValueType toValueType(DOMStyleLayer::ComputedStyleValueType type)
{
    return type == DOMStyleLayer::ComputedStyleValueType::Computed ? Style::ExtractorState::PropertyValueType::Computed : Style::ExtractorState::PropertyValueType::Resolved;
}

RefPtr<CSSValue> ComputedStyleServices::computedPropertyValue(const ComputedStyleTarget& target, CSSPropertyID propertyID, ComputedStyleLayout layout, ComputedStyleValueType type)
{
    return extractorFor(target).propertyValue(propertyID, toUpdateLayout(layout), toValueType(type));
}

String ComputedStyleServices::computedPropertyValueSerialization(const ComputedStyleTarget& target, CSSPropertyID propertyID, const CSS::SerializationContext& context, ComputedStyleLayout layout, ComputedStyleValueType type)
{
    return extractorFor(target).propertyValueSerialization(propertyID, context, toUpdateLayout(layout), toValueType(type));
}

RefPtr<DeprecatedCSSOMValue> ComputedStyleServices::computedPropertyDeprecatedCSSOMValue(const ComputedStyleTarget& target, CSSPropertyID propertyID, CSSStyleDeclaration& owner)
{
    return extractorFor(target).propertyValueDeprecatedCSSOMValue(propertyID, owner);
}

RefPtr<CSSValue> ComputedStyleServices::computedCustomPropertyValue(const ComputedStyleTarget& target, const AtomString& name)
{
    return extractorFor(target).customPropertyValue(name);
}

String ComputedStyleServices::computedCustomPropertyValueSerialization(const ComputedStyleTarget& target, const AtomString& name, const CSS::SerializationContext& context)
{
    return extractorFor(target).customPropertyValueSerialization(name, context);
}

RefPtr<DeprecatedCSSOMValue> ComputedStyleServices::computedCustomPropertyDeprecatedCSSOMValue(const ComputedStyleTarget& target, const AtomString& name, CSSStyleDeclaration& owner)
{
    return extractorFor(target).customPropertyValueDeprecatedCSSOMValue(name, owner);
}

Ref<MutableStyleProperties> ComputedStyleServices::computedCopyProperties(const ComputedStyleTarget& target)
{
    return extractorFor(target).copyProperties();
}

unsigned ComputedStyleServices::computedCustomPropertyCount(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    StyleUsedValueExtractor::updateStyleIfNeededForProperty(element, CSSPropertyCustom);

    CheckedPtr style = protect(element)->computedStyle(pseudoElementIdentifier);
    if (!style)
        return 0;

    return style->inheritedCustomProperties().size() + style->nonInheritedCustomProperties().size();
}

String ComputedStyleServices::computedCustomPropertyKeyAt(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, unsigned index)
{
    CheckedPtr style = protect(element)->computedStyle(pseudoElementIdentifier);
    if (!style)
        return String();

    Ref inheritedCustomProperties = style->inheritedCustomProperties();

    // FIXME: findKeyAtIndex does a linear search for the property name, so if
    // we are called in a loop over all item indexes, we'll spend quadratic time
    // searching for keys.

    if (index < inheritedCustomProperties->size())
        return inheritedCustomProperties->findKeyAtIndex(index);

    Ref nonInheritedCustomProperties = style->nonInheritedCustomProperties();
    return nonInheritedCustomProperties->findKeyAtIndex(index - inheritedCustomProperties->size());
}

std::optional<Vector<StyleComputedValueProvider::ComputedCustomPropertyEntry>> ComputedStyleServices::computedCustomPropertyEntries(Element& element)
{
    // Ensure custom property counts are correct.
    StyleUsedValueExtractor::updateStyleIfNeededForProperty(element, CSSPropertyCustom);

    CheckedPtr style = element.computedStyle();
    if (!style)
        return std::nullopt;

    Ref inheritedCustomProperties = style->inheritedCustomProperties();
    Ref nonInheritedCustomProperties = style->nonInheritedCustomProperties();
    Vector<ComputedCustomPropertyEntry> entries;
    entries.reserveInitialCapacity(inheritedCustomProperties->size() + nonInheritedCustomProperties->size());
    for (const RefPtr map : { nonInheritedCustomProperties.ptr(), inheritedCustomProperties.ptr() }) {
        map->forEach([&](auto& it) {
            entries.append({ it.key, AtomString { it.value->name() } });
            return IterationStatus::Continue;
        });
    }
    return entries;
}

void registerComputedStyleServices()
{
    static NeverDestroyed<ComputedStyleServices> services;
    StyleDOMServices::singleton().setComputedValueProvider(services.get());
}

} // namespace WebCore::StyleCompose
