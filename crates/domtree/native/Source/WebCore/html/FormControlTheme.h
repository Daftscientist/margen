// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/LayoutUnit.h>
#include <WebCore/PopupMenuStyle.h>
#include <WebCore/StyleAppearance.h>
#include <WebCore/StylePadding.h>
#include <WebCore/SwitchTrigger.h>
#include <wtf/Seconds.h>

namespace WebCore {

class Color;
class HTMLElement;
class HTMLInputElement;
class IntRect;
class IntSize;

namespace Style {
class ComputedStyle;
}

// G3 D10: the RenderTheme operations that html calls today (RenderTheme::singleton().X()), with
// RenderTheme's signatures. RenderTheme implements it and the render layer hands it out through
// DOMRenderLayer::formControlTheme() (IR). Not here: the adjustTextControlInner*Style operations (they are
// called from resolveCustomStyle bodies, which move to the style layer with them) and
// innerSpinButtonLayout(const RenderElement&) (its caller, SpinButtonElement, moves the renderer read).
class FormControlTheme {
public:
    virtual bool shouldHaveSpinButton(const HTMLInputElement&) const = 0;
    virtual bool shouldHaveCapsLockIndicator(const HTMLInputElement&) const = 0;
    virtual bool supportsMeter(StyleAppearance) const = 0;
    virtual bool supportsHover() const = 0; // P0b (N1): Element::setHovered repaints a themed control only if the theme draws hover

    virtual bool popsMenuByArrowKeys() const = 0;
    virtual bool popsMenuBySpaceOrReturn() const = 0;
    virtual PopupMenuStyle::Size popupMenuSize(const Style::ComputedStyle&, IntRect&) const = 0;
    virtual Style::PaddingBox popupInternalPaddingBox(const Style::ComputedStyle&) const = 0;

    virtual int sliderTickOffsetFromTrackCenter() const = 0;
    virtual IntSize sliderTickSize() const = 0;
    virtual LayoutUnit sliderTickSnappingThreshold() const = 0;

    virtual bool hasSwitchHapticFeedback(SwitchTrigger) const = 0;
    virtual Seconds switchAnimationHeldDuration() const = 0;
    // P0b (Z): SpinButtonElement's auto-repeat delays (ScrollbarTheme::theme().initialAutoscrollTimerDelay() and autoscrollTimerDelay()).
    virtual Seconds spinButtonInitialRepeatDelay() const = 0;
    virtual Seconds spinButtonRepeatDelay() const = 0;
    virtual Seconds switchAnimationVisuallyOnDuration() const = 0;
    virtual float switchPointerTrackingMagnitudeProportion() const = 0;

    virtual Color datePlaceholderTextColor(const Color& textColor, const Color& backgroundColor) const = 0;
    virtual void createColorWellSwatchSubtree(HTMLElement&) = 0;
    virtual void setColorWellSwatchBackground(HTMLElement&, Color) = 0;

protected:
    ~FormControlTheme() = default;
};

// RenderTheme's base-class bodies that read only DOM and color data, moved here so that RenderTheme's base
// class and the null theme (DOMLayerRegistry.cpp) run the same code: "no render layer" means the base theme's
// answers. Every other FormControlTheme operation's base answer is a constant, which the null theme repeats.
namespace FormControlThemeBase {
WEBCORE_EXPORT bool shouldHaveSpinButton(const HTMLInputElement&);
WEBCORE_EXPORT Color datePlaceholderTextColor(const Color& textColor, const Color& backgroundColor);
WEBCORE_EXPORT void setColorWellSwatchBackground(HTMLElement&, Color);
// The theme that gives the base answers: the one the DOM uses without a render layer.
WEBCORE_EXPORT FormControlTheme& baseTheme();
}

} // namespace WebCore
