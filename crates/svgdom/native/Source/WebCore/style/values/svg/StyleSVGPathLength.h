// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors
#pragma once

#include <WebCore/StylePrimitiveNumericTypes.h>
#include <WebCore/StyleValueTypes.h>

namespace WebCore {
namespace Style {

// <'path-length'> = none | <length [0,∞]>
// https://w3c.github.io/svgwg/svg2-draft/paths.html#PathLengthProperty
//
// The length the author gives the whole path; distances along it (dashes, startOffset of a text path) are scaled to it.
// The keyword `none` leaves the pathLength attribute in charge, so tryValue() is empty for it.
struct SVGPathLength : ValueOrKeyword<Length<CSS::NonnegativeUnzoomed>, CSS::Keyword::None> {
    using Base::Base;
};

} // namespace Style
} // namespace WebCore

DEFINE_VARIANT_LIKE_CONFORMANCE(WebCore::Style::SVGPathLength)
