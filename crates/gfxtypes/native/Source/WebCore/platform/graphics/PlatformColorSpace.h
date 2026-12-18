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

#if USE(CG)
#include <wtf/RetainPtr.h>
typedef struct CGColorSpace* CGColorSpaceRef;
#else
#include <optional>
#include <wtf/RefPtr.h>
#include <wtf/ThreadSafeRefCounted.h>
#endif

namespace WebCore {

#if USE(CG)

using PlatformColorSpace = RetainPtr<CGColorSpaceRef>;
using PlatformColorSpaceValue = CGColorSpaceRef;

#else

// A colour space as a value: one of the named spaces, or (with Skia) a space only the paint backend can describe, such as the one an
// image's ICC profile gives. The named spaces compare by name; a backend's own space is compared by the backend. With Skia this used to be
// the SkColorSpace itself; the Skia paint backend (pixpaint, skia/SkiaConversions.cpp) now converts between the two.
class PlatformColorSpace {
public:
    enum class Name : uint8_t {
        SRGB,
        LinearSRGB,
#if ENABLE(DESTINATION_COLOR_SPACE_DISPLAY_P3)
        DisplayP3,
        LinearDisplayP3,
#endif
        // A space the paint backend made (custom()).
        Custom,
    };

    // A paint backend's own colour space object.
    class Custom : public ThreadSafeRefCounted<Custom> {
    public:
        virtual ~Custom() = default;
        virtual bool equals(const Custom&) const = 0;
    };

    PlatformColorSpace(Name name)
        : m_name { name }
    {
    }

    explicit PlatformColorSpace(Ref<const Custom>&& custom)
        : m_name { Name::Custom }
        , m_custom { WTF::move(custom) }
    {
    }

    Name get() const { return m_name; }
    const Custom* custom() const { return m_custom.get(); }

    friend bool operator==(const PlatformColorSpace& a, const PlatformColorSpace& b)
    {
        if (a.m_name != b.m_name)
            return false;
        return a.m_name != Name::Custom || a.m_custom->equals(*b.m_custom);
    }

private:
    Name m_name;
    RefPtr<const Custom> m_custom;
};
using PlatformColorSpaceValue = PlatformColorSpace::Name;

#endif

}
