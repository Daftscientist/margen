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

#pragma once

#include "CSSPropertyNames.h"
#include "CSSSerializationContext.h"
#include "CSSValue.h"
#include "StylePropertyShorthand.h"
#include <array>
#include <type_traits>
#include <wtf/Forward.h>
#include <wtf/RefPtr.h>

namespace WebCore {

namespace Style {
enum class SingleAnimationRangeType : bool;
}

class StyleProperties;

constexpr unsigned maxShorthandLength = 18; // FIXME: Generate this from CSSProperties.json.

class ShorthandSerializerBase {
public:
    template<typename PropertiesType> explicit ShorthandSerializerBase(const CSS::SerializationContext&, const PropertiesType&, CSSPropertyID shorthandID);
    String serialize();

private:
    struct Longhand {
        CSSPropertyID property;
        CSSValue& value;
    };
    struct LonghandIteratorBase {
        void NODELETE operator++() { ++index; }
        bool NODELETE operator==(std::nullptr_t) const { return index >= serializer.length(); }
        const ShorthandSerializerBase& serializer;
        unsigned index { 0 };
    };
    struct LonghandIterator : LonghandIteratorBase {
        Longhand NODELETE operator*() const { return { serializer.longhand(index) }; }
    };
    struct LonghandValueIterator : LonghandIteratorBase {
        CSSValue& NODELETE operator*() const { return { serializer.longhandValue(index) }; }
    };
    template<typename IteratorType> struct LonghandRange {
        IteratorType NODELETE begin() const { return { { serializer } }; }
        static constexpr std::nullptr_t NODELETE end() { return nullptr; }
        unsigned NODELETE size() const { return serializer.length(); }
        const ShorthandSerializerBase& serializer;
    };

    static bool isInitialValue(Longhand);
    String serializeValue(Longhand) const;

    unsigned NODELETE length() const { return m_shorthand.length(); }
    Longhand NODELETE longhand(unsigned index) const { return { longhandProperty(index), longhandValue(index) }; }
    CSSPropertyID NODELETE longhandProperty(unsigned index) const { return m_shorthand.properties()[index]; }
    CSSValue& longhandValue(unsigned index) const;

    unsigned longhandIndex(unsigned index, CSSPropertyID) const;

    LonghandRange<LonghandIterator> NODELETE longhands() const { return { *this }; }
    LonghandRange<LonghandValueIterator> NODELETE longhandValues() const { return { *this }; }

    CSSValueID longhandValueID(unsigned index) const;
    bool isLonghandValueID(unsigned index, CSSValueID valueID) const { return longhandValueID(index) == valueID; }
    bool isLonghandValueNone(unsigned index) const { return isLonghandValueID(index, CSSValueNone); }
    bool isLonghandInitialValue(unsigned index) const { return isInitialValue(longhand(index)); }
    String serializeLonghandValue(unsigned index) const;

    bool subsequentLonghandsHaveInitialValues(unsigned index) const;

    // The StyleProperties overload is the specified-value path. The template is the computed-value
    // path (Style::Extractor); it must never win for a StyleProperties subclass such as MutableStyleProperties.
    template<typename PropertiesType> requires (!std::is_base_of_v<StyleProperties, PropertiesType>) bool commonSerializationChecks(const PropertiesType&);
    bool commonSerializationChecks(const StyleProperties&);

    String serializeLonghands() const;
    String serializeLonghands(unsigned lengthLimit, ASCIILiteral separator = " "_s) const;
    String serializeLonghandsOmittingInitialValues() const;
    String serializeListStyle() const;
    String serializeColumns() const;
    String serializeLonghandsOmittingTrailingInitialValue(ASCIILiteral separator = " "_s) const;

    String serializeCommonValue() const;
    String serializeCommonValue(unsigned startIndex, unsigned count) const;
    String serializePair() const;
    String serializeGapRule() const;
    String serializeGapRuleInsetPair() const;
    String serializeGapRuleInset() const;
    bool longhandsAreEqualInBothAxes(unsigned longhandsPerAxis) const;
    String serializeQuad() const;

    String serializeLayered() const;
    String serializeCoordinatingListPropertyGroup() const;

    String serializeBorder(unsigned sectionLength) const;
    String serializeBorderImage() const;
    String serializeMaskBorder() const;
    String serializeBorderRadius() const;
    String serializeBreakInside() const;
    String serializeColumnBreak() const;
    String serializeFont() const;
    String serializeFontSynthesis() const;
    String serializeFontVariant() const;
    String serializeGrid() const;
    String serializeGridArea() const;
    String serializeGridRowColumn() const;
    String serializeGridTemplate() const;
    String serializeOffset() const;
    String serializePageBreak() const;
    String serializePositionTry() const;
    String serializeLineClamp() const;
    String serializeTextAlignAll() const;
    String serializeTextBox() const;
    String serializeTextSpacing() const;
    String serializeTextWrap() const;
    String serializeWhiteSpace() const;
    String serializeAnimationRange() const;
    String serializeSingleAnimationRange(const CSSValue&, Style::SingleAnimationRangeType, CSSValueID = CSSValueInvalid) const;

    StylePropertyShorthand m_shorthand;
    std::array<RefPtr<CSSValue>, maxShorthandLength> m_longhandValues;
    String m_result;
    const CSS::SerializationContext& m_serializationContext;
    bool m_commonSerializationChecksSuppliedResult { false };
};

template<typename PropertiesType>
inline ShorthandSerializerBase::ShorthandSerializerBase(const CSS::SerializationContext& serializationContext, const PropertiesType& properties, CSSPropertyID shorthandID)
    : m_shorthand(shorthandForProperty(shorthandID))
    , m_serializationContext(serializationContext)
    , m_commonSerializationChecksSuppliedResult(commonSerializationChecks(properties))
{
}

template<typename PropertiesType> requires (!std::is_base_of_v<StyleProperties, PropertiesType>)
inline bool ShorthandSerializerBase::commonSerializationChecks(const PropertiesType& properties)
{
    ASSERT(length() && length() <= maxShorthandLength);

    ASSERT(m_shorthand.id() != CSSPropertyAll);

    for (unsigned i = 0; i < length(); ++i) {
        auto longhandValue = properties.propertyValue(longhandProperty(i));
        if (!longhandValue) {
            m_result = emptyString();
            return true;
        }
        m_longhandValues[i] = longhandValue;
    }

    return false;
}

// Property acquisition is instantiated by the owning layer; serialization of the
// acquired CSS values remains shared in the CSS model.
template<typename PropertiesType> class ShorthandSerializer final : public ShorthandSerializerBase {
public:
    ShorthandSerializer(const CSS::SerializationContext& context, const PropertiesType& properties, CSSPropertyID shorthand)
        : ShorthandSerializerBase(context, properties, shorthand)
    {
    }
};

String serializeShorthandValue(const CSS::SerializationContext&, const StyleProperties&, CSSPropertyID);

} // namespace WebCore
