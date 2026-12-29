// SPDX-License-Identifier: LGPL-2.1-or-later
#include "config.h"
#include "ComputedStyleSerializer.h"
#include "CSSKeywordValueInlines.h"
#include "CSSValue.h"
#include "CSSValueList.h"
#include "CSSProperty.h"
#include "CSSValuePool.h"
#include "ShorthandSerializer.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+InitialInlines.h"
#include "StyleCustomProperty.h"
#include "StyleExtractorGenerated.h"
#include "StylePropertyShorthand.h"
#include "StylePropertyShorthandFunctions.h"
#include <wtf/text/StringBuilder.h>
namespace WebCore::Style {
// Two properties have a resolved value that is a keyword other than the computed one. The style itself, which layout reads,
// keeps the value that was written.
static std::optional<CSSValueID> resolvedValueKeyword(const ExtractorState& state, CSSPropertyID id)
{
    if (state.valueType != ExtractorState::PropertyValueType::Resolved)
        return std::nullopt;
    auto& style = state.style;
    switch (id) {
    case CSSPropertyDisplay:
        // A vertical -webkit-box whose lines are limited is a block container.
        // https://drafts.csswg.org/css-overflow-4/#webkit-line-clamp
        if (style.boxOrient() != BoxOrient::Vertical || (style.lineClamp().isNone() && style.overflowContinue() == OverflowContinue::Normal))
            return std::nullopt;
        if (style.display() == DisplayType::BlockDeprecatedFlex)
            return CSSValueFlowRoot;
        if (style.display() == DisplayType::InlineDeprecatedFlex)
            return CSSValueInlineBlock;
        return std::nullopt;
    case CSSPropertyVerticalAlign:
        // vertical-align is a shorthand of baseline-shift, whose initial value 0 is left out.
        // https://drafts.csswg.org/css-inline-3/#transverse-alignment
        if (auto shift = style.verticalAlign().tryLengthPercentage()) {
            if (auto fixed = shift->tryDimension(); fixed && fixed->isZero())
                return CSSValueBaseline;
        }
        return std::nullopt;
    default:
        return std::nullopt;
    }
}
// One longhand that differs from its initial value is written alone, as in `list-style: square`. Otherwise all three are
// written. Both forms mean the same, and the web platform tests ask for exactly this mix of them (docs/DECISIONS.md).
static Ref<CSSValue> listStyleValue(ExtractorState& state)
{
    auto& style = state.style;
    auto isInitial = [&](CSSPropertyID longhand) {
        switch (longhand) {
        case CSSPropertyListStylePosition:
            return style.listStylePosition() == ComputedStyle::initialListStylePosition();
        case CSSPropertyListStyleImage:
            return style.listStyleImage() == ComputedStyle::initialListStyleImage();
        default:
            return style.listStyleType() == ComputedStyle::initialListStyleType();
        }
    };

    CSSValueListBuilder all;
    CSSValueListBuilder changed;
    for (auto longhand : listStyleShorthand()) {
        Ref value = ComputedStyleSerializer::propertyValue(state, longhand).releaseNonNull();
        if (!isInitial(longhand))
            changed.append(value);
        all.append(WTF::move(value));
    }
    return CSSValueList::createSpaceSeparated(changed.size() == 1 ? WTF::move(changed) : WTF::move(all));
}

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
    if (auto keyword = resolvedValueKeyword(state, id))
        return CSSKeywordValue::create(*keyword);
    if (id == CSSPropertyListStyle)
        return listStyleValue(state);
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
    if (auto keyword = resolvedValueKeyword(state, id)) {
        builder.append(nameLiteralForSerialization(*keyword));
        return;
    }
    if (id == CSSPropertyListStyle) {
        builder.append(listStyleValue(state)->cssText(context));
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
