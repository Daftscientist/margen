/*
 * Copyright (C) 2021 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <WebCore/ColorInterpolationMethod.h>
#include <wtf/Hasher.h>
#include <wtf/RefCounted.h>
#include <wtf/RefPtr.h>
#include <wtf/Vector.h>
#include <wtf/text/AtomString.h>
#include <wtf/text/TextStream.h>

namespace WebCore {

struct FontPaletteMix;

struct FontPalette {
    inline bool operator==(const FontPalette&) const;

    enum class Type : uint8_t {
        Normal,
        Light,
        Dark,
        Custom,
        Mix
    } type;

    // The name of the @font-palette-values rule when the type is Custom.
    AtomString identifier;
    // The palettes to mix when the type is Mix, null otherwise.
    RefPtr<const FontPaletteMix> mix { };
};

// palette-mix(): palettes blended color by color. It is shared by reference between the font descriptions that use it.
// https://drafts.csswg.org/css-fonts-4/#funcdef-palette-mix
struct FontPaletteMix : RefCounted<FontPaletteMix> {
    struct Component {
        FontPalette palette;
        double percentage; // 0 to 100. The percentages need not add up to 100.

        bool operator==(const Component&) const = default;
    };

    static Ref<const FontPaletteMix> create(ColorInterpolationMethod interpolationMethod, Vector<Component>&& components)
    {
        return adoptRef(*new FontPaletteMix(interpolationMethod, WTF::move(components)));
    }

    bool operator==(const FontPaletteMix& other) const
    {
        return interpolationMethod == other.interpolationMethod && components == other.components;
    }

    const ColorInterpolationMethod interpolationMethod;
    const Vector<Component> components;

private:
    FontPaletteMix(ColorInterpolationMethod interpolationMethod, Vector<Component>&& components)
        : interpolationMethod { interpolationMethod }
        , components { WTF::move(components) }
    {
    }
};

inline bool FontPalette::operator==(const FontPalette& other) const
{
    if (type != other.type)
        return false;
    if (type == Type::Custom)
        return identifier == other.identifier;
    if (type == Type::Mix)
        return mix == other.mix || *mix == *other.mix;
    return true;
}

inline void add(Hasher& hasher, const FontPalette& request)
{
    add(hasher, request.type);
    if (request.type == FontPalette::Type::Custom)
        add(hasher, request.identifier);
    if (request.type == FontPalette::Type::Mix) {
        add(hasher, request.mix->interpolationMethod);
        for (auto& component : request.mix->components) {
            add(hasher, component.palette);
            add(hasher, component.percentage);
        }
    }
}

inline TextStream& operator<<(TextStream& ts, const FontPalette& fontPalette)
{
    switch (fontPalette.type) {
    case FontPalette::Type::Normal:
        ts << "normal"_s;
        break;
    case FontPalette::Type::Light:
        ts << "light"_s;
        break;
    case FontPalette::Type::Dark:
        ts << "dark"_s;
        break;
    case FontPalette::Type::Custom:
        ts << "custom: "_s << fontPalette.identifier;
        break;
    case FontPalette::Type::Mix:
        ts << "palette-mix(in "_s << fontPalette.mix->interpolationMethod;
        for (auto& component : fontPalette.mix->components)
            ts << ", "_s << component.palette << ' ' << component.percentage << '%';
        ts << ')';
        break;
    }
    return ts;
}

}
