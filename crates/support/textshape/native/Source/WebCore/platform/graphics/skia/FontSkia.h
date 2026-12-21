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

// A font of the Skia font backend as Skia draws it, for the Skia paint backend (pixpaint): its SkFont, a text blob of
// its glyphs, and whether they are drawn antialiased. Upstream these are members of Font and FontPlatformData
// (skFont(), buildTextBlob(), enableAntialiasing()); here Font names no Skia type, so they are functions.

#if USE(SKIA)

#include "GlyphBuffer.h"
#include "TextFlags.h"
#include <span>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/core/SkFont.h>
#include <skia/core/SkRefCnt.h>
#include <skia/core/SkTextBlob.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END

namespace WebCore {

class Font;

// The font's SkFont, or null when the font has no face of the Skia font backend (the empty fonts of a font cache
// without a backend), which then draws nothing.
WEBCORE_EXPORT const SkFont* skiaFont(const Font&);

// A text blob of the glyphs at the advances, or null for no glyphs or a font without a Skia face.
WEBCORE_EXPORT sk_sp<SkTextBlob> buildTextBlob(const Font&, std::span<const GlyphBufferGlyph>, std::span<const GlyphBufferAdvance>, FontSmoothingMode);

WEBCORE_EXPORT bool enableAntialiasing(const Font&, FontSmoothingMode);

} // namespace WebCore

#endif // USE(SKIA)
