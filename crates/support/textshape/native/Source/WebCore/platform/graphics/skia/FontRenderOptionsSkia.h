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

#pragma once

// FontRenderOptions (fontcore) in Skia's types: the font hinting, edging and subpixel order Skia draws text with, and
// the surface properties of a Skia surface that text is drawn on. Upstream these are FontRenderOptions members.

#if USE(SKIA)

#include "FontRenderOptions.h"
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/core/SkFont.h>
#include <skia/core/SkFontTypes.h>
#include <skia/core/SkSurfaceProps.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END

namespace WebCore {

// Custom text settings make text look better at the expense of incorrect blending which is industry standard.
static constexpr SkScalar s_skiaTextContrast { 0 };
static constexpr SkScalar s_skiaTextGamma { 1 };

WEBCORE_EXPORT SkFontHinting skiaFontHinting(FontRenderOptions::Hinting);
WEBCORE_EXPORT SkFont::Edging skiaFontEdging(FontRenderOptions::Antialias);
WEBCORE_EXPORT SkPixelGeometry skiaPixelGeometry(FontRenderOptions::SubpixelOrder);

// Upstream FontRenderOptions::createSurfaceProps().
WEBCORE_EXPORT SkSurfaceProps createSurfaceProps(const FontRenderOptions&, uint32_t flags = 0);

} // namespace WebCore

#endif // USE(SKIA)
