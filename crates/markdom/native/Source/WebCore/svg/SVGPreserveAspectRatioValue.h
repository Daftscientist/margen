/*
 * Copyright (C) 2004, 2005, 2008 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2004, 2005, 2006, 2007 Rob Buis <buis@kde.org>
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

#pragma once

#include <WebCore/PreserveAspectRatio.h>
#include <WebCore/SVGPropertyTraits.h>
#include <wtf/TZoneMalloc.h>

namespace IPC {
template<typename> struct ArgumentCoder;
}

namespace WebCore {

template<typename> class ExceptionOr;

// The preserveAspectRatio attribute value: the geometry (align, meet-or-slice, transformRect, getCTM) is the graphics value
// PreserveAspectRatio; this class adds parsing, serialization and the DOM setters.
class SVGPreserveAspectRatioValue : public PreserveAspectRatio {
    WTF_MAKE_TZONE_ALLOCATED(SVGPreserveAspectRatioValue);
public:
    SVGPreserveAspectRatioValue() = default;
    SVGPreserveAspectRatioValue(StringView);
    WEBCORE_EXPORT SVGPreserveAspectRatioValue(SVGPreserveAspectRatioType, SVGMeetOrSliceType);

    bool operator==(const SVGPreserveAspectRatioValue&) const = default;

    ExceptionOr<void> setAlign(unsigned short);
    ExceptionOr<void> setMeetOrSlice(unsigned short);

    bool parse(StringView);
    bool parse(StringParsingBuffer<Latin1Character>&, bool validate);
    bool parse(StringParsingBuffer<char16_t>&, bool validate);

    String valueAsString() const;

private:
    friend struct IPC::ArgumentCoder<SVGPreserveAspectRatioValue>;

    template<typename CharacterType> bool parseInternal(StringParsingBuffer<CharacterType>&, bool validate);
};

template<> struct SVGPropertyTraits<SVGPreserveAspectRatioValue> {
    static SVGPreserveAspectRatioValue initialValue() { return SVGPreserveAspectRatioValue(); }
    static SVGPreserveAspectRatioValue fromString(const String& string) { return SVGPreserveAspectRatioValue(string); }
    static std::optional<SVGPreserveAspectRatioValue> parse(const QualifiedName&, const String&) { ASSERT_NOT_REACHED(); return initialValue(); }
    static String toString(const SVGPreserveAspectRatioValue& type) { return type.valueAsString(); }
};

} // namespace WebCore
