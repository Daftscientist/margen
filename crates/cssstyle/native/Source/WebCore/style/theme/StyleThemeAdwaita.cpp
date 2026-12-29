/*
 * Copyright (C) 2014, 2020 Igalia S.L.
 * Copyright (C) 2025 Samuel Weinig <sam@webkit.org>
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "StyleThemeAdwaita.h"
#if USE(THEME_ADWAITA)
#include "Adwaita.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+InitialInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "UserAgentStyleSheets.h"
#include <wtf/NeverDestroyed.h>
namespace WebCore {
using namespace CSS::Literals;
using namespace WebCore::Adwaita;

StyleThemeAdwaita& StyleThemeAdwaita::singleton()
{
    static MainThreadNeverDestroyed<StyleThemeAdwaita> theme;
    return theme;
}

void initializeDefaultStyleTheme()
{
    Style::setDefaultStyleTheme(StyleThemeAdwaita::singleton());
}

void StyleThemeAdwaita::setAccentColor(const Color& color)
{
    if (!AdwaitaThemeState::setAccentColor(color))
        return;
    platformColorsDidChange();
}

void StyleThemeAdwaita::purgeCaches()
{
    StyleThemeBackend::purgeCaches();
    m_accentGeneration = AdwaitaThemeState::generation();
}

// Resync before notifying: the notifier restyles synchronously and must not find
// a stale generation that would clear the cache a second time.
void StyleThemeAdwaita::platformColorsDidChange()
{
    m_accentGeneration = AdwaitaThemeState::generation();
    StyleThemeBackend::platformColorsDidChange();
}

auto StyleThemeAdwaita::colorCache(OptionSet<StyleColorOptions> options) const -> ColorCache&
{
    auto generation = AdwaitaThemeState::generation();
    if (m_accentGeneration != generation) {
        const_cast<StyleThemeAdwaita*>(this)->StyleThemeBackend::purgeCaches();
        m_accentGeneration = generation;
    }
    return StyleThemeBackend::colorCache(options);
}

Color StyleThemeAdwaita::platformActiveSelectionBackgroundColor(OptionSet<StyleColorOptions>) const
{
    return accentColor().colorWithAlphaMultipliedBy(0.3);
}

Color StyleThemeAdwaita::platformInactiveSelectionBackgroundColor(OptionSet<StyleColorOptions> options) const
{
    if (options.contains(StyleColorOptions::UseDarkAppearance))
        return SRGBA<uint8_t> { 255, 255, 255, 25 };

    return SRGBA<uint8_t> { 0, 0, 0, 25 };
}

Color StyleThemeAdwaita::platformActiveSelectionForegroundColor(OptionSet<StyleColorOptions>) const
{
    return { };
}

Color StyleThemeAdwaita::platformInactiveSelectionForegroundColor(OptionSet<StyleColorOptions>) const
{
    return { };
}

Color StyleThemeAdwaita::platformActiveListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions> options) const
{
    return platformActiveListBoxSelectionForegroundColor(options).colorWithAlpha(0.15);
}

Color StyleThemeAdwaita::platformInactiveListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions> options) const
{
    return platformInactiveListBoxSelectionForegroundColor(options).colorWithAlpha(0.15);
}

Color StyleThemeAdwaita::platformActiveListBoxSelectionForegroundColor(OptionSet<StyleColorOptions> options) const
{
    return options.contains(StyleColorOptions::UseDarkAppearance) ? Color::white : Color::black;
}

Color StyleThemeAdwaita::platformInactiveListBoxSelectionForegroundColor(OptionSet<StyleColorOptions> options) const
{
    return platformActiveListBoxSelectionForegroundColor(options);
}

Color StyleThemeAdwaita::platformFocusRingColor(OptionSet<StyleColorOptions>) const
{
    return Adwaita::focusColor(accentColor());
}

float StyleThemeAdwaita::platformFocusRingWidth() const
{
    return Adwaita::focusLineWidth;
}

String StyleThemeAdwaita::extraDefaultStyleSheet() const
{
    return StringImpl::createWithoutCopying(themeAdwaitaUserAgentStyleSheet);
}

Color StyleThemeAdwaita::systemColor(CSSValueID cssValueID, OptionSet<StyleColorOptions> options) const
{
    const bool useDarkAppearance = options.contains(StyleColorOptions::UseDarkAppearance);

    switch (cssValueID) {
    case CSSValueActivebuttontext:
    case CSSValueButtontext:
        if (useDarkAppearance)
            return { buttonTextColorDark, Color::Flags::Semantic };
        return { buttonTextColorLight, Color::Flags::Semantic };

    case CSSValueGraytext:
        // The colors of disabled button text on Canvas. System colors are opaque: they serialize as rgb().
        if (useDarkAppearance)
            return { SRGBA<uint8_t> { 142, 142, 142 }, Color::Flags::Semantic };
        return { SRGBA<uint8_t> { 153, 153, 153 }, Color::Flags::Semantic };

    case CSSValueCanvas:
        if (useDarkAppearance)
            return { SRGBA<uint8_t> { 30, 30, 30 }, Color::Flags::Semantic };
        return { Color::white, Color::Flags::Semantic };

    case CSSValueField:
        if (useDarkAppearance)
            return { textFieldBackgroundColorDark, Color::Flags::Semantic };
        return { textFieldBackgroundColorLight, Color::Flags::Semantic };

    case CSSValueCanvastext:
    case CSSValueFieldtext:
        if (useDarkAppearance)
            return { Color::white, Color::Flags::Semantic };
        return { Color::black, Color::Flags::Semantic };

    case CSSValueButtonface:
    // The user agent's style sheet draws the border of buttons with ButtonFace.
    case CSSValueButtonborder:
    case CSSValueSelecteditem:
        if (useDarkAppearance)
            return { SRGBA<uint8_t> { 77, 77, 77 }, Color::Flags::Semantic };
        return { Color::lightGray, Color::Flags::Semantic };

    case CSSValueSelecteditemtext:
        if (useDarkAppearance)
            return { Color::white, Color::Flags::Semantic };
        return { Color::black, Color::Flags::Semantic };

    case CSSValueHighlight:
        // Hardcoded to avoid exposing a user appearance preference to the web for fingerprinting.
        if (useDarkAppearance)
            return { SRGBA<uint8_t> { 26, 95, 180 }, Color::Flags::Semantic };
        return { SRGBA<uint8_t> { 52, 132, 228 }, Color::Flags::Semantic };

    case CSSValueHighlighttext:
        return { Color::white, Color::Flags::Semantic };

    default:
        return StyleThemeBackend::systemColor(cssValueID, options);
    }
}

bool StyleThemeAdwaita::isControlStyled(const Style::ComputedStyle& style) const
{
    auto appearance = style.usedAppearance();
    if (appearance == StyleAppearance::TextField || appearance == StyleAppearance::TextArea || appearance == StyleAppearance::SearchField || appearance == StyleAppearance::Listbox)
        return style.nativeAppearanceDisabled();

    return StyleThemeBackend::isControlStyled(style);
}

void StyleThemeAdwaita::adjustTextFieldStyle(Style::ComputedStyle& style, const Element*) const
{
    if (!style.hasExplicitlySetBorderRadius())
        style.setBorderRadius({ 5_css_px, 5_css_px });
}

void StyleThemeAdwaita::adjustTextAreaStyle(Style::ComputedStyle& style, const Element* element) const
{
    adjustTextFieldStyle(style, element);
}

void StyleThemeAdwaita::adjustSearchFieldStyle(Style::ComputedStyle& style, const Element* element) const
{
    adjustTextFieldStyle(style, element);
}

void StyleThemeAdwaita::adjustMenuListStyle(Style::ComputedStyle& style, const Element* element) const
{
    StyleThemeBackend::adjustMenuListStyle(style, element);
    style.setLineHeight(Style::ComputedStyle::initialLineHeight());
}

void StyleThemeAdwaita::adjustMenuListButtonStyle(Style::ComputedStyle& style, const Element* element) const
{
    adjustMenuListStyle(style, element);
}

Style::PaddingBox StyleThemeAdwaita::platformPopupInternalPaddingBox(const Style::ComputedStyle& style) const
{
    if (style.usedAppearance() == StyleAppearance::None || style.usedAppearance() == StyleAppearance::Base)
        return { 0_css_px };

    auto zoomedArrowSize = menuListButtonArrowSize * style.usedZoom();

    return {
        Style::PaddingEdge::Fixed { static_cast<float>(menuListButtonPadding) },
        Style::PaddingEdge::Fixed { static_cast<float>(menuListButtonPadding + zoomedArrowSize) },
        Style::PaddingEdge::Fixed { static_cast<float>(menuListButtonPadding) },
        Style::PaddingEdge::Fixed { static_cast<float>(menuListButtonPadding) },
    };
}

void StyleThemeAdwaita::adjustSliderThumbSize(Style::ComputedStyle& style, const Element*) const
{
    auto appearance = style.usedAppearance();
    if (appearance != StyleAppearance::SliderThumbHorizontal && appearance != StyleAppearance::SliderThumbVertical)
        return;

    style.setWidth(Style::PreferredSize::Fixed { static_cast<float>(sliderThumbSize) });
    style.setHeight(Style::PreferredSize::Fixed { static_cast<float>(sliderThumbSize) });
}

void StyleThemeAdwaita::adjustListButtonStyle(Style::ComputedStyle& style, const Element*) const
{
    style.setLogicalWidth(16_css_px);
    // Add a margin to place the button at end of the input field.
    style.setMarginEnd(-2_css_px);
}

Style::PreferredSizePair StyleThemeAdwaita::controlSize(StyleAppearance appearance, const FontCascade& fontCascade, const Style::PreferredSizePair& zoomedSize, float zoomFactor) const
{
    if (!zoomedSize.width().isSizingKeywordOrAuto() && !zoomedSize.height().isSizingKeywordOrAuto())
        return StyleThemeBackend::controlSize(appearance, fontCascade, zoomedSize, zoomFactor);

    switch (appearance) {
    case StyleAppearance::Checkbox:
    case StyleAppearance::Radio: {
        auto buttonSizeWidth = zoomedSize.width();
        auto buttonSizeHeight = zoomedSize.height();
        if (buttonSizeWidth.isSizingKeywordOrAuto())
            buttonSizeWidth = 12_css_px * zoomFactor;
        if (buttonSizeHeight.isSizingKeywordOrAuto())
            buttonSizeHeight = 12_css_px * zoomFactor;
        return { WTF::move(buttonSizeWidth), WTF::move(buttonSizeHeight) };
    }
    case StyleAppearance::InnerSpinButton: {
        auto spinButtonSizeWidth = zoomedSize.width();
        auto spinButtonSizeHeight = zoomedSize.height();
        if (spinButtonSizeWidth.isSizingKeywordOrAuto())
            spinButtonSizeWidth = Style::PreferredSize::Fixed { static_cast<float>(static_cast<int>(arrowSize * zoomFactor)) };
        if (spinButtonSizeHeight.isSizingKeywordOrAuto() || fontCascade.size() > arrowSize)
            spinButtonSizeHeight = Style::PreferredSize::Fixed { fontCascade.size() };
        return { WTF::move(spinButtonSizeWidth), WTF::move(spinButtonSizeHeight) };
    }
    default:
        break;
    }

    return StyleThemeBackend::controlSize(appearance, fontCascade, zoomedSize, zoomFactor);
}

Style::MinimumSizePair StyleThemeAdwaita::minimumControlSize(StyleAppearance, const FontCascade&, const Style::MinimumSizePair& zoomedSize, float) const
{
    if (!zoomedSize.width().isSizingKeywordOrAuto() && !zoomedSize.height().isSizingKeywordOrAuto())
        return zoomedSize;

    auto resultWidth = zoomedSize.width();
    auto resultHeight = zoomedSize.height();

    if (resultWidth.isSizingKeywordOrAuto())
        resultWidth = 0_css_px;
    if (resultHeight.isSizingKeywordOrAuto())
        resultHeight = 0_css_px;

    return { WTF::move(resultWidth), WTF::move(resultHeight) };
}

Style::LineWidthBox StyleThemeAdwaita::controlBorder(StyleAppearance appearance, const FontCascade& font, const Style::LineWidthBox& zoomedBox, float zoomFactor, const Element* element) const
{
    switch (appearance) {
    case StyleAppearance::PushButton:
    case StyleAppearance::DefaultButton:
    case StyleAppearance::Button:
    case StyleAppearance::SquareButton:
        return zoomedBox;
    default:
        break;
    }

    return StyleThemeBackend::controlBorder(appearance, font, zoomedBox, zoomFactor, element);
}
} // namespace WebCore
#endif
