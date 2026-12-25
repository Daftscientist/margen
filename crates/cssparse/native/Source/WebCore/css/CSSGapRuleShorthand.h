// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <wtf/Forward.h>

namespace WebCore {

class CSSValue;

enum class GapRuleShorthandValues : bool {
    // As written: parts that have their initial value are left out.
    Specified,
    // As getComputedStyle() gives them: the width and the color are always there, the style unless it is none.
    Computed,
};

// The value of `column-rule`, `row-rule` or `rule` for the lists of its three longhands (see
// CSSPropertyParserConsumer+GapRules.h for their form). Null if the lists have different shapes, because no value of
// the shorthand gives such a set of longhands.
RefPtr<CSSValue> createGapRuleShorthandValue(const CSSValue& widths, const CSSValue& styles, const CSSValue& colors, GapRuleShorthandValues);

} // namespace WebCore
