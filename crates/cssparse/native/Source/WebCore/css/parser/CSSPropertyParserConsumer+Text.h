// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <wtf/Forward.h>

namespace WebCore {

class CSSParserTokenRange;
class CSSValue;

namespace CSS {
struct PropertyParserState;
}

namespace CSSPropertyParserHelpers {

// Consumers for CSS Text Level 4 properties whose specified value the generated grammar cannot write.

// <'hyphenate-limit-chars'> = [ auto | <integer [1,∞]> ]{1,3}
// https://drafts.csswg.org/css-text-4/#propdef-hyphenate-limit-chars
RefPtr<CSSValue> consumeHyphenateLimitChars(CSSParserTokenRange&, CSS::PropertyParserState&);

// <'word-space-transform'> = none | [ space | ideographic-space ] && auto-phrase?
// https://drafts.csswg.org/css-text-4/#word-space-transform
RefPtr<CSSValue> consumeWordSpaceTransform(CSSParserTokenRange&, CSS::PropertyParserState&);

} // namespace CSSPropertyParserHelpers
} // namespace WebCore
