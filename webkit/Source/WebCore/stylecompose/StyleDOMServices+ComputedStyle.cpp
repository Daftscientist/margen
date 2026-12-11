// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "CSSValuePool.h"
#include "StyleDOMServices.h"

#include "CSSSerializationContext.h"
#include "DeprecatedCSSOMValue.h"
#include "DOMStyleLayer.h"
#include "Document.h"
#include "Element.h"
#include "ElementInlines.h"
#include "MutableStyleProperties.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleCustomProperty.h"
#include "StyleUsedValueExtractor.h"

namespace WebCore {

// G3 Z (P0b): the StyleCompose::StyleUsedValueExtractor reads and the custom property walks of CSSComputedStyleDeclaration and
// ComputedStylePropertyMapReadOnly, unchanged (dom/cssom keeps the guards, the sorting and the property-id arithmetic).

static StyleCompose::StyleUsedValueExtractor extractorFor(const DOMStyleLayer::ComputedStyleTarget& target)
{
    return StyleCompose::StyleUsedValueExtractor(&target.element, target.allowVisitedStyle, target.pseudoElementIdentifier);
}

static StyleCompose::StyleUsedValueExtractor::UpdateLayout toUpdateLayout(DOMStyleLayer::ComputedStyleLayout layout)
{
    return layout == DOMStyleLayer::ComputedStyleLayout::Yes ? StyleCompose::StyleUsedValueExtractor::UpdateLayout::Yes : StyleCompose::StyleUsedValueExtractor::UpdateLayout::No;
}

static Style::ExtractorState::PropertyValueType toValueType(DOMStyleLayer::ComputedStyleValueType type)
{
    return type == DOMStyleLayer::ComputedStyleValueType::Computed ? Style::ExtractorState::PropertyValueType::Computed : Style::ExtractorState::PropertyValueType::Resolved;
}

RefPtr<CSSValue> StyleDOMServices::computedPropertyValue(const ComputedStyleTarget& target, CSSPropertyID propertyID, ComputedStyleLayout layout, ComputedStyleValueType type)
{
    return extractorFor(target).propertyValue(propertyID, toUpdateLayout(layout), toValueType(type));
}

String StyleDOMServices::computedPropertyValueSerializationInStyle(const ComputedStyleTarget& target, const Style::ComputedStyle& style, CSSPropertyID propertyID, const CSS::SerializationContext& context)
{
    return extractorFor(target).propertyValueSerializationInStyle(style, propertyID, context, CSSValuePool::singleton(), nullptr, Style::ExtractorState::PropertyValueType::Computed);
}

String StyleDOMServices::computedPropertyValueSerialization(const ComputedStyleTarget& target, CSSPropertyID propertyID, const CSS::SerializationContext& context, ComputedStyleLayout layout, ComputedStyleValueType type)
{
    return extractorFor(target).propertyValueSerialization(propertyID, context, toUpdateLayout(layout), toValueType(type));
}

RefPtr<DeprecatedCSSOMValue> StyleDOMServices::computedPropertyDeprecatedCSSOMValue(const ComputedStyleTarget& target, CSSPropertyID propertyID, CSSStyleDeclaration& owner)
{
    return extractorFor(target).propertyValueDeprecatedCSSOMValue(propertyID, owner);
}

RefPtr<CSSValue> StyleDOMServices::computedCustomPropertyValue(const ComputedStyleTarget& target, const AtomString& name)
{
    return extractorFor(target).customPropertyValue(name);
}

String StyleDOMServices::computedCustomPropertyValueSerialization(const ComputedStyleTarget& target, const AtomString& name, const CSS::SerializationContext& context)
{
    return extractorFor(target).customPropertyValueSerialization(name, context);
}

RefPtr<DeprecatedCSSOMValue> StyleDOMServices::computedCustomPropertyDeprecatedCSSOMValue(const ComputedStyleTarget& target, const AtomString& name, CSSStyleDeclaration& owner)
{
    return extractorFor(target).customPropertyValueDeprecatedCSSOMValue(name, owner);
}

Ref<MutableStyleProperties> StyleDOMServices::computedCopyProperties(const ComputedStyleTarget& target)
{
    return extractorFor(target).copyProperties();
}

unsigned StyleDOMServices::computedCustomPropertyCount(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier)
{
    StyleCompose::StyleUsedValueExtractor::updateStyleIfNeededForProperty(element, CSSPropertyCustom);

    CheckedPtr style = protect(element)->computedStyle(pseudoElementIdentifier);
    if (!style)
        return 0;

    return style->inheritedCustomProperties().size() + style->nonInheritedCustomProperties().size();
}

String StyleDOMServices::computedCustomPropertyKeyAt(Element& element, const std::optional<Style::PseudoElementIdentifier>& pseudoElementIdentifier, unsigned index)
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

std::optional<Vector<DOMStyleLayer::ComputedCustomPropertyEntry>> StyleDOMServices::computedCustomPropertyEntries(Element& element)
{
    // Ensure custom property counts are correct.
    StyleCompose::StyleUsedValueExtractor::updateStyleIfNeededForProperty(element, CSSPropertyCustom);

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

} // namespace WebCore
