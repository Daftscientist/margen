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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

// Shaping one run of text with HarfBuzz, for the Skia font backend (SkiaFontFace::shape in SkiaFontBackend.h): the
// HarfBuzz half of the Skia port's skia/ComplexTextControllerSkia.cpp. Splitting the text into runs of one script and
// turning the glyphs into ComplexTextRuns stayed with ComplexTextController (fontcore's
// backend/ComplexTextControllerOnBackend.cpp).

#include "config.h"
#include "SkiaFontBackend.h"

#if USE(SKIA)

#include "HbUniquePtr.h"
#include <hb-icu.h>
#include <hb-ot.h>
#include <hb.h>

namespace WebCore {

static inline float harfBuzzPositionToFloat(hb_position_t value)
{
    return static_cast<float>(value) / (1 << 16);
}

FontBackendShapedRun SkiaFontFace::shape(const FontBackendShapingRequest& request) const
{
    auto* font = hbFont();
    RELEASE_ASSERT(font);

    // Kerning is not handled as font features, so only in case it's explicitly disabled
    // we need to create a new vector to include kern feature.
    const hb_feature_t* featuresData = m_features.isEmpty() ? nullptr : m_features.span().data();
    unsigned featuresSize = m_features.size();
    Vector<hb_feature_t> featuresWithKerning;
    if (!request.enableKerning) {
        featuresWithKerning.reserveInitialCapacity(featuresSize + 1);
        static hb_feature_t kernFeature { HB_TAG('k', 'e', 'r', 'n'), 0, 0, static_cast<unsigned>(-1) };
        featuresWithKerning.append(kernFeature);
        featuresWithKerning.appendVector(m_features);
        featuresData = featuresWithKerning.span().data();
        featuresSize = featuresWithKerning.size();
    }

    static thread_local HbUniquePtr<hb_buffer_t> buffer(hb_buffer_create());

    // The computed "locale" equals the "lang" attribute. The latter must be a valid BCP 47 language tag,
    // according to <https://html.spec.whatwg.org/multipage/dom.html#attr-lang>.
    // This is exactly what hb_language_from_string() expects, so we can pass directly.
    auto language = hb_language_from_string(request.locale.string().utf8().data(), -1);

    hb_buffer_set_cluster_level(buffer.get(), HB_BUFFER_CLUSTER_LEVEL_CHARACTERS);
    hb_buffer_set_language(buffer.get(), language);

    hb_buffer_set_script(buffer.get(), hb_icu_script_to_script(request.script));

    if (request.direction)
        hb_buffer_set_direction(buffer.get(), *request.direction == TextDirection::RTL ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
    else
        hb_buffer_set_direction(buffer.get(), hb_script_get_horizontal_direction(hb_icu_script_to_script(request.script)));

    hb_buffer_add_utf16(buffer.get(), reinterpret_cast<const uint16_t*>(request.characters.data()), request.characters.size(), request.start, request.end - request.start);

    hb_shape(font, buffer.get(), featuresData, featuresSize);

    FontBackendShapedRun run;
    run.isLTR = HB_DIRECTION_IS_FORWARD(hb_buffer_get_direction(buffer.get()));
    unsigned glyphCount = hb_buffer_get_length(buffer.get());
    run.glyphs.reserveInitialCapacity(glyphCount);
    run.advances.reserveInitialCapacity(glyphCount);
    run.offsets.reserveInitialCapacity(glyphCount);
    run.stringIndices.reserveInitialCapacity(glyphCount);

    WTF_ALLOW_UNSAFE_BUFFER_USAGE_BEGIN // GLib/Win port
    hb_glyph_info_t* glyphInfos = hb_buffer_get_glyph_infos(buffer.get(), nullptr);
    hb_glyph_position_t* glyphPositions = hb_buffer_get_glyph_positions(buffer.get(), nullptr);

    // HarfBuzz returns the shaping result in visual order. We don't need to flip for RTL.
    for (unsigned i = 0; i < glyphCount; ++i) {
        run.stringIndices.append(glyphInfos[i].cluster);
        run.glyphs.append(static_cast<Glyph>(glyphInfos[i].codepoint));
        run.advances.append({ harfBuzzPositionToFloat(glyphPositions[i].x_advance), harfBuzzPositionToFloat(glyphPositions[i].y_advance) });
        run.offsets.append({ harfBuzzPositionToFloat(glyphPositions[i].x_offset), harfBuzzPositionToFloat(glyphPositions[i].y_offset) });
    }
    WTF_ALLOW_UNSAFE_BUFFER_USAGE_END

    hb_buffer_reset(buffer.get());
    return run;
}

} // namespace WebCore

#endif // USE(SKIA)
