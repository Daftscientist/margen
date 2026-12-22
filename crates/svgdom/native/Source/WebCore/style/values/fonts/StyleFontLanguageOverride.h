// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

#include <WebCore/StyleString.h>
#include <WebCore/StyleValueTypes.h>

namespace WebCore {
namespace Style {

// <'font-language-override'> = normal | <string>
// https://drafts.csswg.org/css-fonts-4/#font-language-override-prop
// The string is an OpenType language system tag. The parser has already dropped trailing spaces, which are not
// significant, so the computed value is the shortest form ("ENG " computes to "ENG").
// Margen keeps the value for the cascade, the computed style and animation; text shaping does not read it yet
// (docs/STUBS.md).
struct FontLanguageOverride : ValueOrKeyword<String, CSS::Keyword::Normal> {
    using Base::Base;

    bool isNormal() const { return isKeyword(); }
    bool isString() const { return isValue(); }
};

} // namespace Style
} // namespace WebCore

DEFINE_VARIANT_LIKE_CONFORMANCE(WebCore::Style::FontLanguageOverride)
