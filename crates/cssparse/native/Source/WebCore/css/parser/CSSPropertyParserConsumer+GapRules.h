// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/CSSPropertyNames.h>
#include <array>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/Ref.h>

namespace WebCore {

class CSSParserTokenRange;
class CSSValue;

namespace CSS {
struct PropertyParserState;
}

namespace CSSPropertyParserHelpers {

// Consumers for CSS Gap Decorations: https://drafts.csswg.org/css-gaps-1/
//
// The width, style and color of the rules in the gaps are lists: one value for each gap, repeated as often as it takes.
// Part of a list can be written with repeat(<integer>, ...), and one part with repeat(auto, ...), which fills whatever
// the values around it leave over.
//
// A list is kept as it was written: a comma separated CSSValueList, in which repeat() is a CSSFunctionValue whose first
// argument is the count, or the keyword auto. A single value outside of repeat() is not wrapped in a list. Nothing is
// expanded here, so a very large count costs no more than a small one.

// <'column-rule-width'> = <line-width-list> | <auto-line-width-list>
RefPtr<CSSValue> consumeGapRuleWidths(CSSParserTokenRange&, CSS::PropertyParserState&);

// <'column-rule-style'> = <line-style-list> | <auto-line-style-list>
RefPtr<CSSValue> consumeGapRuleStyles(CSSParserTokenRange&, CSS::PropertyParserState&);

// <'column-rule-color'> = <line-color-list> | <auto-line-color-list>
RefPtr<CSSValue> consumeGapRuleColors(CSSParserTokenRange&, CSS::PropertyParserState&);

struct GapRuleLists {
    Ref<CSSValue> widths;
    Ref<CSSValue> styles;
    Ref<CSSValue> colors;
};

// <'column-rule'> = <gap-rule-list> | <gap-auto-rule-list>, where a rule is <line-width> || <line-style> || <color>.
// A part that a rule leaves out gets its initial value, so the three lists always have the same shape.
std::optional<GapRuleLists> consumeGapRules(CSSParserTokenRange&, CSS::PropertyParserState&);

} // namespace CSSPropertyParserHelpers
} // namespace WebCore
