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

// FontRenderOptions in Skia's types, for the Skia font backend and the Skia paint backend. Upstream FontRenderOptions
// stores Skia values (skia/FontRenderOptionsSkia.cpp); fontcore's FontRenderOptions keeps the engine's own values and
// the same option logic, and these functions convert its answers.

#include "config.h"
#include "FontRenderOptionsSkia.h"

#if USE(SKIA)

namespace WebCore {

SkFontHinting skiaFontHinting(FontRenderOptions::Hinting hinting)
{
    switch (hinting) {
    case FontRenderOptions::Hinting::None:
        return SkFontHinting::kNone;
    case FontRenderOptions::Hinting::Slight:
        return SkFontHinting::kSlight;
    case FontRenderOptions::Hinting::Medium:
        return SkFontHinting::kNormal;
    case FontRenderOptions::Hinting::Full:
        return SkFontHinting::kFull;
    }
    RELEASE_ASSERT_NOT_REACHED();
}

SkFont::Edging skiaFontEdging(FontRenderOptions::Antialias antialias)
{
    switch (antialias) {
    case FontRenderOptions::Antialias::None:
        return SkFont::Edging::kAlias;
    case FontRenderOptions::Antialias::Normal:
        return SkFont::Edging::kAntiAlias;
    case FontRenderOptions::Antialias::Subpixel:
        return SkFont::Edging::kSubpixelAntiAlias;
    }
    RELEASE_ASSERT_NOT_REACHED();
}

SkPixelGeometry skiaPixelGeometry(FontRenderOptions::SubpixelOrder subpixelOrder)
{
    switch (subpixelOrder) {
    case FontRenderOptions::SubpixelOrder::Unknown:
        return kUnknown_SkPixelGeometry;
    case FontRenderOptions::SubpixelOrder::HorizontalRGB:
        return kRGB_H_SkPixelGeometry;
    case FontRenderOptions::SubpixelOrder::HorizontalBGR:
        return kBGR_H_SkPixelGeometry;
    case FontRenderOptions::SubpixelOrder::VerticalRGB:
        return kRGB_V_SkPixelGeometry;
    case FontRenderOptions::SubpixelOrder::VerticalBGR:
        return kBGR_V_SkPixelGeometry;
    }
    RELEASE_ASSERT_NOT_REACHED();
}

SkSurfaceProps createSurfaceProps(const FontRenderOptions& options, uint32_t flags)
{
    return { flags, skiaPixelGeometry(options.subpixelOrder()), s_skiaTextContrast, s_skiaTextGamma };
}

} // namespace WebCore

#endif // USE(SKIA)
