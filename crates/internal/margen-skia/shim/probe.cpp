// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C entry points that use the built Skia end to end, wrapped by src/probe.rs: a raster surface drawn into and read
// back, and a font matched through fontconfig and measured. They use Skia's public headers the way the engine's code
// does (<skia/...>), compiled with the definitions this crate publishes to its dependents.

#include <skia/core/SkCanvas.h>
#include <skia/core/SkColor.h>
#include <skia/core/SkFont.h>
#include <skia/core/SkFontMetrics.h>
#include <skia/core/SkFontMgr.h>
#include <skia/core/SkFontStyle.h>
#include <skia/core/SkImageInfo.h>
#include <skia/core/SkPaint.h>
#include <skia/core/SkPixmap.h>
#include <skia/core/SkRect.h>
#include <skia/core/SkString.h>
#include <skia/core/SkSurface.h>
#include <skia/core/SkTypeface.h>
#include <skia/ports/SkFontMgr_fontconfig.h>
#include <skia/ports/SkFontScanner_FreeType.h>

#include <cstdint>
#include <cstring>

extern "C" {

// Clears a width x height RGBA raster surface to `background`, fills the rectangle (left, top, right, bottom) with
// `color` (both 0xAARRGGBB) without anti-aliasing, and reads the surface back into `pixels` as unpremultiplied
// RGBA, 4 bytes a pixel, row after row. Returns false if Skia could not make the surface or read it.
bool margen_skia_probe_fill_rect(int32_t width, int32_t height, uint32_t background, float left, float top, float right, float bottom,
    uint32_t color, uint8_t* pixels)
{
    auto info = SkImageInfo::Make(width, height, kRGBA_8888_SkColorType, kPremul_SkAlphaType);
    auto surface = SkSurfaces::Raster(info);
    if (!surface)
        return false;
    SkCanvas* canvas = surface->getCanvas();
    canvas->clear(background);
    SkPaint paint;
    paint.setColor(color);
    paint.setAntiAlias(false);
    canvas->drawRect(SkRect::MakeLTRB(left, top, right, bottom), paint);
    SkPixmap destination(SkImageInfo::Make(width, height, kRGBA_8888_SkColorType, kUnpremul_SkAlphaType), pixels, static_cast<size_t>(width) * 4);
    return surface->readPixels(destination, 0, 0);
}

// What margen_skia_probe_measure_glyph reports. Bounds are relative to the glyph origin on the baseline, y down.
struct MargenSkiaGlyphMeasure {
    char family[128];
    uint16_t glyph;
    float advance;
    float left, top, right, bottom;
    float ascent, descent;
};

// Matches `family` (normal weight, width and slant) through fontconfig, with the font manager the engine's FontCache
// makes (SkFontMgr_New_FontConfig with the FreeType scanner), and measures the glyph of `codepoint` at `size` pixels.
// The font manager is made for this call and loads fontconfig's configuration then, so FONTCONFIG_FILE as set at the
// time of the call applies. Returns false when no installed font has that family, or the font has no such glyph.
bool margen_skia_probe_measure_glyph(const char* family, float size, uint32_t codepoint, MargenSkiaGlyphMeasure* out)
{
    // nullptr: Skia loads the current fontconfig configuration and fonts itself (FcInitLoadConfigAndFonts).
    sk_sp<SkFontMgr> manager = SkFontMgr_New_FontConfig(nullptr, SkFontScanner_Make_FreeType());
    if (!manager)
        return false;
    sk_sp<SkTypeface> typeface = manager->matchFamilyStyle(family, SkFontStyle());
    if (!typeface)
        return false;
    SkFont font(typeface, size);
    SkGlyphID glyph = font.unicharToGlyph(static_cast<SkUnichar>(codepoint));
    if (!glyph)
        return false;

    std::memset(out, 0, sizeof(*out));
    SkString name;
    typeface->getFamilyName(&name);
    std::strncpy(out->family, name.c_str(), sizeof(out->family) - 1);
    out->glyph = glyph;
    SkScalar advance;
    SkRect bounds;
    font.getWidthsBounds({ &glyph, 1 }, { &advance, 1 }, { &bounds, 1 }, nullptr);
    out->advance = advance;
    out->left = bounds.left();
    out->top = bounds.top();
    out->right = bounds.right();
    out->bottom = bounds.bottom();
    SkFontMetrics metrics;
    font.getMetrics(&metrics);
    out->ascent = metrics.fAscent;
    out->descent = metrics.fDescent;
    return true;
}

}
