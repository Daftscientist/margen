/*
 * Copyright (C) 2004, 2005, 2007, 2008 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2004, 2005, 2006 Rob Buis <buis@kde.org>
 * Copyright (C) Research In Motion Limited 2010. All rights reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include "config.h"
#include "SVGAngleValue.h"

#include "ExceptionOr.h"
#include "SVGParserUtilities.h"
#include <wtf/MathExtras.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/dtoa.h>
#include <wtf/text/FastCharacterComparison.h>
#include <wtf/text/MakeString.h>
#include <wtf/text/StringConcatenateNumbers.h>
#include <wtf/text/StringParsingBuffer.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(SVGAngleValue);

// Converts in double and clamps: a large angle in another unit can be more than a float holds, and SVG has no infinite angles.
static float finiteAngle(double value)
{
    return clampTo<float>(value);
}

float SVGAngleValue::value() const
{
    switch (m_unitType) {
    case SVG_ANGLETYPE_GRAD:
        return finiteAngle(grad2deg(static_cast<double>(m_valueInSpecifiedUnits)));
    case SVG_ANGLETYPE_RAD:
        return finiteAngle(rad2deg(static_cast<double>(m_valueInSpecifiedUnits)));
    case SVG_ANGLETYPE_TURN:
        return finiteAngle(turn2deg(static_cast<double>(m_valueInSpecifiedUnits)));
    case SVG_ANGLETYPE_UNSPECIFIED:
    case SVG_ANGLETYPE_UNKNOWN:
    case SVG_ANGLETYPE_DEG:
        return m_valueInSpecifiedUnits;
    }
    ASSERT_NOT_REACHED();
    return 0;
}

void SVGAngleValue::setValue(float value)
{
    switch (m_unitType) {
    case SVG_ANGLETYPE_GRAD:
        m_valueInSpecifiedUnits = finiteAngle(deg2grad(static_cast<double>(value)));
        return;
    case SVG_ANGLETYPE_RAD:
        m_valueInSpecifiedUnits = finiteAngle(deg2rad(static_cast<double>(value)));
        return;
    case SVG_ANGLETYPE_TURN:
        m_valueInSpecifiedUnits = finiteAngle(deg2turn(static_cast<double>(value)));
        return;
    case SVG_ANGLETYPE_UNSPECIFIED:
    case SVG_ANGLETYPE_UNKNOWN:
    case SVG_ANGLETYPE_DEG:
        m_valueInSpecifiedUnits = value;
        return;
    }
    ASSERT_NOT_REACHED();
}

String SVGAngleValue::valueAsString() const
{
    // Written the way CSS writes numbers, like the lengths of SVG. Adding 0 turns -0 into 0.
    auto number = FormattedCSSNumber::create(m_valueInSpecifiedUnits + 0.f);
    switch (m_unitType) {
    case SVG_ANGLETYPE_DEG:
        return makeString(number, "deg"_s);
    case SVG_ANGLETYPE_RAD:
        return makeString(number, "rad"_s);
    case SVG_ANGLETYPE_TURN:
        return makeString(number, "turn"_s);
    case SVG_ANGLETYPE_GRAD:
        return makeString(number, "grad"_s);
    case SVG_ANGLETYPE_UNSPECIFIED:
    case SVG_ANGLETYPE_UNKNOWN:
        return makeString(number);
    }

    ASSERT_NOT_REACHED();
    return String();
}

template<typename CharacterType> static inline SVGAngleValue::Type NODELETE parseAngleType(StringParsingBuffer<CharacterType> buffer)
{
    switch (buffer.lengthRemaining()) {
    case 0:
        return SVGAngleValue::SVG_ANGLETYPE_UNSPECIFIED;
    case 3:
        if (compareCharacters(buffer.position(), 'd', 'e', 'g'))
            return SVGAngleValue::SVG_ANGLETYPE_DEG;
        if (compareCharacters(buffer.position(), 'r', 'a', 'd'))
            return SVGAngleValue::SVG_ANGLETYPE_RAD;
        break;
    case 4:
        if (compareCharacters(buffer.position(), 'g', 'r', 'a', 'd'))
            return SVGAngleValue::SVG_ANGLETYPE_GRAD;
        if (compareCharacters(buffer.position(), 't', 'u', 'r', 'n'))
            return SVGAngleValue::SVG_ANGLETYPE_TURN;
        break;
    }
    return SVGAngleValue::SVG_ANGLETYPE_UNKNOWN;
}

// parseNumber() refuses a number that is more than a float holds, and by rounding also the largest float as valueAsString()
// writes it. As an angle such a number is the largest one, as in CSS.
template<typename CharacterType> static std::optional<float> parseNumberTooLargeForFloat(StringParsingBuffer<CharacterType>& buffer)
{
    size_t length = 0;
    double value = parseDouble(buffer.span(), length);
    // The largest float has six digits when it is written, so it can come back a little smaller.
    constexpr double almostLargestFloat = std::numeric_limits<float>::max() * (1 - 1e-5);
    if (!length || std::abs(value) < almostLargestFloat)
        return std::nullopt;
    buffer += length;
    return finiteAngle(value);
}

ExceptionOr<void> SVGAngleValue::setValueAsString(const String& value)
{
    if (value.isEmpty()) {
        m_unitType = SVG_ANGLETYPE_UNSPECIFIED;
        return { };
    }

    return readCharactersForParsing(value, [&](auto buffer) -> ExceptionOr<void> {
        auto start = buffer;
        auto valueInSpecifiedUnits = parseNumber(buffer, SuffixSkippingPolicy::DontSkip);
        if (!valueInSpecifiedUnits) {
            buffer = start;
            valueInSpecifiedUnits = parseNumberTooLargeForFloat(buffer);
        }
        if (!valueInSpecifiedUnits)
            return Exception { ExceptionCode::SyntaxError };

        auto unitType = parseAngleType(buffer);
        if (unitType == SVGAngleValue::SVG_ANGLETYPE_UNKNOWN)
            return Exception { ExceptionCode::SyntaxError };

        m_unitType = unitType;
        m_valueInSpecifiedUnits = *valueInSpecifiedUnits;
        return { };
    });
}

ExceptionOr<void> SVGAngleValue::newValueSpecifiedUnits(unsigned short unitType, float valueInSpecifiedUnits)
{
    if (unitType == SVG_ANGLETYPE_UNKNOWN || unitType > SVG_ANGLETYPE_GRAD)
        return Exception { ExceptionCode::NotSupportedError };

    m_unitType = static_cast<Type>(unitType);
    m_valueInSpecifiedUnits = valueInSpecifiedUnits;
    return { };
}

ExceptionOr<void> SVGAngleValue::convertToSpecifiedUnits(unsigned short unitType)
{
    if (unitType == SVG_ANGLETYPE_UNKNOWN || m_unitType == SVG_ANGLETYPE_UNKNOWN || unitType > SVG_ANGLETYPE_GRAD)
        return Exception { ExceptionCode::NotSupportedError };

    if (unitType == m_unitType)
        return { };

    double value = m_valueInSpecifiedUnits;

    switch (m_unitType) {
    case SVG_ANGLETYPE_TURN:
        switch (unitType) {
        case SVG_ANGLETYPE_GRAD:
            m_valueInSpecifiedUnits = finiteAngle(turn2grad(value));
            break;
        case SVG_ANGLETYPE_UNSPECIFIED:
        case SVG_ANGLETYPE_DEG:
            m_valueInSpecifiedUnits = finiteAngle(turn2deg(value));
            break;
        case SVG_ANGLETYPE_RAD:
            m_valueInSpecifiedUnits = finiteAngle(deg2rad(turn2deg(value)));
            break;
        case SVG_ANGLETYPE_TURN:
        case SVG_ANGLETYPE_UNKNOWN:
            ASSERT_NOT_REACHED();
            break;
        }
        break;
    case SVG_ANGLETYPE_RAD:
        switch (unitType) {
        case SVG_ANGLETYPE_GRAD:
            m_valueInSpecifiedUnits = finiteAngle(rad2grad(value));
            break;
        case SVG_ANGLETYPE_UNSPECIFIED:
        case SVG_ANGLETYPE_DEG:
            m_valueInSpecifiedUnits = finiteAngle(rad2deg(value));
            break;
        case SVG_ANGLETYPE_TURN:
            m_valueInSpecifiedUnits = finiteAngle(deg2turn(rad2deg(value)));
            break;
        case SVG_ANGLETYPE_RAD:
        case SVG_ANGLETYPE_UNKNOWN:
            ASSERT_NOT_REACHED();
            break;
        }
        break;
    case SVG_ANGLETYPE_GRAD:
        switch (unitType) {
        case SVG_ANGLETYPE_RAD:
            m_valueInSpecifiedUnits = finiteAngle(grad2rad(value));
            break;
        case SVG_ANGLETYPE_UNSPECIFIED:
        case SVG_ANGLETYPE_DEG:
            m_valueInSpecifiedUnits = finiteAngle(grad2deg(value));
            break;
        case SVG_ANGLETYPE_TURN:
            m_valueInSpecifiedUnits = finiteAngle(grad2turn(value));
            break;
        case SVG_ANGLETYPE_GRAD:
        case SVG_ANGLETYPE_UNKNOWN:
            ASSERT_NOT_REACHED();
            break;
        }
        break;
    case SVG_ANGLETYPE_UNSPECIFIED:
        // Spec: For angles, a unitless value is treated the same as if degrees were specified.
    case SVG_ANGLETYPE_DEG:
        switch (unitType) {
        case SVG_ANGLETYPE_RAD:
            m_valueInSpecifiedUnits = finiteAngle(deg2rad(value));
            break;
        case SVG_ANGLETYPE_GRAD:
            m_valueInSpecifiedUnits = finiteAngle(deg2grad(value));
            break;
        case SVG_ANGLETYPE_TURN:
            m_valueInSpecifiedUnits = finiteAngle(deg2turn(value));
            break;
        case SVG_ANGLETYPE_UNSPECIFIED:
        case SVG_ANGLETYPE_DEG:
            break;
        case SVG_ANGLETYPE_UNKNOWN:
            ASSERT_NOT_REACHED();
            break;
        }
        break;
    case SVG_ANGLETYPE_UNKNOWN:
        ASSERT_NOT_REACHED();
        break;
    }

    m_unitType = static_cast<Type>(unitType);

    return { };
}

}
