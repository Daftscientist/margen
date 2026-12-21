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

#include "config.h"
#include "FontRenderOptions.h"

#if USE(CAIRO) || USE(SKIA)

namespace WebCore {

FontRenderOptions& FontRenderOptions::singleton()
{
    static NeverDestroyed<FontRenderOptions> options;
    return options;
}

#if USE(SKIA)

// Margen: the Skia port's option logic (skia/FontRenderOptionsSkia.cpp) on the engine's own values; the Skia font
// backend converts the answers to Skia's types.

FontRenderOptions::FontRenderOptions() = default;

void FontRenderOptions::setHinting(std::optional<Hinting> hinting)
{
    m_hinting = hinting.value_or(Hinting::Medium);
}

FontRenderOptions::Hinting FontRenderOptions::hinting() const
{
    if (m_isHintingDisabledForTesting)
        return Hinting::None;

    if (m_followSystemSettings)
        return m_hinting;

    return Hinting::Slight;
}

void FontRenderOptions::setAntialias(std::optional<Antialias> antialias)
{
    m_antialias = antialias.value_or(Antialias::Normal);
}

FontRenderOptions::Antialias FontRenderOptions::antialias() const
{
    if (m_followSystemSettings)
        return m_antialias;

    return Antialias::Normal;
}

void FontRenderOptions::setSubpixelOrder(std::optional<SubpixelOrder> subpixelOrder)
{
    m_subpixelOrder = subpixelOrder.value_or(SubpixelOrder::Unknown);
}

FontRenderOptions::SubpixelOrder FontRenderOptions::subpixelOrder() const
{
    if (m_followSystemSettings)
        return m_subpixelOrder;

    return SubpixelOrder::Unknown;
}

bool FontRenderOptions::useSubpixelPositioning() const
{
    // Subpixel positioning is not a system setting, it's set when device scale factor is >= 2.
    // So, we only apply it when not following system settings to force subpixel position with
    // linear metrics and no hinting.
    if (!m_followSystemSettings)
        return m_useSubpixelPositioning;

    return false;
}

void FontRenderOptions::disableHintingForTesting()
{
    m_isHintingDisabledForTesting = true;
}

#endif // USE(SKIA)

} // namespace WebCore

#endif // USE(CAIRO) || USE(SKIA)

