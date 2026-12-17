// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include "StyleExtractorState.h"
#include <wtf/Forward.h>
namespace WebCore {
class CSSValue;
namespace CSS { struct SerializationContext; }
namespace Style {
class ComputedStyleSerializer {
public:
    static RefPtr<CSSValue> propertyValue(const ComputedStyle&, CSSPropertyID, CSSValuePool&, bool allowVisitedStyle = false);
    static WTF::String propertyValueSerialization(const ComputedStyle&, CSSPropertyID, const CSS::SerializationContext&, CSSValuePool&, bool allowVisitedStyle = false);
    static RefPtr<CSSValue> propertyValue(ExtractorState&, CSSPropertyID);
    static WTF::String propertyValueSerialization(ExtractorState&, CSSPropertyID, const CSS::SerializationContext&);
    static void appendPropertyValueSerialization(ExtractorState&, StringBuilder&, const CSS::SerializationContext&, CSSPropertyID);
    static RefPtr<CSSValue> customPropertyValue(const ComputedStyle&, const AtomString&, CSSValuePool&);
    static WTF::String customPropertyValueSerialization(const ComputedStyle&, const AtomString&, const CSS::SerializationContext&);
};
} // namespace Style
} // namespace WebCore
