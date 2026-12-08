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

#pragma once
#if USE(THEME_ADWAITA)
#include "StyleThemeBackend.h"
#include "AdwaitaThemeState.h"
namespace WebCore {
class StyleThemeAdwaita final : public StyleThemeBackend {
public:
    static StyleThemeAdwaita& singleton();
    using StyleThemeBackend::minimumControlSize;
    void setAccentColor(const Color&);
    Color accentColor() const { return AdwaitaThemeState::accentColor(); }
    ColorCache& colorCache(OptionSet<StyleColorOptions>) const final;
    void purgeCaches() final;
    void platformColorsDidChange() final;
    bool isControlStyled(const Style::ComputedStyle&) const final;
    String extraDefaultStyleSheet() const final;
    Color platformActiveSelectionBackgroundColor(OptionSet<StyleColorOptions>) const final;
    Color platformInactiveSelectionBackgroundColor(OptionSet<StyleColorOptions>) const final;
    Color platformActiveSelectionForegroundColor(OptionSet<StyleColorOptions>) const final;
    Color platformInactiveSelectionForegroundColor(OptionSet<StyleColorOptions>) const final;
    Color platformActiveListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions>) const final;
    Color platformActiveListBoxSelectionForegroundColor(OptionSet<StyleColorOptions>) const final;
    Color platformInactiveListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions>) const final;
    Color platformInactiveListBoxSelectionForegroundColor(OptionSet<StyleColorOptions>) const final;
    Color platformFocusRingColor(OptionSet<StyleColorOptions>) const final;
    float platformFocusRingWidth() const final;
    void adjustTextFieldStyle(Style::ComputedStyle&, const Element*) const final;
    void adjustTextAreaStyle(Style::ComputedStyle&, const Element*) const final;
    void adjustSearchFieldStyle(Style::ComputedStyle&, const Element*) const final;
    void adjustMenuListStyle(Style::ComputedStyle&, const Element*) const final;
    void adjustMenuListButtonStyle(Style::ComputedStyle&, const Element*) const final;
    Style::PaddingBox platformPopupInternalPaddingBox(const Style::ComputedStyle&) const final;
    void adjustSliderThumbSize(Style::ComputedStyle&, const Element*) const final;
    Color systemColor(CSSValueID, OptionSet<StyleColorOptions>) const final;
    void adjustListButtonStyle(Style::ComputedStyle&, const Element*) const final;
    Style::PreferredSizePair controlSize(StyleAppearance, const FontCascade&, const Style::PreferredSizePair&, float) const final;
    Style::MinimumSizePair minimumControlSize(StyleAppearance, const FontCascade&, const Style::MinimumSizePair&, float zoomFactor) const final;
    Style::LineWidthBox controlBorder(StyleAppearance, const FontCascade&, const Style::LineWidthBox&, float, const Element*) const final;
    bool supportsHover() const final { return true; }
    bool supportsSelectionForegroundColors(OptionSet<StyleColorOptions>) const final { return false; }
    bool supportsListBoxSelectionForegroundColors(OptionSet<StyleColorOptions>) const final { return true; }
private:
    mutable uint64_t m_accentGeneration { 0 };
};
// Used by compose and by isolated cssstyle clients before resolving style.
void initializeDefaultStyleTheme();
} // namespace WebCore
#endif
