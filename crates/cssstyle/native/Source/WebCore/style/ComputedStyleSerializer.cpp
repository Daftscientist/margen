// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "ComputedStyleSerializer.h"
#include "CSSValue.h"
#include "CSSProperty.h"
#include "ShorthandSerializer.h"
#include "StyleComputedStyle.h"
#include "StyleCustomProperty.h"
#include "StyleExtractorGenerated.h"
#include <wtf/text/StringBuilder.h>
namespace WebCore::Style {
RefPtr<CSSValue> ExtractorState::usedValue(CSSPropertyID id) const
{
    if (!usedValues)
        return nullptr;
    auto it = usedValues->find(id);
    return it == usedValues->end() ? nullptr : it->value.ptr();
}
RefPtr<CSSValue> ComputedStyleSerializer::propertyValue(const ComputedStyle& style, CSSPropertyID id, CSSValuePool& pool, bool allowVisitedStyle)
{
    ExtractorState state { .valueType = ExtractorState::PropertyValueType::Computed, .style = style, .allowVisitedStyle = allowVisitedStyle, .pool = pool };
    return propertyValue(state, id);
}
WTF::String ComputedStyleSerializer::propertyValueSerialization(const ComputedStyle& style, CSSPropertyID id, const CSS::SerializationContext& context, CSSValuePool& pool, bool allowVisitedStyle)
{
    ExtractorState state { .valueType = ExtractorState::PropertyValueType::Computed, .style = style, .allowVisitedStyle = allowVisitedStyle, .pool = pool };
    // The five shorthands that the shorthand serializer owns are routed here only (the renderer-free entry). The ...InStyle entry of the
    // upper extractor keeps its historical path through the generated serialization: the two serializers can disagree (PR62 L3).
    switch (id) {
    case CSSPropertyGap:
    case CSSPropertyGridArea:
    case CSSPropertyGridColumn:
    case CSSPropertyGridRow:
    case CSSPropertyGridTemplate: {
        struct Properties {
            ExtractorState& state;
            RefPtr<CSSValue> propertyValue(CSSPropertyID property) const { return ComputedStyleSerializer::propertyValue(state, property); }
        };
        return ShorthandSerializer(context, Properties { state }, id).serialize();
    }
    default:
        break;
    }
    return propertyValueSerialization(state, id, context);
}
RefPtr<CSSValue> ComputedStyleSerializer::propertyValue(ExtractorState& state, CSSPropertyID id)
{
    id = CSSProperty::resolveDirectionAwareProperty(id, state.style.writingMode());
    if (auto value = state.usedValue(id))
        return value;
    return ExtractorGenerated::extractValue(state, id);
}
WTF::String ComputedStyleSerializer::propertyValueSerialization(ExtractorState& state, CSSPropertyID id, const CSS::SerializationContext& context)
{
    StringBuilder builder;
    appendPropertyValueSerialization(state, builder, context, id);
    return builder.toString();
}
void ComputedStyleSerializer::appendPropertyValueSerialization(ExtractorState& state, StringBuilder& builder, const CSS::SerializationContext& context, CSSPropertyID id)
{
    id = CSSProperty::resolveDirectionAwareProperty(id, state.style.writingMode());
    if (auto value = state.usedValue(id)) {
        builder.append(value->cssText(context));
        return;
    }
    ExtractorGenerated::extractValueSerialization(state, builder, context, id);
}
RefPtr<CSSValue> ComputedStyleSerializer::customPropertyValue(const ComputedStyle& style, const AtomString& name, CSSValuePool& pool)
{
    if (RefPtr value = style.customPropertyValue(name))
        return value->propertyValue(pool, style);
    return nullptr;
}
WTF::String ComputedStyleSerializer::customPropertyValueSerialization(const ComputedStyle& style, const AtomString& name, const CSS::SerializationContext& context)
{
    if (RefPtr value = style.customPropertyValue(name))
        return value->propertyValueSerialization(context, style);
    return emptyString();
}
} // namespace WebCore::Style
