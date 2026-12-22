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

#pragma once

#if USE(CAIRO) || USE(SKIA)
#include <optional>
#include <wtf/NeverDestroyed.h>

#if USE(CAIRO)
#include "CairoUniquePtr.h"
#endif

#if PLATFORM(GTK) && !USE(GTK4)
static constexpr bool s_followSystemSettingsDefault = true;
#else
static constexpr bool s_followSystemSettingsDefault = false;
#endif

namespace WebCore {

class FontRenderOptions {
    friend class NeverDestroyed<FontRenderOptions>;
public:
    WEBCORE_EXPORT static FontRenderOptions& singleton();

    enum class Hinting {
        None,
        Slight,
        Medium,
        Full
    };

    enum class Antialias {
        None,
        Normal,
        Subpixel
    };

    enum class SubpixelOrder {
        Unknown,
        HorizontalRGB,
        HorizontalBGR,
        VerticalRGB,
        VerticalBGR
    };

    void setHinting(std::optional<Hinting>);
    void setAntialias(std::optional<Antialias>);
    void setSubpixelOrder(std::optional<SubpixelOrder>);
    void setFollowSystemSettings(std::optional<bool> followSystemSettings) { m_followSystemSettings = followSystemSettings.value_or(s_followSystemSettingsDefault); }

#if USE(CAIRO)
    const cairo_font_options_t* fontOptions() const LIFETIME_BOUND { return m_fontOptions.get(); }
#elif USE(SKIA)
    // Margen: the options as the engine's own values, resolved against following the system settings. The Skia font
    // backend turns them into Skia's (textshape's FontRenderOptionsSkia.h), so this header names no Skia type.
    Hinting hinting() const;
    Antialias antialias() const;
    SubpixelOrder subpixelOrder() const;
    void setUseSubpixelPositioning(bool enable) { m_useSubpixelPositioning = enable; }
    bool useSubpixelPositioning() const;
#endif

    WEBCORE_EXPORT void disableHintingForTesting();
    bool isHintingDisabledForTesting() const { return m_isHintingDisabledForTesting; }

private:
    FontRenderOptions();
    ~FontRenderOptions() = default;

#if USE(CAIRO)
    CairoUniquePtr<cairo_font_options_t> m_fontOptions;
#elif USE(SKIA)
    Hinting m_hinting { Hinting::Medium };
    Antialias m_antialias { Antialias::Normal };
    SubpixelOrder m_subpixelOrder { SubpixelOrder::Unknown };
    bool m_useSubpixelPositioning { false };
#endif
    bool m_followSystemSettings { s_followSystemSettingsDefault };
    bool m_isHintingDisabledForTesting { false };
};

} // namespace WebCore

#endif // USE(CAIRO) || USE(SKIA)
