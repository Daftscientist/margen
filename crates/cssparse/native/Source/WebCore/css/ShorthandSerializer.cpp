/*
 * Copyright (C) 2023 Apple Inc. All rights reserved.
 * Copyright (C) 2026 Samuel Weinig <sam@webkit.org>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "ShorthandSerializer.h"

#include "CSSBorderImageWidthValue.h"
#include "CSSCustomIdentValue.h"
#include "CSSGapRuleShorthand.h"
#include "CSSGridAutoFlowValue.h"
#include "CSSGridLineValue.h"
#include "CSSGridTemplateAreasValue.h"
#include "CSSGridTemplateListValue.h"
#include "CSSGridTrackSizesValue.h"
#include "CSSKeywordValueInlines.h"
#include "CSSParserIdioms.h"
#include "CSSPositionValue.h"
#include "CSSPrimitiveNumericTypes+Serialization.h"
#include "CSSPropertyInitialValues.h"
#include "CSSPropertyNames.h"
#include "CSSPropertyParser.h"
#include "CSSPropertyParserConsumer+Font.h"
#include "CSSPropertyParserConsumer+Grid.h"
#include "CSSPropertyParserConsumer+Ident.h"
#include "CSSSerializationContext.h"
#include "CSSShorthandSubstitutionValue.h"
#include "CSSSubstitutionValue.h"
#include "CSSUnevaluatedCalc.h"
#include "CSSValueKeywords.h"
#include "CSSValueList.h"
#include "CSSValuePair.h"
#include "FontSelectionValueInlines.h"
#include "StylePropertiesInlines.h"
#include "StylePropertyShorthand.h"
#include "StyleSingleAnimationRange.h"
#include <algorithm>
#include <wtf/IndexedRange.h>
#include <wtf/text/MakeString.h>

namespace WebCore {

inline CSSValue& NODELETE ShorthandSerializerBase::longhandValue(unsigned index) const
{
    return *m_longhandValues[index];
}

inline String ShorthandSerializerBase::serializeValue(Longhand longhand) const
{
    return WebCore::serializeLonghandValue(m_serializationContext, longhand.property, protect(longhand.value));
}

inline bool ShorthandSerializerBase::isInitialValue(Longhand longhand)
{
    return isInitialValueForLonghand(longhand.property, protect(longhand.value));
}

inline unsigned NODELETE ShorthandSerializerBase::longhandIndex(unsigned index, CSSPropertyID longhand) const
{
    ASSERT_UNUSED(longhand, longhandProperty(index) == longhand);
    return index;
}

inline CSSValueID ShorthandSerializerBase::longhandValueID(unsigned index) const
{
    return WebCore::longhandValueID(longhandProperty(index), protect(longhandValue(index)));
}

inline String ShorthandSerializerBase::serializeLonghandValue(unsigned index) const
{
    return serializeValue(longhand(index));
}

bool ShorthandSerializerBase::subsequentLonghandsHaveInitialValues(unsigned startIndex) const
{
    for (unsigned i = startIndex; i < length(); ++i) {
        if (!isLonghandInitialValue(i))
            return false;
    }
    return true;
}

bool ShorthandSerializerBase::commonSerializationChecks(const StyleProperties& properties)
{
    ASSERT(length());
    ASSERT(length() <= maxShorthandLength || m_shorthand.id() == CSSPropertyAll);

    std::optional<CSSValueID> specialKeyword;
    bool allSpecialKeywords = true;
    std::optional<bool> importance;
    std::optional<CSSShorthandSubstitutionValue*> firstValueFromShorthand;
    String commonValue;
    for (unsigned i = 0; i < length(); ++i) {
        auto longhand = longhandProperty(i);

        int propertyIndex = properties.findPropertyIndex(longhand);
        if (propertyIndex == -1)
            return true;
        auto property = properties.propertyAt(propertyIndex);

        // Don't serialize if longhands have different importance.
        bool isImportant = property.isImportant();
        if (importance.value_or(isImportant) != isImportant)
            return true;
        importance = isImportant;

        RefPtr value = property.value();

        // Don't serialize if longhands have different CSS-wide keywords.
        if (!isCSSWideKeyword(valueID(*value)) || value->isImplicitInitialValue()) {
            if (specialKeyword)
                return true;
            allSpecialKeywords = false;
        } else {
            if (!allSpecialKeywords)
                return true;
            auto keyword = valueID(value);
            if (specialKeyword.value_or(keyword) != keyword)
                return true;
            specialKeyword = keyword;
            continue;
        }

        // Don't serialize if any longhand was set to a variable or substitution function.
        if (is<CSSSubstitutionValue>(value))
            return true;

        // Don't serialize if any longhand was set by a different shorthand.
        RefPtr valueFromShorthand = dynamicDowncast<CSSShorthandSubstitutionValue>(value);
        if (valueFromShorthand && valueFromShorthand->shorthandPropertyId() != m_shorthand.id())
            return true;

        // Don't serialize if longhands are inconsistent about whether they were set by the shorthand.
        if (!firstValueFromShorthand)
            firstValueFromShorthand = valueFromShorthand;
        else {
            bool wasSetByShorthand = valueFromShorthand;
            bool firstWasSetByShorthand = *firstValueFromShorthand;
            if (firstWasSetByShorthand != wasSetByShorthand)
                return true;
        }

        if (m_shorthand.id() != CSSPropertyAll)
            m_longhandValues[i] = WTF::move(value);
    }
    if (specialKeyword) {
        m_result = nameString(*specialKeyword);
        return true;
    }
    if (*firstValueFromShorthand) {
        m_result = (*firstValueFromShorthand)->shorthandValue().cssText(m_serializationContext);
        return true;
    }
    return false;
}

String ShorthandSerializerBase::serialize()
{
    if (m_commonSerializationChecksSuppliedResult)
        return WTF::move(m_result);

    switch (m_shorthand.id()) {
    case CSSPropertyAll:
        return String();
    case CSSPropertyAnimation:
    case CSSPropertyBackground:
    case CSSPropertyBackgroundPosition:
    case CSSPropertyMask:
    case CSSPropertyMaskPosition:
    case CSSPropertyTransition:
    case CSSPropertyWebkitMask:
    case CSSPropertyWebkitMaskPosition:
        return serializeLayered();
    case CSSPropertyBorder:
        return serializeBorder(4);
    case CSSPropertyBorderBlock:
    case CSSPropertyBorderInline:
        return serializeBorder(2);
    case CSSPropertyBorderBlockColor:
    case CSSPropertyBorderBlockStyle:
    case CSSPropertyBorderBlockWidth:
    case CSSPropertyBorderInlineColor:
    case CSSPropertyBorderInlineStyle:
    case CSSPropertyBorderInlineWidth:
    case CSSPropertyBorderSpacing:
    case CSSPropertyContainIntrinsicSize:
    case CSSPropertyCornerBlockEndShape:
    case CSSPropertyCornerBlockStartShape:
    case CSSPropertyCornerBottomShape:
    case CSSPropertyCornerInlineEndShape:
    case CSSPropertyCornerInlineStartShape:
    case CSSPropertyCornerLeftShape:
    case CSSPropertyCornerRightShape:
    case CSSPropertyCornerTopShape:
    case CSSPropertyGap:
    case CSSPropertyInsetBlock:
    case CSSPropertyInsetInline:
    case CSSPropertyMarginBlock:
    case CSSPropertyMarginInline:
    case CSSPropertyMaxSize:
    case CSSPropertyMinSize:
    case CSSPropertySize:
    case CSSPropertyOverflow:
    case CSSPropertyOverscrollBehavior:
    case CSSPropertyPaddingBlock:
    case CSSPropertyPaddingInline:
    case CSSPropertyPlaceContent:
    case CSSPropertyPlaceItems:
    case CSSPropertyPlaceSelf:
    case CSSPropertyScrollMarginBlock:
    case CSSPropertyScrollMarginInline:
    case CSSPropertyScrollPaddingBlock:
    case CSSPropertyScrollPaddingInline:
        return serializePair();
    case CSSPropertyBlockStep:
    case CSSPropertyBorderBlockEnd:
    case CSSPropertyBorderBlockStart:
    case CSSPropertyBorderBottom:
    case CSSPropertyBorderInlineEnd:
    case CSSPropertyBorderInlineStart:
    case CSSPropertyBorderLeft:
    case CSSPropertyBorderRight:
    case CSSPropertyBorderTop:
    case CSSPropertyFlexFlow:
    case CSSPropertyListStyle:
        return serializeListStyle();
    case CSSPropertyColumns:
        return serializeColumns();
    case CSSPropertyOutline:
    case CSSPropertyTextEmphasis:
    case CSSPropertyTextDecoration:
        return serializeLonghandsOmittingInitialValues();
    case CSSPropertyWebkitTextStroke:
        return serializeLonghands();
    case CSSPropertyBorderColor:
    case CSSPropertyBorderStyle:
    case CSSPropertyBorderWidth:
    case CSSPropertyCornerShape:
    case CSSPropertyInset:
    case CSSPropertyMargin:
    case CSSPropertyPadding:
    case CSSPropertyScrollMargin:
    case CSSPropertyScrollPadding:
        return serializeQuad();
    case CSSPropertyBorderImage:
    case CSSPropertyWebkitBorderImage:
        return serializeBorderImage();
    case CSSPropertyWebkitMaskBoxImage:
    case CSSPropertyMaskBorder:
        return serializeMaskBorder();
    case CSSPropertyBorderRadius:
    case CSSPropertyWebkitBorderRadius:
        return serializeBorderRadius();
    case CSSPropertyContainer:
        return serializeLonghandsOmittingTrailingInitialValue(" / "_s);
    case CSSPropertyFlex:
    case CSSPropertyPerspectiveOrigin:
        return serializeLonghands();
    case CSSPropertyFont:
        return serializeFont();
    case CSSPropertyFontVariant:
        return serializeFontVariant();
    case CSSPropertyFontSynthesis:
        return serializeFontSynthesis();
    case CSSPropertyGrid:
        return serializeGrid();
    case CSSPropertyGridArea:
        return serializeGridArea();
    case CSSPropertyGridColumn:
    case CSSPropertyGridRow:
        return serializeGridRowColumn();
    case CSSPropertyGridTemplate:
        return serializeGridTemplate();
    case CSSPropertyLineClamp:
        return serializeLineClamp();
    case CSSPropertyMarker:
    case CSSPropertyColumnRuleInsetEnd:
    case CSSPropertyColumnRuleInsetStart:
    case CSSPropertyRowRuleInsetEnd:
    case CSSPropertyRowRuleInsetStart:
    case CSSPropertyRuleBreak:
    case CSSPropertyRuleColor:
    case CSSPropertyRuleInsetEnd:
    case CSSPropertyRuleInsetStart:
    case CSSPropertyRuleStyle:
    case CSSPropertyRuleVisibilityItems:
    case CSSPropertyRuleWidth:
        return serializeCommonValue();
    case CSSPropertyColumnRule:
    case CSSPropertyRowRule:
    case CSSPropertyGapRule:
        return serializeGapRule();
    case CSSPropertyColumnRuleInset:
    case CSSPropertyRowRuleInset:
    case CSSPropertyRuleInset:
        return serializeGapRuleInset();
    case CSSPropertyColumnRuleInsetCap:
    case CSSPropertyColumnRuleInsetJunction:
    case CSSPropertyRowRuleInsetCap:
    case CSSPropertyRowRuleInsetJunction:
    case CSSPropertyRuleInsetCap:
    case CSSPropertyRuleInsetJunction:
        return serializeGapRuleInsetPair();
    case CSSPropertyOffset:
        return serializeOffset();
    case CSSPropertyPageBreakAfter:
    case CSSPropertyPageBreakBefore:
        return serializePageBreak();
    case CSSPropertyPageBreakInside:
    case CSSPropertyWebkitColumnBreakInside:
        return serializeBreakInside();
    case CSSPropertyPositionTry:
        return serializePositionTry();
    case CSSPropertyTextDecorationSkip:
    case CSSPropertyWebkitBackgroundSize:
    case CSSPropertyWebkitPerspective:
    case CSSPropertyWebkitTextOrientation:
        return serializeLonghandValue(0);
    case CSSPropertyTransformOrigin:
        return serializeLonghandsOmittingTrailingInitialValue();
    case CSSPropertyTextWrap:
        return serializeTextWrap();
    case CSSPropertyTextAlignAll:
        return serializeTextAlignAll();
    case CSSPropertyTextBox:
        return serializeTextBox();
    case CSSPropertyTextSpacing:
        return serializeTextSpacing();
    case CSSPropertyWebkitColumnBreakAfter:
    case CSSPropertyWebkitColumnBreakBefore:
        return serializeColumnBreak();
    case CSSPropertyWhiteSpace:
        return serializeWhiteSpace();
    case CSSPropertyScrollTimeline:
    case CSSPropertyViewTimeline:
        return serializeCoordinatingListPropertyGroup();
    case CSSPropertyAnimationRange:
    case CSSPropertyTimelineTriggerActivationRange:
    case CSSPropertyTimelineTriggerActiveRange:
        return serializeAnimationRange();
    default:
        ASSERT_NOT_REACHED();
        return String();
    }
}

String ShorthandSerializerBase::serializeLonghands() const
{
    return serializeLonghands(length());
}

String ShorthandSerializerBase::serializeLonghands(unsigned lengthLimit, ASCIILiteral separator) const
{
    ASSERT(lengthLimit <= length());
    switch (lengthLimit) {
    case 1:
        return serializeLonghandValue(0);
    case 2:
        return makeString(serializeLonghandValue(0), separator, serializeLonghandValue(1));
    case 3:
        return makeString(serializeLonghandValue(0), separator, serializeLonghandValue(1), separator, serializeLonghandValue(2));
    case 4:
        return makeString(serializeLonghandValue(0), separator, serializeLonghandValue(1), separator, serializeLonghandValue(2), separator, serializeLonghandValue(3));
    default:
        StringBuilder result;
        auto prefix = ""_s;
        for (unsigned i = 0; i < lengthLimit; ++i)
            result.append(std::exchange(prefix, separator), serializeLonghandValue(i));
        return result.toString();
    }
}

String ShorthandSerializerBase::serializeLonghandsOmittingInitialValues() const
{
    StringBuilder result;
    auto prefix = ""_s;
    for (auto longhand : longhands()) {
        if (!isInitialValue(longhand))
            result.append(std::exchange(prefix, " "_s), serializeValue(longhand));
    }
    return result.isEmpty() ? serializeLonghandValue(0) : result.toString();
}

// list-style omits its initial longhands, but a `list-style-type` that is the identifier `inside` or `outside` would be
// read back as the position, so the position is kept in front of it ("outside outside").
String ShorthandSerializerBase::serializeListStyle() const
{
    StringBuilder result;
    auto prefix = ""_s;
    bool typeLooksLikePosition = false;
    for (auto longhand : longhands()) {
        if (longhand.property == CSSPropertyListStyleType) {
            auto text = serializeValue(longhand);
            typeLooksLikePosition = equalLettersIgnoringASCIICase(text, "inside"_s) || equalLettersIgnoringASCIICase(text, "outside"_s);
        }
    }
    for (auto longhand : longhands()) {
        if (isInitialValue(longhand) && !(typeLooksLikePosition && longhand.property == CSSPropertyListStylePosition))
            continue;
        result.append(std::exchange(prefix, " "_s), serializeValue(longhand));
    }
    return result.isEmpty() ? serializeLonghandValue(0) : result.toString();
}

// The shorthand can only reset column-wrap, so there is no value of it for another column-wrap.
String ShorthandSerializerBase::serializeColumns() const
{
    ASSERT(length() == 4);
    constexpr unsigned columnHeight = 2;
    constexpr unsigned columnWrap = 3;
    if (!isLonghandInitialValue(columnWrap))
        return String();

    StringBuilder result;
    auto prefix = ""_s;
    for (unsigned i = 0; i < columnHeight; ++i) {
        if (!isLonghandInitialValue(i))
            result.append(std::exchange(prefix, " "_s), serializeLonghandValue(i));
    }
    if (result.isEmpty())
        result.append(nameLiteral(CSSValueAuto));
    if (!isLonghandInitialValue(columnHeight))
        result.append(" / "_s, serializeLonghandValue(columnHeight));
    return result.toString();
}

// The shorthands of css-gaps-1 without `column` or `row` in their name set the longhands of both axes to the same values:
// first the ones of the column rules, then the ones of the row rules in the same order. For the shorthands of one axis
// there is nothing to compare.
bool ShorthandSerializerBase::longhandsAreEqualInBothAxes(unsigned longhandsPerAxis) const
{
    ASSERT(length() == longhandsPerAxis || length() == 2 * longhandsPerAxis);
    for (unsigned i = longhandsPerAxis; i < length(); ++i) {
        if (serializeLonghandValue(i) != serializeLonghandValue(i - longhandsPerAxis))
            return false;
    }
    return true;
}

String ShorthandSerializerBase::serializeGapRule() const
{
    if (!longhandsAreEqualInBothAxes(3))
        return String();
    RefPtr value = createGapRuleShorthandValue(protect(longhandValue(0)), protect(longhandValue(1)), protect(longhandValue(2)), GapRuleShorthandValues::Specified);
    return value ? value->cssText(m_serializationContext) : String();
}

String ShorthandSerializerBase::serializeGapRuleInsetPair() const
{
    if (!longhandsAreEqualInBothAxes(2))
        return String();
    auto start = serializeLonghandValue(0);
    auto end = serializeLonghandValue(1);
    return start == end ? start : makeString(start, ' ', end);
}

String ShorthandSerializerBase::serializeGapRuleInset() const
{
    if (!longhandsAreEqualInBothAxes(4))
        return String();
    if (auto commonValue = serializeCommonValue(); !commonValue.isNull())
        return commonValue;
    return makeString(serializeLonghandValue(0), ' ', serializeLonghandValue(1), " / "_s, serializeLonghandValue(2), ' ', serializeLonghandValue(3));
}

String ShorthandSerializerBase::serializeLonghandsOmittingTrailingInitialValue(ASCIILiteral separator) const
{
    ASSERT(length() >= 2);
    return serializeLonghands(length() - isLonghandInitialValue(length() - 1), separator);
}

inline String ShorthandSerializerBase::serializeCommonValue() const
{
    return serializeCommonValue(0, length());
}

String ShorthandSerializerBase::serializeCommonValue(unsigned startIndex, unsigned count) const
{
    String result;
    for (unsigned i = 0; i < count; ++i) {
        String text = serializeLonghandValue(startIndex + i);
        if (result.isNull())
            result = text;
        else if (result != text)
            return String();
    }
    return result;
}

String ShorthandSerializerBase::serializePair() const
{
    ASSERT(length() == 2);
    auto first = serializeLonghandValue(0);
    auto second = serializeLonghandValue(1);
    if (first != second)
        return makeString(first, ' ', second);
    return first;
}

String ShorthandSerializerBase::serializeQuad() const
{
    ASSERT(length() == 4);
    auto top = serializeLonghandValue(0);
    auto right = serializeLonghandValue(1);
    auto bottom = serializeLonghandValue(2);
    auto left = serializeLonghandValue(3);
    if (left != right)
        return makeString(top, ' ', right, ' ', bottom, ' ', left);
    if (bottom != top)
        return makeString(top, ' ', right, ' ', bottom);
    if (right != top)
        return makeString(top, ' ', right);
    return top;
}

class LayerValues {
public:
    explicit LayerValues(const StylePropertyShorthand& shorthand)
        : m_shorthand(shorthand)
    {
        ASSERT(m_shorthand.length() <= maxShorthandLength);
    }

    void set(unsigned index, const CSSValue* value, bool skipSerializing = false)
    {
        ASSERT(index < m_shorthand.length());
        m_skipSerializing[index] = skipSerializing
            || !value || isInitialValueForLonghand(m_shorthand.properties()[index], *value);
        m_values[index] = value;
    }

    bool& NODELETE skip(unsigned index)
    {
        ASSERT(index < m_shorthand.length());
        return m_skipSerializing[index];
    }

    std::optional<CSSValueID> valueID(unsigned index) const
    {
        return longhandValueID(m_shorthand.properties()[index], m_values[index].get());
    }

    CSSValueID valueIDIncludingCustomIdent(unsigned index) const
    {
        if (RefPtr customIdentValue = dynamicDowncast<CSSCustomIdentValue>(m_values[index].get())) {
            if (auto* resolved = std::get_if<AtomString>(&customIdentValue->customIdent().value))
                return cssValueKeywordID(*resolved);
            return CSSValueInvalid;
        }
        return valueID(index).value_or(CSSValueInvalid);
    }

    bool equalValueIDs(unsigned indexA, unsigned indexB) const
    {
        auto valueA = valueID(indexA);
        auto valueB = valueID(indexB);
        return valueA && valueB && *valueA == *valueB;
    }

    bool isValueID(unsigned index) const
    {
        auto result = valueID(index);
        return result && *result != CSSValueInvalid;
    }

    bool NODELETE isPair(unsigned index) const
    {
        // This returns false for implicit initial values that are pairs, which is OK for now.
        ASSERT(index < m_shorthand.length());
        auto* value = m_values[index].get();
        return value && value->isPair();
    }

    void serialize(StringBuilder& builder, const CSS::SerializationContext& context) const
    {
        // If all are skipped, then serialize the first.
        auto range = std::span { m_skipSerializing }.first(m_shorthand.length());
        bool allSkipped = std::ranges::find(range, false) == range.end();

        auto separator = builder.isEmpty() ? ""_s : ", "_s;
        auto longhands = m_shorthand.properties();
        for (auto [j, longhand] : indexedRange(longhands)) {
            if (allSkipped ? j : m_skipSerializing[j])
                continue;
            if (longhand == CSSPropertyBackgroundSize || longhand == CSSPropertyMaskSize)
                separator = " / "_s;
            builder.append(separator, edgeForBareOffset(j));
            if (auto& value = m_values[j])
                builder.append(serializeLonghandValue(context, longhand, *value));
            else
                builder.append(initialValueTextForLonghand(longhand));
            separator = " "_s;
        }
    }

private:
    enum class PositionForm : uint8_t { Keyword, Offset, EdgeAndOffset };

    static PositionForm positionForm(const CSSValue* value)
    {
        auto form = [](const auto& position) {
            using Position = std::decay_t<decltype(position)>;
            if constexpr (std::same_as<Position, CSS::FourComponentPositionHorizontal> || std::same_as<Position, CSS::FourComponentPositionVertical>)
                return PositionForm::EdgeAndOffset;
            else
                return WTF::holdsAlternative<CSS::LengthPercentage<CSS::AllUnzoomed>>(position.offset) ? PositionForm::Offset : PositionForm::Keyword;
        };
        if (auto* x = dynamicDowncast<CSSPositionXValue>(value))
            return x->position().switchOn(form);
        if (auto* y = dynamicDowncast<CSSPositionYValue>(value))
            return y->position().switchOn(form);
        // The initial value of both axes is 0%.
        return PositionForm::Offset;
    }

    // "right 10px" on one axis does not combine with a bare "0%" on the other. The bare offset then gets the edge that it
    // is measured from: "right 10px top 0%".
    ASCIILiteral edgeForBareOffset(unsigned index) const
    {
        switch (m_shorthand.properties()[index]) {
        case CSSPropertyBackgroundPositionX:
        case CSSPropertyWebkitMaskPositionX:
            if (positionForm(m_values[index].get()) == PositionForm::Offset && positionForm(m_values[index + 1].get()) == PositionForm::EdgeAndOffset)
                return "left "_s;
            return ""_s;
        case CSSPropertyBackgroundPositionY:
        case CSSPropertyWebkitMaskPositionY:
            if (positionForm(m_values[index].get()) == PositionForm::Offset && positionForm(m_values[index - 1].get()) == PositionForm::EdgeAndOffset)
                return "top "_s;
            return ""_s;
        default:
            return ""_s;
        }
    }

    const StylePropertyShorthand& m_shorthand;
    std::array<bool, maxShorthandLength> m_skipSerializing = { };
    std::array<RefPtr<const CSSValue>, maxShorthandLength> m_values;
};

String ShorthandSerializerBase::serializeCoordinatingListPropertyGroup() const
{
    ASSERT(length() > 1);

    // https://drafts.csswg.org/css-values-4/#linked-properties

    // First, figure out the number of items in the coordinating list base property,
    // which we'll need to match for all coordinated longhands.
    unsigned numberOfItemsForCoordinatingListBaseProperty = 1;
    if (RefPtr valueList = dynamicDowncast<CSSValueList>(longhandValue(0)))
        numberOfItemsForCoordinatingListBaseProperty = std::max(valueList->length(), numberOfItemsForCoordinatingListBaseProperty);

    // If any longhand has a different number of items than the coordinating list base
    // property, there is no serialization that will round-trip, so the serialization fails
    for (unsigned longhandIndex = 1; longhandIndex < length(); ++longhandIndex) {
        auto& value = longhandValue(longhandIndex);
        if (auto* valueList = dynamicDowncast<CSSValueList>(value)) {
            if (valueList->length() != numberOfItemsForCoordinatingListBaseProperty)
                return String();
        }
    }

    StringBuilder result;
    for (unsigned listItemIndex = 0; listItemIndex < numberOfItemsForCoordinatingListBaseProperty; ++listItemIndex) {
        LayerValues layerValues { m_shorthand };
        for (unsigned longhandIndex = 0; longhandIndex < length(); ++longhandIndex) {
            Ref value = longhandValue(longhandIndex);
            if (RefPtr valueList = dynamicDowncast<CSSValueList>(value.ptr()))
                layerValues.set(longhandIndex, protect(valueList->item(listItemIndex)));
            else
                layerValues.set(longhandIndex, value.ptr());
        }
        // The coordinating list base property must never be skipped.
        layerValues.skip(0) = false;
        layerValues.serialize(result, m_serializationContext);
    }
    return result.toString();
}

String ShorthandSerializerBase::serializeLayered() const
{
    unsigned numLayers = 1;
    for (Ref value : longhandValues()) {
        if (auto* valueList = dynamicDowncast<CSSValueList>(value.ptr()))
            numLayers = std::max(valueList->length(), numLayers);
    }

    StringBuilder result;
    for (unsigned i = 0; i < numLayers; i++) {
        LayerValues layerValues { m_shorthand };

        for (unsigned j = 0; j < length(); j++) {
            Ref value = longhandValue(j);
            if (RefPtr valueList = dynamicDowncast<CSSValueList>(value.ptr()))
                layerValues.set(j, protect(valueList->item(i)));
            else {
                // Color is only in the last layer. Other singletons are only in the first.
                auto singletonLayer = longhandProperty(j) == CSSPropertyBackgroundColor ? numLayers - 1 : 0;
                layerValues.set(j, value.ptr(), i != singletonLayer);
            }
        }

        bool hasUnskippedValue = false;
        for (unsigned j = 0; j < length(); j++) {
            auto longhand = longhandProperty(j);

            // A single box value sets both background-origin and background-clip.
            // A single geometry-box value sets both mask-origin and mask-clip.
            // A single geometry-box value sets both mask-origin and -webkit-mask-clip.
            if (longhand == CSSPropertyBackgroundClip || longhand == CSSPropertyMaskClip || longhand == CSSPropertyWebkitMaskClip) {
                // The previous property is origin.
                ASSERT(j >= 1);
                ASSERT(longhandProperty(j - 1) == CSSPropertyBackgroundOrigin
                    || longhandProperty(j - 1) == CSSPropertyMaskOrigin);
                if (layerValues.equalValueIDs(j - 1, j)) {
                    // If the two are the same, one value sets both.
                    if (!layerValues.skip(j - 1) && !layerValues.skip(j))
                        layerValues.skip(j) = true;
                } else if (!layerValues.skip(j - 1) || !layerValues.skip(j)) {
                    // If the two are different, both need to be serialized, unless clip is invalid as origin
                    if (layerValues.valueID(j) == CSSValueNoClip)
                        continue;
                    // border-area, alone or in the pair "border-area text".
                    if (layerValues.valueID(j) == CSSValueBorderArea || layerValues.isPair(j)) {
                        layerValues.skip(j - 1) = layerValues.valueID(j - 1) == CSSValueBorderBox;
                        continue;
                    }
                    layerValues.skip(j - 1) = false;
                    layerValues.skip(j) = false;
                }
            }

            // A single background-position value (identifier or numeric) sets the other value to center.
            // A single mask-position value (identifier or numeric) sets the other value to center.
            // Order matters when one is numeric, but not when both are identifiers.
            if (longhand == CSSPropertyBackgroundPositionY || longhand == CSSPropertyWebkitMaskPositionY) {
                // The previous property is X.
                ASSERT(j >= 1);
                ASSERT(longhandProperty(j - 1) == CSSPropertyBackgroundPositionX || longhandProperty(j - 1) == CSSPropertyWebkitMaskPositionX);
                if (length() == 2) {
                    ASSERT(j == 1);
                    layerValues.skip(0) = false;
                    layerValues.skip(1) = false;
                } else {
                    // Always serialize positions to at least 2 values.
                    // https://drafts.csswg.org/css-values-4/#position-serialization
                    if (!layerValues.skip(j - 1) || !layerValues.skip(j)) {
                        layerValues.skip(j - 1) = false;
                        layerValues.skip(j) = false;
                    }
                }
            }

            // If we get to "animation-timeline" and yet haven't encountered an unskipped value,
            // this means that this "animation" shorthand only has initial values for the non
            // reset-only longhands and so we cannot serialize it. We only do this when we deal
            // with multiple layers since the single "none" case would be caught otherwise.
            if (numLayers > 1 && longhand == CSSPropertyAnimationTimeline && !hasUnskippedValue)
                return String();

            if (layerValues.skip(j))
                continue;

            hasUnskippedValue = true;

            // If we encounter one of the reset-only "animation" longhands and the value was not skipped,
            // then it was set to a non-initial value and we cannot serialize it.
            if (longhand == CSSPropertyAnimationTimeline || longhand == CSSPropertyAnimationRangeStart || longhand == CSSPropertyAnimationRangeEnd)
                return String();

            // The syntax for background-size means that if it is present, background-position must be too.
            // The syntax for mask-size means that if it is present, mask-position must be too.
            if (longhand == CSSPropertyBackgroundSize || longhand == CSSPropertyMaskSize) {
                // The previous properties are X and Y.
                ASSERT(j >= 2);
                ASSERT(longhandProperty(j - 2) == CSSPropertyBackgroundPositionX
                    || longhandProperty(j - 2) == CSSPropertyWebkitMaskPositionX);
                ASSERT(longhandProperty(j - 1) == CSSPropertyBackgroundPositionY
                    || longhandProperty(j - 1) == CSSPropertyWebkitMaskPositionY);
                layerValues.skip(j - 2) = false;
                layerValues.skip(j - 1) = false;
            }

            // The first value in each animation shorthand that can be parsed as a time is assigned to
            // animation-duration, and the second is assigned to animation-delay, so we must serialize
            // both if we are serializing animation-delay.
            if (longhand == CSSPropertyAnimationDelay)
                layerValues.skip(longhandIndex(0, CSSPropertyAnimationDuration)) = false;
        }

        // In the animation shorthand, if the value of animation-name could be parsed as one of
        // the other longhands that longhand must be serialized to avoid ambiguity.
        if (m_shorthand.id() == CSSPropertyAnimation) {
            auto animationTimingFunctionIndex = longhandIndex(1, CSSPropertyAnimationTimingFunction);
            auto animationIterationCountIndex = longhandIndex(3, CSSPropertyAnimationIterationCount);
            auto animationDirectionIndex = longhandIndex(4, CSSPropertyAnimationDirection);
            auto animationFillModeIndex = longhandIndex(5, CSSPropertyAnimationFillMode);
            auto animationPlayStateIndex = longhandIndex(6, CSSPropertyAnimationPlayState);
            auto animationNameIndex = longhandIndex(7, CSSPropertyAnimationName);
            if (!layerValues.skip(animationNameIndex)) {
                switch (layerValues.valueIDIncludingCustomIdent(animationNameIndex)) {
                case CSSValueAlternate:
                case CSSValueAlternateReverse:
                case CSSValueNormal:
                case CSSValueReverse:
                    layerValues.skip(animationDirectionIndex) = false;
                    break;
                case CSSValueBackwards:
                case CSSValueBoth:
                case CSSValueForwards:
                    layerValues.skip(animationFillModeIndex) = false;
                    break;
                case CSSValueEase:
                case CSSValueEaseIn:
                case CSSValueEaseInOut:
                case CSSValueEaseOut:
                case CSSValueLinear:
                case CSSValueStepEnd:
                case CSSValueStepStart:
                    layerValues.skip(animationTimingFunctionIndex) = false;
                    break;
                case CSSValueInfinite:
                    layerValues.skip(animationIterationCountIndex) = false;
                    break;
                case CSSValuePaused:
                case CSSValueRunning:
                    layerValues.skip(animationPlayStateIndex) = false;
                    break;
                default:
                    break;
                }
            }
        }

        layerValues.serialize(result, m_serializationContext);
    }

    return result.toString();
}

String ShorthandSerializerBase::serializeBorder(unsigned sectionLength) const
{
    ASSERT(3 * sectionLength <= length());

    bool mustSerializeAsEmptyString = false;
    auto serializeSection = [&](unsigned index, CSSValueID defaultValue) {
        auto value = serializeCommonValue(index * sectionLength, sectionLength);
        if (value.isNull())
            mustSerializeAsEmptyString = true;
        else if (value == nameLiteral(defaultValue))
            value = String();
        return value;
    };
    auto width = serializeSection(0, CSSValueMedium); // widths
    auto style = serializeSection(1, CSSValueNone); // styles
    auto color = serializeSection(2, CSSValueCurrentcolor); // colors
    if (mustSerializeAsEmptyString || !subsequentLonghandsHaveInitialValues(3 * sectionLength))
        return String();

    unsigned bits = !width.isNull() << 2 | !style.isNull() << 1 | !color.isNull();
    switch (bits) {
    case 0b000: return nameString(CSSValueMedium);
    case 0b001: return color;
    case 0b010: return style;
    case 0b011: return makeString(style, ' ', color);
    case 0b100: return width;
    case 0b101: return makeString(width, ' ', color);
    case 0b110: return makeString(width, ' ', style);
    case 0b111: return makeString(width, ' ', style, ' ', color);
    }

    ASSERT_NOT_REACHED();
    return String();
}

String ShorthandSerializerBase::serializeBorderImage() const
{
    auto isLength = [](const CSS::BorderImageWidth::Value& value) {
        return value.isLength();
    };

    ASSERT(length() == 5);
    StringBuilder result;
    bool omittedSlice = false;
    bool omittedWidth = false;
    auto separator = ""_s;
    for (auto longhand : longhands()) {
        if (isInitialValue(longhand)) {
            if (longhand.property == CSSPropertyBorderImageSlice)
                omittedSlice = true;
            else if (longhand.property == CSSPropertyBorderImageWidth)
                omittedWidth = true;
            continue;
        }
        if (omittedSlice && (longhand.property == CSSPropertyBorderImageWidth || longhand.property == CSSPropertyBorderImageOutset))
            return String();

        String valueText;

        // -webkit-border-image has a legacy behavior that makes fixed border slices also set the border widths.
        if (RefPtr width = dynamicDowncast<CSSBorderImageWidthValue>(longhand.value)) {
            auto& widths = width->widths();
            bool overridesBorderWidths = m_shorthand.id() == CSSPropertyWebkitBorderImage && widths.values.anyOf([&](auto& edge) { return isLength(edge); });
            if (overridesBorderWidths != widths.overridesBorderWidths())
                return String();
            valueText = CSS::serializationForCSS(m_serializationContext, widths.values);
        } else
            valueText = serializeValue(longhand);

        // Append separator and text.
        if (longhand.property == CSSPropertyBorderImageWidth)
            separator = " / "_s;
        else if (longhand.property == CSSPropertyBorderImageOutset)
            separator = omittedWidth ? " / / "_s : " / "_s;
        result.append(separator, valueText);
        separator = " "_s;
    }
    if (result.isEmpty())
        return nameString(CSSValueNone);
    return result.toString();
}

String ShorthandSerializerBase::serializeMaskBorder() const
{
    ASSERT(length() == 5);
    StringBuilder result;
    bool omittedSlice = false;
    bool omittedWidth = false;
    auto separator = ""_s;
    for (auto longhand : longhands()) {
        if (isInitialValue(longhand)) {
            if (longhand.property == CSSPropertyMaskBorderSlice)
                omittedSlice = true;
            else if (longhand.property == CSSPropertyMaskBorderWidth)
                omittedWidth = true;
            continue;
        }
        if (omittedSlice && (longhand.property == CSSPropertyMaskBorderWidth || longhand.property == CSSPropertyMaskBorderOutset))
            return String();

        auto valueText = serializeValue(longhand);

        // Append separator and text.
        if (longhand.property == CSSPropertyMaskBorderWidth)
            separator = " / "_s;
        else if (longhand.property == CSSPropertyMaskBorderOutset)
            separator = omittedWidth ? " / / "_s : " / "_s;
        result.append(separator, valueText);
        separator = " "_s;
    }
    if (result.isEmpty())
        return nameString(CSSValueNone);
    return result.toString();
}

String ShorthandSerializerBase::serializeBorderRadius() const
{
    ASSERT(length() == 4);
    std::array<RefPtr<const CSSValue>, 4> horizontalRadii;
    std::array<RefPtr<const CSSValue>, 4> verticalRadii;
    for (unsigned i = 0; i < 4; ++i) {
        auto& value = longhandValue(i);
        horizontalRadii[i] = value.first();
        verticalRadii[i] = value.second();
    }

    bool serializeBoth = false;
    for (unsigned i = 0; i < 4; ++i) {
        if (!protect(*horizontalRadii[i])->equals(protect(*verticalRadii[i]))) {
            serializeBoth = true;
            break;
        }
    }

    StringBuilder result;
    auto serializeRadii = [&](const std::array<RefPtr<const CSSValue>, 4>& r) {
        Ref r0 = *r[0];
        Ref r1 = *r[1];
        Ref r2 = *r[2];
        Ref r3 = *r[3];
        if (!r3->equals(r1))
            result.append(r0->cssText(m_serializationContext), ' ', r1->cssText(m_serializationContext), ' ', r2->cssText(m_serializationContext), ' ', r3->cssText(m_serializationContext));
        else if (!r2->equals(r0) || (m_shorthand.id() == CSSPropertyWebkitBorderRadius && !serializeBoth && !r1->equals(r0)))
            result.append(r0->cssText(m_serializationContext), ' ', r1->cssText(m_serializationContext), ' ', r2->cssText(m_serializationContext));
        else if (!r1->equals(r0))
            result.append(r0->cssText(m_serializationContext), ' ', r1->cssText(m_serializationContext));
        else
            result.append(r0->cssText(m_serializationContext));
    };
    serializeRadii(horizontalRadii);
    if (serializeBoth) {
        result.append(" / "_s);
        serializeRadii(verticalRadii);
    }
    return result.toString();
}

String ShorthandSerializerBase::serializeBreakInside() const
{
    auto keyword = longhandValueID(0);
    switch (keyword) {
    case CSSValueAuto:
    case CSSValueAvoid:
        return nameString(keyword);
    default:
        return String();
    }
}

String ShorthandSerializerBase::serializeColumnBreak() const
{
    switch (longhandValueID(0)) {
    case CSSValueColumn:
        return nameString(CSSValueAlways);
    case CSSValueAvoidColumn:
        return nameString(CSSValueAvoid);
    case CSSValueAuto:
        return nameString(CSSValueAuto);
    default:
        return String();
    }
}

static std::optional<CSSValueID> NODELETE fontWidthKeyword(double value)
{
    // If the numeric value does not fit in the fixed point FontSelectionValue, don't convert it to a keyword even if it rounds to a keyword value.
    float valueAsFloat = value;
    FontSelectionValue valueAsFontSelectionValue { valueAsFloat };
    float valueAsFloatAfterRoundTrip = valueAsFontSelectionValue;
    if (value != valueAsFloatAfterRoundTrip)
        return std::nullopt;
    return fontWidthKeyword(valueAsFontSelectionValue);
}

String ShorthandSerializerBase::serializeFont() const
{
    // If all properties are set to the same system font shorthand, serialize as that.
    // If some but not all properties are, the font shorthand can't represent that, serialize as empty string.
    std::optional<CSSValueID> specialKeyword;
    bool allSpecialKeywords = true;
    for (auto& longhandValue : longhandValues()) {
        auto keyword = valueID(&longhandValue);
        if (!CSSPropertyParserHelpers::isSystemFontShorthand(keyword))
            allSpecialKeywords = false;
        else {
            if (specialKeyword.value_or(keyword) != keyword)
                return String();
            specialKeyword = keyword;
        }
    }
    if (specialKeyword)
        return allSpecialKeywords ? nameString(*specialKeyword) : String();

    auto styleIndex = longhandIndex(0, CSSPropertyFontStyle);
    auto capsIndex = longhandIndex(1, CSSPropertyFontVariantCaps);
    auto weightIndex = longhandIndex(2, CSSPropertyFontWeight);
    auto widthIndex = longhandIndex(3, CSSPropertyFontWidth);
    auto sizeIndex = longhandIndex(4, CSSPropertyFontSize);
    auto lineHeightIndex = longhandIndex(5, CSSPropertyLineHeight);
    auto familyIndex = longhandIndex(6, CSSPropertyFontFamily);

    // Properties after font-family are reset but not represented by the shorthand.
    // If any is not the initial value, serialize as empty string.
    if (!subsequentLonghandsHaveInitialValues(familyIndex + 1))
        return String();

    // Only two values of variant-caps can be serialized in the font shorthand.
    // If the value is anything else, serialize as empty string.
    auto capsKeyword = longhandValueID(capsIndex);
    if (capsKeyword != CSSValueNormal && capsKeyword != CSSValueSmallCaps)
        return String();

    // Font width values can only be serialized in the font shorthand as keywords, since percentages are also valid font sizes.
    // If a font width percentage can be expressed as a keyword, then do that.
    auto widthKeyword = longhandValueID(widthIndex);
    if (widthKeyword == CSSValueInvalid) {
        Ref widthValue = downcast<CSSPrimitiveValue>(longhandValue(widthIndex));
        auto keyword = WTF::switchOn(widthValue.get(),
            [](const CSSPrimitiveValue::Calc&) -> std::optional<CSSValueID> {
                return std::nullopt;
            },
            [](const CSSPrimitiveValue::Raw& raw) -> std::optional<CSSValueID> {
                if (raw.unit != CSSUnitType::CSS_PERCENTAGE)
                    return std::nullopt;
                return fontWidthKeyword(raw.value);
            }
        );
        if (!keyword)
            return String();
        widthKeyword = *keyword;
    }

    bool includeStyle = !isLonghandInitialValue(styleIndex);
    bool includeCaps = capsKeyword != CSSValueNormal;
    bool includeWeight = !isLonghandInitialValue(weightIndex);
    bool includeWidth = widthKeyword != CSSValueNormal;
    bool includeLineHeight = !isLonghandInitialValue(lineHeightIndex);

    auto style = includeStyle ? serializeLonghandValue(styleIndex) : String();
    auto capsSeparator = includeCaps && includeStyle ? " "_s : ""_s;
    auto caps = includeCaps ? nameLiteral(capsKeyword) : ""_s;
    auto weightSeparator = includeWeight && (includeStyle || includeCaps) ? " "_s : ""_s;
    auto weight = includeWeight ? serializeLonghandValue(weightIndex) : String();
    auto widthSeparator = includeWidth && (includeStyle || includeCaps || includeWeight) ? " "_s : ""_s;
    auto width = includeWidth ? nameLiteral(widthKeyword) : ""_s;
    auto sizeSeparator = includeStyle || includeCaps || includeWeight || includeWidth ? " "_s : ""_s;
    auto lineHeightSeparator = includeLineHeight ? " / "_s : ""_s;
    auto lineHeight = includeLineHeight ? serializeLonghandValue(lineHeightIndex) : String();

    return makeString(style,
        capsSeparator, caps,
        weightSeparator, weight,
        widthSeparator, width,
        sizeSeparator, serializeLonghandValue(sizeIndex),
        lineHeightSeparator, lineHeight,
        ' ', serializeLonghandValue(familyIndex));
}

String ShorthandSerializerBase::serializeFontSynthesis() const
{
    // font-synthesis: none | [ weight || [ style | oblique-only ] || small-caps || position ]
    ASSERT(length() == 4);

    StringBuilder result;
    auto append = [&](ASCIILiteral keyword) {
        if (!result.isEmpty())
            result.append(' ');
        result.append(keyword);
    };

    if (!isLonghandValueNone(longhandIndex(0, CSSPropertyFontSynthesisWeight)))
        append("weight"_s);
    auto style = longhandValueID(longhandIndex(1, CSSPropertyFontSynthesisStyle));
    if (style == CSSValueObliqueOnly)
        append("oblique-only"_s);
    else if (style != CSSValueNone)
        append("style"_s);
    if (!isLonghandValueNone(longhandIndex(2, CSSPropertyFontSynthesisSmallCaps)))
        append("small-caps"_s);
    if (!isLonghandValueNone(longhandIndex(3, CSSPropertyFontSynthesisPosition)))
        append("position"_s);

    if (result.isEmpty())
        return nameString(CSSValueNone);
    return result.toString();
}

String ShorthandSerializerBase::serializeFontVariant() const
{
    auto wasSetBySystemFontShorthand = [&](const Longhand& longhand) {
        return CSSPropertyParserHelpers::isSystemFontShorthand(valueID(longhand.value));
    };

    // font-variant cannot represent "font-variant-ligatures: none" alongside any other non-normal longhand.
    if (isLonghandValueNone(longhandIndex(0, CSSPropertyFontVariantLigatures))) {
        for (auto longhand : longhands()) {
            if (longhand.property != CSSPropertyFontVariantLigatures && !isInitialValue(longhand) && !wasSetBySystemFontShorthand(longhand))
                return String();
        }
    }

    // Per CSSOM §6.7.2, a shorthand serializes its longhand declarations. Longhands implicitly set
    // by a system font shorthand (e.g. `font: menu`) are not font-variant declarations, so skip their
    // sentinel values so explicitly-set ones surface
    // (e.g. `font: menu; font-variant-numeric: tabular-nums` serializes as `tabular-nums`).
    StringBuilder result;
    auto prefix = ""_s;
    bool allSystemFont = true;
    for (auto longhand : longhands()) {
        if (wasSetBySystemFontShorthand(longhand))
            continue;
        allSystemFont = false;
        if (!isInitialValue(longhand))
            result.append(std::exchange(prefix, " "_s), serializeValue(longhand));
    }
    if (allSystemFont)
        return String();
    return result.isEmpty() ? nameString(CSSValueNormal) : result.toString();
}

static bool NODELETE gridTemplateListIsNone(const CSSValue& value)
{
    if (auto* list = dynamicDowncast<CSSGridTemplateListValue>(value))
        return list->list().isNone();
    return isValueID(value, CSSValueNone);
}

static bool gridTrackSizesIsAuto(const CSSValue& value)
{
    if (auto* trackSizes = dynamicDowncast<CSSGridTrackSizesValue>(value)) {
        if (trackSizes->list().isAuto())
            return true;
        if (trackSizes->list().size() != 1)
            return false;
        return trackSizes->list()[0].isAuto();
    }
    return isValueID(value, CSSValueAuto);
}

static bool NODELETE gridAutoFlowIsRow(CSSValue& value)
{
    if (auto* autoFlowValue = dynamicDowncast<CSSGridAutoFlowValue>(value))
        return autoFlowValue->autoFlow().isRow() && autoFlowValue->autoFlow().isSparse();

    // NOTE: Style::Extractor can create CSSValueList values for `grid-auto-flow`,
    // so we need to check that form as well.
    if (auto* valueList = dynamicDowncast<CSSValueList>(value)) {
        if (valueList->size() != 1)
             return false;
        auto* item = valueList->item(0);
        return item && isValueID(*item, CSSValueRow);
    }

    return isValueID(value, CSSValueRow);
}

static bool NODELETE gridAutoFlowContains(CSSValue& value, CSSValueID id)
{
    if (auto* autoFlowValue = dynamicDowncast<CSSGridAutoFlowValue>(value)) {
        switch (id) {
        case CSSValueDense:
            return autoFlowValue->autoFlow().isDense();
        case CSSValueColumn:
            return autoFlowValue->autoFlow().isColumn();
        case CSSValueRow:
            return autoFlowValue->autoFlow().isRow();
        default:
            return false;
        }
    }

    // NOTE: Style::Extractor can create CSSValueList values for `grid-auto-flow`,
    // so we need to check that form as well.
    if (auto* valueList = dynamicDowncast<CSSValueList>(value)) {
        for (auto& currentValue : *valueList) {
            if (isValueID(&currentValue, id))
                return true;
        }
        return false;
    }

    return isValueID(value, id);
}

String ShorthandSerializerBase::serializeGrid() const
{
    ASSERT(length() == 6);

    auto rowsIndex = longhandIndex(0, CSSPropertyGridTemplateRows);
    auto columnsIndex = longhandIndex(1, CSSPropertyGridTemplateColumns);
    auto areasIndex = longhandIndex(2, CSSPropertyGridTemplateAreas);
    auto autoFlowIndex = longhandIndex(3, CSSPropertyGridAutoFlow);
    auto autoRowsIndex = longhandIndex(4, CSSPropertyGridAutoRows);
    auto autoColumnsIndex = longhandIndex(5, CSSPropertyGridAutoColumns);

    Ref autoColumns = longhandValue(autoColumnsIndex);
    Ref autoRows = longhandValue(autoRowsIndex);
    Ref autoFlow = longhandValue(autoFlowIndex);

    if (gridTrackSizesIsAuto(autoColumns.get()) && gridTrackSizesIsAuto(autoRows.get()) && gridAutoFlowIsRow(autoFlow.get()))
        return serializeGridTemplate();

    if (!isLonghandValueNone(areasIndex))
        return String();

    Ref rows = longhandValue(rowsIndex);
    Ref columns = longhandValue(columnsIndex);

    bool autoFlowContainsDense = gridAutoFlowContains(autoFlow.get(), CSSValueDense);
    auto dense = autoFlowContainsDense ? " dense"_s : ""_s;

    if (gridAutoFlowContains(autoFlow.get(), CSSValueColumn)) {
        if (!gridTrackSizesIsAuto(autoRows.get()) || !gridTemplateListIsNone(columns.get()))
            return String();

        if (gridTrackSizesIsAuto(autoColumns.get()))
            return makeString(serializeLonghandValue(rowsIndex), " / auto-flow"_s, dense);
        return makeString(serializeLonghandValue(rowsIndex), " / auto-flow"_s, dense, ' ', serializeLonghandValue(autoColumnsIndex));
    }

    if (!gridAutoFlowContains(autoFlow.get(), CSSValueRow) && !autoFlowContainsDense)
        return String();
    if (!gridTrackSizesIsAuto(autoColumns.get()) || !gridTemplateListIsNone(rows.get()))
        return String();

    if (gridTrackSizesIsAuto(autoRows.get()))
        return makeString("auto-flow"_s, dense, " / "_s, serializeLonghandValue(columnsIndex));
    return makeString("auto-flow"_s, dense, ' ', serializeLonghandValue(autoRowsIndex), " / "_s, serializeLonghandValue(columnsIndex));
}

static bool canOmitTrailingGridAreaValue(CSSValue& value, CSSValue& trailing)
{
    if (RefPtr gridLineValue = dynamicDowncast<CSSGridLineValue>(value)) {
        if (RefPtr gridLineTrailing = dynamicDowncast<CSSGridLineValue>(trailing)) {
            if (auto customIdent = gridLineValue->line().customIdent()) {
                auto trailingCustomIdent = gridLineTrailing->line().customIdent();
                return trailingCustomIdent && *customIdent == *trailingCustomIdent;
            }
        }
    }
    if (RefPtr gridLineTrailing = dynamicDowncast<CSSGridLineValue>(trailing))
        return gridLineTrailing->line().isAuto();
    return isValueID(trailing, CSSValueAuto);
}

String ShorthandSerializerBase::serializeGridArea() const
{
    ASSERT(length() == 4);
    unsigned longhandsToSerialize = 4;
    if (canOmitTrailingGridAreaValue(longhandValue(1), longhandValue(3))) {
        --longhandsToSerialize;
        if (canOmitTrailingGridAreaValue(longhandValue(0), longhandValue(2))) {
            --longhandsToSerialize;
            if (canOmitTrailingGridAreaValue(longhandValue(0), longhandValue(1)))
                --longhandsToSerialize;
        }
    }
    return serializeLonghands(longhandsToSerialize, " / "_s);
}

String ShorthandSerializerBase::serializeGridRowColumn() const
{
    ASSERT(length() == 2);
    return serializeLonghands(canOmitTrailingGridAreaValue(longhandValue(0), longhandValue(1)) ? 1 : 2, " / "_s);
}

String ShorthandSerializerBase::serializeGridTemplate() const
{
    ASSERT(length() >= 3);

    auto rowsIndex = longhandIndex(0, CSSPropertyGridTemplateRows);
    auto columnsIndex = longhandIndex(1, CSSPropertyGridTemplateColumns);
    auto areasIndex = longhandIndex(2, CSSPropertyGridTemplateAreas);

    Ref rowsValue = longhandValue(rowsIndex);
    Ref columnsValue = longhandValue(columnsIndex);

    RefPtr areasValue = dynamicDowncast<CSSGridTemplateAreasValue>(longhandValue(areasIndex));
    if (!areasValue) {
        if (gridTemplateListIsNone(rowsValue) && gridTemplateListIsNone(columnsValue))
            return nameString(CSSValueNone);
        return serializeLonghands(2, " / "_s);
    }

    // Depending on the values of grid-template-rows and grid-template-columns, we may not
    // be able to completely represent them in this version of the grid-template shorthand.
    // We need to make sure that those values map to a value the syntax supports
    auto isValidExplicitTrackList = [&](const CSSValue& value) {
        auto* templateList = dynamicDowncast<CSSGridTemplateListValue>(value);
        if (!templateList)
            return false;
        return WTF::switchOn(templateList->list(),
            [](CSS::Keyword::None) {
                return false;
            },
            [](const CSS::GridSubgrid&) {
                return false;
            },
            [&](const CSS::GridTrackList& trackList) {
                auto hasAtLeastOneTrackSize = false;
                for (auto& track : trackList.value) {
                    auto success = WTF::switchOn(track,
                        [&](const CSS::GridLineNames&) {
                            return true;
                        },
                        [&](const CSS::GridTrackSize&) {
                            hasAtLeastOneTrackSize = true;
                            return true;
                        },
                        [&](const CSS::GridTrackRepeatFunction&) {
                            return false;
                        }
                    );
                    if (!success)
                        return false;
                }
                return hasAtLeastOneTrackSize;
            }
        );
    };

    // Make sure the longhands can be expressed in this version of the shorthand.

    RefPtr rowsTemplateListValue = dynamicDowncast<CSSGridTemplateListValue>(rowsValue);
    if (!rowsTemplateListValue)
        return String();

    bool isColumnsNone = gridTemplateListIsNone(columnsValue);
    if (!isColumnsNone && !isValidExplicitTrackList(columnsValue))
        return String();

    StringBuilder result;
    unsigned row = 0;
    bool validForShorthand = WTF::switchOn(rowsTemplateListValue->list(),
        [&](const CSS::Keyword::None&) {
            return false;
        },
        [&](const CSS::GridSubgrid&) {
            return false;
        },
        [&](const CSS::GridTrackList& trackList) {
            for (auto& track : trackList.value) {
                if (!result.isEmpty())
                    result.append(' ');

                bool validForShorthand = WTF::switchOn(track,
                    [&](const CSS::GridLineNames& lineNames) {
                        CSS::serializationForCSS(result, m_serializationContext, lineNames);
                        return true;
                    },
                    [&](const CSS::GridTrackSize& trackSize) {
                        result.append('"', areasValue->stringForRow(row), '"');
                        row++;

                        if (!trackSize.isAuto()) {
                            result.append(' ');
                            CSS::serializationForCSS(result, m_serializationContext, trackSize);
                        }
                        return true;
                    },
                    [&](const CSS::GridTrackRepeatFunction&) {
                        return false;
                    }
                );
                if (!validForShorthand)
                    return false;
            }
            // The shorthand gives every row of areas a size, so with fewer sizes than rows it cannot say the same.
            return row >= areasValue->areas().map.rowCount;
        }
    );
    if (!validForShorthand)
        return String();

    if (!isColumnsNone)
        result.append(" / "_s, serializeLonghandValue(columnsIndex));

    return result.toString();
}

String ShorthandSerializerBase::serializeOffset() const
{
    auto positionIndex = longhandIndex(0, CSSPropertyOffsetPosition);
    auto pathIndex = longhandIndex(1, CSSPropertyOffsetPath);
    auto distanceIndex = longhandIndex(2, CSSPropertyOffsetDistance);
    auto rotateIndex = longhandIndex(3, CSSPropertyOffsetRotate);
    auto anchorIndex = longhandIndex(4, CSSPropertyOffsetAnchor);

    bool includeDistance = !isLonghandInitialValue(distanceIndex);
    bool includeRotate = !isLonghandInitialValue(rotateIndex);
    bool includePath = includeDistance || includeRotate || !isLonghandInitialValue(pathIndex);
    bool includePosition = !includePath || !isLonghandInitialValue(positionIndex);
    bool includeAnchor = !isLonghandInitialValue(anchorIndex);

    if (!includeDistance && !includeRotate && !includeAnchor) {
        if (includePosition && includePath)
            return serializeLonghands(2);
        if (includePosition)
            return serializeLonghandValue(positionIndex);
        ASSERT(includePath);
        return serializeLonghandValue(pathIndex);
    }

    auto position = includePosition ? serializeLonghandValue(positionIndex) : String();
    auto pathSeparator = includePosition && includePath ? " "_s : ""_s;
    auto path = includePath ? serializeLonghandValue(pathIndex) : String();
    auto distanceSeparator = includeDistance ? " "_s : ""_s;
    auto distance = includeDistance ? serializeLonghandValue(distanceIndex) : String();
    auto rotateSeparator = includeRotate ? " "_s : ""_s;
    auto rotate = includeRotate ? serializeLonghandValue(rotateIndex) : String();
    auto anchorSeparator = includeAnchor ? " / "_s : ""_s;
    auto anchor = includeAnchor ? serializeLonghandValue(anchorIndex) : String();

    return makeString(position,
        pathSeparator, path,
        distanceSeparator, distance,
        rotateSeparator, rotate,
        anchorSeparator, anchor);
}

String ShorthandSerializerBase::serializePageBreak() const
{
    auto keyword = longhandValueID(0);
    switch (keyword) {
    case CSSValuePage:
        return nameString(CSSValueAlways);
    case CSSValueAuto:
    case CSSValueAvoid:
    case CSSValueLeft:
    case CSSValueRight:
        return nameString(keyword);
    default:
        return String();
    }
}

String ShorthandSerializerBase::serializePositionTry() const
{
    auto positionTryOrderIndex = longhandIndex(0, CSSPropertyPositionTryOrder);
    auto positionTryFallbacksIndex = longhandIndex(1, CSSPropertyPositionTryFallbacks);

    auto positionTryFallbacksSerialization = serializeLonghandValue(positionTryFallbacksIndex);
    if (isLonghandInitialValue(positionTryOrderIndex))
        return positionTryFallbacksSerialization;

    return makeString(serializeLonghandValue(positionTryOrderIndex), " "_s, positionTryFallbacksSerialization);
}

String ShorthandSerializerBase::serializeLineClamp() const
{
    // line-clamp: none | [ <integer [1,∞]> || auto || <'block-ellipsis'> ] -webkit-legacy?
    // https://drafts.csswg.org/css-overflow-4/#propdef-line-clamp
    Ref maxLines = longhandValue(longhandIndex(0, CSSPropertyMaxLines));
    Ref blockEllipsis = longhandValue(longhandIndex(1, CSSPropertyBlockEllipsis));
    auto continueValue = longhandValueID(longhandIndex(2, CSSPropertyContinue));

    bool maxLinesIsAuto = isValueID(maxLines, CSSValueAuto);
    bool blockEllipsisIsNoEllipsis = isValueID(blockEllipsis, CSSValueNoEllipsis);

    if (continueValue == CSSValueNormal) {
        if (maxLinesIsAuto && blockEllipsisIsNoEllipsis)
            return nameString(CSSValueNone);
        return { };
    }
    // line-clamp cannot set continue to discard.
    if (continueValue != CSSValueCollapse && continueValue != CSSValueWebkitLegacy)
        return { };

    // max-lines is auto, a number, or a number and auto (consumeMaxLines).
    RefPtr<const CSSValue> count;
    bool hasAuto = maxLinesIsAuto;
    if (RefPtr list = dynamicDowncast<CSSValueList>(maxLines)) {
        if (list->size() != 2)
            return { };
        count = list->item(0);
        hasAuto = true;
    } else if (!maxLinesIsAuto)
        count = maxLines.ptr();

    StringBuilder result;
    auto append = [&](const String& part) {
        if (!result.isEmpty())
            result.append(' ');
        result.append(part);
    };

    if (count)
        append(count->cssText(m_serializationContext));
    // Without a number, auto is what tells line-clamp from none, unless block-ellipsis is given instead.
    if (hasAuto && (count || !blockEllipsisIsNoEllipsis))
        append(nameString(CSSValueAuto));
    // ellipsis is the value line-clamp gives block-ellipsis when it is left out.
    if (!isValueID(blockEllipsis, CSSValueEllipsis))
        append(blockEllipsis->cssText(m_serializationContext));
    if (continueValue == CSSValueWebkitLegacy)
        append(nameString(CSSValueWebkitLegacy));

    if (result.isEmpty())
        return nameString(CSSValueAuto);
    return result.toString();
}

String ShorthandSerializerBase::serializeTextAlignAll() const
{
    // text-align-all: start | end | left | right | center | justify | match-parent
    // Its one longhand is text-align, whose other values text-align-all cannot write.
    switch (auto value = longhandValueID(longhandIndex(0, CSSPropertyTextAlign))) {
    case CSSValueStart:
    case CSSValueEnd:
    case CSSValueLeft:
    case CSSValueRight:
    case CSSValueCenter:
    case CSSValueJustify:
    case CSSValueMatchParent:
        return nameString(value);
    default:
        return { };
    }
}

String ShorthandSerializerBase::serializeTextBox() const
{
    auto textBoxTrim = longhandValueID(0);
    Ref textBoxEdge = longhandValue(longhandIndex(1, CSSPropertyTextBoxEdge));
    auto textBoxEdgeIsAuto = isValueID(textBoxEdge, CSSValueAuto);

    if (textBoxTrim == CSSValueNone && textBoxEdgeIsAuto)
        return nameString(CSSValueNormal);

    if (textBoxEdgeIsAuto)
        return nameLiteral(textBoxTrim);

    if (textBoxTrim == CSSValueTrimBoth)
        return textBoxEdge->cssText(m_serializationContext);

    return makeString(nameLiteral(textBoxTrim), ' ', textBoxEdge->cssText(m_serializationContext));
}

String ShorthandSerializerBase::serializeTextSpacing() const
{
    // text-spacing: none | auto | [ <'text-spacing-trim'> || <'text-autospace'> ]
    auto trim = longhandValueID(longhandIndex(0, CSSPropertyTextSpacingTrim));
    Ref autospace = longhandValue(longhandIndex(1, CSSPropertyTextAutospace));

    bool trimIsAuto = trim == CSSValueAuto;
    bool autospaceIsAuto = isValueID(autospace, CSSValueAuto);
    if (trimIsAuto && autospaceIsAuto)
        return nameString(CSSValueAuto);
    // The shorthand has no way to set only one of its longhands to auto.
    if (trimIsAuto || autospaceIsAuto)
        return { };

    if (trim == CSSValueSpaceAll && isValueID(autospace, CSSValueNoAutospace))
        return nameString(CSSValueNone);
    if (isValueID(autospace, CSSValueNormal))
        return nameString(trim);
    if (trim == CSSValueNormal)
        return autospace->cssText(m_serializationContext);
    return makeString(nameLiteral(trim), ' ', autospace->cssText(m_serializationContext));
}

String ShorthandSerializerBase::serializeTextWrap() const
{
    auto mode = longhandValueID(0);
    auto style = longhandValueID(1);

    if (style == CSSValueAuto)
        return nameString(mode);
    if (mode == CSSValueWrap)
        return nameString(style);

    return makeString(nameLiteral(mode), ' ', nameLiteral(style));
}

String ShorthandSerializerBase::serializeSingleAnimationRange(const CSSValue& value, Style::SingleAnimationRangeType type, CSSValueID startValueID) const
{
    auto isDefault = [](const auto& primitiveValue, auto type) {
        if (!primitiveValue)
            return false;
        return WTF::switchOn(*primitiveValue,
            [](const CSSPrimitiveValue::Calc&) {
                return false;
            },
            [type](const CSSPrimitiveValue::Raw& raw) {
                if (raw.unit != CSSUnitType::CSS_PERCENTAGE)
                    return false;
                if (type == Style::SingleAnimationRangeType::Start)
                    return raw.value == 0;
                return raw.value == 100;
            }
        );
    };

    auto isRangeOffset = [](const auto& value) {
        return value.isLength() || value.isPercentage() || value.isCalculatedPercentageWithLength();
    };

    if (RefPtr pair = dynamicDowncast<CSSValuePair>(value)) {
        bool isSameNameAsStart = isValueID(pair->first(), startValueID);
        bool isStartValue = type == Style::SingleAnimationRangeType::Start;
        bool isDefaultValue = isDefault(dynamicDowncast<CSSPrimitiveValue>(pair->second()), type);
        if (isDefaultValue && (isStartValue || !isSameNameAsStart))
            return nameLiteral(valueID(pair->first()));
        return pair->cssText(m_serializationContext);
    }
    if (RefPtr primitiveValue = dynamicDowncast<CSSPrimitiveValue>(value)) {
        if (isRangeOffset(*primitiveValue)) {
            // An end offset that is the default (100%) is omitted, as the start's 0% is not.
            if (type == Style::SingleAnimationRangeType::End && isDefault(primitiveValue, type))
                return emptyString();
            return primitiveValue->cssText(m_serializationContext);
        }
    } else if (RefPtr keywordValue = dynamicDowncast<CSSKeywordValue>(value)) {
        bool isNormal = keywordValue->valueID() == CSSValueNormal;
        bool isSameNameAsStart = keywordValue->valueID() == startValueID;
        bool isStartValue = type == Style::SingleAnimationRangeType::Start;
        // `normal` as the end is the initial value only when the start has no range name; "entry" alone means
        // "entry entry 100%", so "entry normal" has to keep its end.
        bool startHasRangeName = startValueID != CSSValueInvalid && startValueID != CSSValueNormal;
        if (isNormal && !isStartValue && startHasRangeName)
            return nameLiteral(CSSValueNormal);
        if (isStartValue || (!isNormal && !isSameNameAsStart))
            return nameLiteral(keywordValue->valueID());
    }
    return emptyString();
}

String ShorthandSerializerBase::serializeAnimationRange() const
{
    StringBuilder builder;
    Ref startValue = longhandValue(0);
    Ref endValue = longhandValue(1);
    RefPtr startList = dynamicDowncast<CSSValueList>(startValue.ptr());
    RefPtr endList = dynamicDowncast<CSSValueList>(endValue.ptr());
    if (startList && endList) {
        if (startList->size() != endList->size())
            return emptyString();

        for (unsigned i = 0; i < startList->size(); i++) {
            RefPtr start = startList->item(i);
            RefPtr startPair = dynamicDowncast<const CSSValuePair>(start);
            auto startID = startPair ? valueID(startPair->first()) : valueID(start);

            auto serializedStart = serializeSingleAnimationRange(*start, Style::SingleAnimationRangeType::Start);
            auto serializedEnd = serializeSingleAnimationRange(protect(*endList->item(i)), Style::SingleAnimationRangeType::End, startID);
            builder.append(
                serializedEnd.isEmpty() ? serializedStart : makeString(serializedStart, ' ', serializedEnd),
                (i < startList->size() - 1) ? ", "_s : emptyString()
            );
        }
        return builder.toString();
    }

    RefPtr startPair = dynamicDowncast<CSSValuePair>(startValue.ptr());
    auto startID = startPair ? valueID(startPair->first()) : valueID(startValue);

    auto serializedStart = serializeSingleAnimationRange(startValue.get(), Style::SingleAnimationRangeType::Start);
    auto serializedEnd = serializeSingleAnimationRange(endValue.get(), Style::SingleAnimationRangeType::End, startID);
    if (serializedEnd.isEmpty())
        return serializedStart;
    return makeString(serializedStart, ' ', serializedEnd);
}

String ShorthandSerializerBase::serializeWhiteSpace() const
{
    auto whiteSpaceCollapse = longhandValueID(0);
    auto textWrapMode = longhandValueID(1);

    // Convert to backwards-compatible keywords if possible.
    if (whiteSpaceCollapse == CSSValueCollapse && textWrapMode == CSSValueWrap)
        return nameString(CSSValueNormal);
    if (whiteSpaceCollapse == CSSValuePreserve && textWrapMode == CSSValueNowrap)
        return nameString(CSSValuePre);
    if (whiteSpaceCollapse == CSSValuePreserve && textWrapMode == CSSValueWrap)
        return nameString(CSSValuePreWrap);
    if (whiteSpaceCollapse == CSSValuePreserveBreaks && textWrapMode == CSSValueWrap)
        return nameString(CSSValuePreLine);

    // Omit default longhand values.
    if (whiteSpaceCollapse == CSSValueCollapse)
        return nameString(textWrapMode);
    if (textWrapMode == CSSValueWrap)
        return nameString(whiteSpaceCollapse);

    return makeString(nameLiteral(whiteSpaceCollapse), ' ', nameLiteral(textWrapMode));
}

String serializeShorthandValue(const CSS::SerializationContext& context, const StyleProperties& properties, CSSPropertyID shorthand)
{
    return ShorthandSerializer(context, properties, shorthand).serialize();
}


}
