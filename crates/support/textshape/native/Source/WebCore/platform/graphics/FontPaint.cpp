/*
 * Copyright (C) 2005-2023 Apple Inc. All rights reserved.
 * Copyright (C) 2006 Alexey Proskuryakov
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer. 
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution. 
 * 3.  Neither the name of Apple Inc. ("Apple") nor the names of
 *     its contributors may be used to endorse or promote products derived
 *     from this software without specific prior written permission. 
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE AND ITS CONTRIBUTORS "AS IS" AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

// Glyph outlines for painting: Font::pathForGlyph and its cache. They moved here from Font.cpp and GlyphMetricsMap.h,
// unchanged but for the cache's type, when Font went into the font crate (crates/textshape), and came back into that
// crate with the text drawing code once it could use the drawing vocabulary (paintlist), whose Path an outline is.
// The font holds the cache only as an opaque Font::GlyphPathCache.
//
// On the Skia port the outline itself is made by the paint backend (pixpaint's FontPaintSkia.cpp), which builds it as
// a Skia path; the backend installs the function that does it (setPlatformGlyphPathFunction) when it is installed.

#include "config.h"
#include "Font.h"

#include "GlyphMetricsMap.h"
#include "Path.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

template<> inline std::optional<Path> GlyphMetricsMap<std::optional<Path>>::unknownMetrics()
{
    return std::nullopt;
}

namespace {

// FIXME: Find a more efficient way to represent std::optional<Path>.
class GlyphPathMap final : public Font::GlyphPathCache {
    WTF_MAKE_TZONE_ALLOCATED_INLINE(GlyphPathMap);
public:
    GlyphMetricsMap<std::optional<Path>> paths;
};

} // namespace

Path Font::pathForGlyph(Glyph glyph) const
{
    if (m_glyphPathMap) {
        if (const auto& path = static_cast<GlyphPathMap&>(*m_glyphPathMap).paths.existingMetricsForGlyph(glyph))
            return *path;
    }
    auto path = platformPathForGlyph(glyph);
    if (!m_glyphPathMap)
        m_glyphPathMap = makeUnique<GlyphPathMap>();

    auto& paths = static_cast<GlyphPathMap&>(*m_glyphPathMap).paths;
    paths.setMetricsForGlyph(glyph, path);
    return *paths.existingMetricsForGlyph(glyph);
}

#if USE(SKIA)

static Font::PlatformGlyphPathFunction platformGlyphPathFunction;

void Font::setPlatformGlyphPathFunction(PlatformGlyphPathFunction function)
{
    platformGlyphPathFunction = function;
}

Path Font::platformPathForGlyph(Glyph glyph) const
{
    // Without a paint backend there is nothing to draw an outline with, and a glyph has none.
    if (!platformGlyphPathFunction)
        return { };
    return platformGlyphPathFunction(*this, glyph);
}

#endif // USE(SKIA)

} // namespace WebCore
