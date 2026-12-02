// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "FormControlTheme.h"

#include "CSSPropertyNames.h"
#include "Color.h"
#include "ColorBlending.h"
#include "ColorConversion.h"
#include "ColorSerialization.h"
#include "HTMLElement.h"
#include "HTMLInputElement.h"

namespace WebCore {
namespace FormControlThemeBase {

// Moved from RenderTheme::shouldHaveSpinButton (base class).
bool shouldHaveSpinButton(const HTMLInputElement& inputElement)
{
    return inputElement.isSteppable() && !inputElement.isRangeControl();
}

// Moved from RenderTheme::setColorWellSwatchBackground (base class).
void setColorWellSwatchBackground(HTMLElement& swatch, Color color)
{
    if (!color.isOpaque())
        color = blendSourceOver(Color::white, color);
    swatch.setInlineStyleProperty(CSSPropertyBackgroundColor, serializationForHTML(color));
}

// Moved from RenderTheme::datePlaceholderTextColor (non-virtual).
Color datePlaceholderTextColor(const Color& textColor, const Color& backgroundColor)
{
    // Value chosen to return dark gray for both white on black and black on white.
    constexpr float datePlaceholderColorLightnessAdjustmentFactor = 0.66f;

    // FIXME: Consider using LCHA<float> rather than HSLA<float> for better perceptual results and to avoid clamping to sRGB gamut, which is what HSLA does.
    auto hsla = textColor.toColorTypeLossy<HSLA<float>>().resolved();
    if (textColor.luminance() < backgroundColor.luminance())
        hsla.lightness += datePlaceholderColorLightnessAdjustmentFactor * (100.0f - hsla.lightness);
    else
        hsla.lightness *= datePlaceholderColorLightnessAdjustmentFactor;

    // FIXME: Consider keeping color in LCHA (if that change is made) or converting back to the initial underlying color type to avoid unnecessarily clamping colors outside of sRGB.
    return convertColor<SRGBA<float>>(hsla);
}

} // namespace FormControlThemeBase
} // namespace WebCore
