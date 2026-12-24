/*
 * Copyright (C) 2024 Igalia S.L.
 * Copyright (c) 2026 Margen contributors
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

// Drawing a font's glyphs with Skia: the Skia port's Font::buildTextBlob and Font::enableAntialiasing
// (skia/FontSkia.cpp), as functions of the Skia font backend now that Font names no Skia type. The rest of
// skia/FontSkia.cpp (metrics, advances, bounds) is SkiaFontFace (SkiaFontFace.cpp).

#include "config.h"
#include "FontSkia.h"

#if USE(SKIA)

#include "Font.h"
#include "SkiaFontBackend.h"
#include <wtf/StdLibExtras.h>

namespace WebCore {

static inline SkFont::Edging edgingForFontSmoothingMode(const SkFont& font, FontSmoothingMode smoothingMode)
{
    switch (smoothingMode) {
    case FontSmoothingMode::Auto:
        return font.getEdging();
    case FontSmoothingMode::Antialiased:
        return SkFont::Edging::kAntiAlias;
    case FontSmoothingMode::SubpixelAntialiased:
        return SkFont::Edging::kSubpixelAntiAlias;
    case FontSmoothingMode::None:
        return SkFont::Edging::kAlias;
    }

    RELEASE_ASSERT_NOT_REACHED();
}

const SkFont* skiaFont(const Font& font)
{
    auto* face = SkiaFontFace::faceIfSkia(font.platformData());
    return face ? &face->skFont() : nullptr;
}

// The glyphs of upright vertical text, each sheared down to the right about the middle of its advance, as CSS Writing Modes
// wants a synthetic oblique in vertical text. A text blob can place a glyph with a rotation and a scale, and an SkFont can
// stretch and shear along the baseline. The shear by `skew` down the page is the product of the two:
//
//   | 1     0 |   | 1     -skew |   | 1   skew / (1 + skew * skew) |
//   | skew  1 | = | skew   1    | * | 0   1 / (1 + skew * skew)    |
static sk_sp<SkTextBlob> buildVerticalObliqueTextBlob(const SkFont& font, SkFont::Edging edging, float skew, std::span<const GlyphBufferGlyph> glyphs, std::span<const GlyphBufferAdvance> advances)
{
    Vector<SkGlyphID, 64> glyphIDs(glyphs.size());
    for (size_t i = 0; i < glyphs.size(); ++i)
        glyphIDs[i] = glyphs[i];
    Vector<SkScalar, 64> widths(glyphs.size());
    skiaGlyphAdvances(font, glyphIDs.span(), widths.mutableSpan());

    auto squaredLength = 1 + skew * skew;
    SkFont stretchedFont = font;
    stretchedFont.setEdging(edging);
    stretchedFont.setSize(font.getSize() / squaredLength);
    stretchedFont.setScaleX(font.getScaleX() * squaredLength);
    stretchedFont.setSkewX(skew);

    SkTextBlobBuilder builder;
    const auto& buffer = builder.allocRunRSXform(stretchedFont, glyphs.size());
    auto bufferGlyphs = unsafeMakeSpan<SkGlyphID>(buffer.glyphs, glyphs.size());
    auto bufferTransforms = unsafeMakeSpan<SkRSXform>(buffer.xforms(), glyphs.size());

    FloatSize glyphPosition;
    for (size_t i = 0; i < glyphs.size(); ++i) {
        glyphPosition += advances[i];
        bufferGlyphs[i] = glyphIDs[i];
        bufferTransforms[i] = SkRSXform::Make(1, skew, glyphPosition.height(), glyphPosition.width() - skew * widths[i] / 2);
    }

    return builder.make();
}

sk_sp<SkTextBlob> buildTextBlob(const Font& webFont, std::span<const GlyphBufferGlyph> glyphs, std::span<const GlyphBufferAdvance> advances, FontSmoothingMode smoothingMode)
{
    auto* skFont = skiaFont(webFont);
    if (!skFont || !webFont.platformData().size() || !glyphs.size())
        return nullptr;

    const auto& font = *skFont;
    auto edging = webFont.allowsAntialiasing() ? edgingForFontSmoothingMode(font, smoothingMode) : SkFont::Edging::kAlias;
    bool isVertical = webFont.platformData().orientation() == FontOrientation::Vertical;

    if (auto* face = SkiaFontFace::faceIfSkia(webFont.platformData()); isVertical && face->verticalObliqueSkew())
        return buildVerticalObliqueTextBlob(font, edging, face->verticalObliqueSkew(), glyphs, advances);

    SkTextBlobBuilder builder;
    const auto& buffer = [&]() {
        if (font.getEdging() == edging)
            return isVertical ? builder.allocRunPos(font, glyphs.size()) : builder.allocRunPosH(font, glyphs.size(), 0);

        SkFont copiedFont = font;
        copiedFont.setEdging(edging);
        return isVertical ? builder.allocRunPos(copiedFont, glyphs.size()) : builder.allocRunPosH(copiedFont, glyphs.size(), 0);
    }();

    auto bufferGlyphs = unsafeMakeSpan<SkGlyphID>(buffer.glyphs, glyphs.size());
    auto bufferPositions = unsafeMakeSpan<SkScalar>(buffer.pos, glyphs.size() * (isVertical ? 2 : 1));

    FloatSize glyphPosition;
    for (size_t i = 0; i < glyphs.size(); ++i) {
        bufferGlyphs[i] = glyphs[i];

        if (isVertical) {
            glyphPosition += advances[i];
            bufferPositions[2 * i] = glyphPosition.height();
            bufferPositions[2 * i + 1] = glyphPosition.width();
        } else {
            bufferPositions[i] = glyphPosition.width();
            glyphPosition += advances[i];
        }
    }

    return builder.make();
}

bool enableAntialiasing(const Font& font, FontSmoothingMode smoothingMode)
{
    auto* skFont = skiaFont(font);
    return skFont && font.allowsAntialiasing() && edgingForFontSmoothingMode(*skFont, smoothingMode) != SkFont::Edging::kAlias;
}

} // namespace WebCore

#endif // USE(SKIA)
