/*
 * Copyright (C) 2024 Igalia S.L.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

// The Skia painting half of Font and FontCascade: glyph outlines as Skia paths and drawing glyphs through
// GraphicsContextSkia. They moved here from FontSkia.cpp and FontCascadeSkia.cpp when those went into the font crate
// (crates/textshape), which draws nothing; PathSkia and GraphicsContextSkia are painting code above it. The outline
// function was Font::platformPathForGlyph; the font crate now defines that and asks the function the Skia backend
// installs (installSkiaGlyphPaths, called by installSkiaPaintBackend).

#include "config.h"
#include "FontCascade.h"

#if USE(SKIA)
#include "Font.h"
#include "FontSkia.h"
#include "GraphicsContextSkia.h"
#include "Path.h"
#include "PathSkia.h"
#include "SkiaPaintBackend.h"
#include <skia/core/SkFont.h>

namespace WebCore {

static Path skiaPathForGlyph(const Font& font, Glyph glyph)
{
    auto* skFont = skiaFont(font);
    if (!skFont)
        return { };
    if (auto skPath = skFont->getPath(glyph))
        return { PathSkia::create(WTF::move(*skPath)) };

    return { };
}

void installSkiaGlyphPaths()
{
    Font::setPlatformGlyphPathFunction(skiaPathForGlyph);
}

void FontCascade::drawGlyphs(GraphicsContext& graphicsContext, const Font& font, std::span<const GlyphBufferGlyph> glyphs, std::span<const GlyphBufferAdvance> advances, const FloatPoint& position, FontSmoothingMode smoothingMode)
{
    auto blob = buildTextBlob(font, glyphs, advances, smoothingMode);
    if (!blob)
        return;

    static_cast<GraphicsContextSkia*>(&graphicsContext)->drawSkiaText(blob, SkFloatToScalar(position.x()), SkFloatToScalar(position.y()),
        enableAntialiasing(font, smoothingMode), font.platformData().orientation() == FontOrientation::Vertical);
}

bool FontCascade::canUseGlyphDisplayList(const Style::ComputedStyle&)
{
    return true;
}

} // namespace WebCore

#endif // USE(SKIA)
