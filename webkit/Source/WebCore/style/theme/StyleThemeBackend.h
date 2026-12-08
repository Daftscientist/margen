/*
 * Copyright (C) 2005-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2014 Google Inc. All rights reserved.
 * Copyright (C) 2025-2026 Samuel Weinig <sam@webkit.org>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#pragma once

#include "StyleTheme.h"
#include "ColorHash.h"
#include "FontCascadeDescription.h"
#include "StyleMinimumSize.h"
#include "StylePreferredSize.h"
#include "StylePadding.h"
#include "StyleLineWidth.h"
#include <wtf/HashMap.h>

namespace WebCore {
class FontCascade;
class Settings;

// Shared style algorithms and color caches. No renderer or paint context is retained.
class StyleThemeBackend : public Style::StyleTheme {
public:
    virtual ~StyleThemeBackend() = default;
    struct ColorCache {
        HashMap<int, Color> systemStyleColors;

        Color systemLinkColor;
        Color systemActiveLinkColor;
        Color systemVisitedLinkColor;
        Color systemFocusRingColor;
        Color systemControlAccentColor;

        Color activeSelectionBackgroundColor;
        Color inactiveSelectionBackgroundColor;
        Color activeSelectionForegroundColor;
        Color inactiveSelectionForegroundColor;

        Color activeListBoxSelectionBackgroundColor;
        Color inactiveListBoxSelectionBackgroundColor;
        Color activeListBoxSelectionForegroundColor;
        Color inactiveListBoxSelectionForegroundColor;

        Color textSearchHighlightColor;
        Color annotationHighlightBackgroundColor;
        Color annotationHighlightForegroundColor;

        Color defaultButtonTextColor;
        Color defaultSubmitButtonTextColor;

        Color spellingMarkerColor;
        Color dictationAlternativesMarkerColor;
        Color autocorrectionReplacementMarkerColor;
        Color grammarMarkerColor;
    };

    virtual void purgeCaches() override;
    void adjustStyle(Style::ComputedStyle&, const Style::ComputedStyle& parentStyle, const Element*) override;
    virtual String extraDefaultStyleSheet() const override { return String(); }
#if ENABLE(ATTACHMENT_ELEMENT)
    virtual String attachmentStyleSheet() const override;
#endif
    virtual bool isControlStyled(const Style::ComputedStyle&) const override;
    bool supportsHover() const override { return false; }
    virtual bool supportsBoxShadow(const Style::ComputedStyle&) const override { return false; }
    virtual bool supportsLargeFormControls() const { return false; }
    virtual bool searchFieldShouldAppearAsTextField(const Style::ComputedStyle&, const Settings&) const { return false; }
    Color activeSelectionBackgroundColor(OptionSet<StyleColorOptions>) const override;
    Color inactiveSelectionBackgroundColor(OptionSet<StyleColorOptions>) const override;
    virtual Color transformSelectionBackgroundColor(const Color&, OptionSet<StyleColorOptions>) const;
    Color activeSelectionForegroundColor(OptionSet<StyleColorOptions>) const override;
    Color inactiveSelectionForegroundColor(OptionSet<StyleColorOptions>) const override;
    Color activeListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions>) const override;
    Color activeListBoxSelectionForegroundColor(OptionSet<StyleColorOptions>) const override;
    Color inactiveListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions>) const override;
    Color inactiveListBoxSelectionForegroundColor(OptionSet<StyleColorOptions>) const override;
    Color textSearchHighlightColor(OptionSet<StyleColorOptions>) const override;
    Color annotationHighlightBackgroundColor(OptionSet<StyleColorOptions>) const override;
    Color annotationHighlightForegroundColor(OptionSet<StyleColorOptions>) const override;
    Color defaultButtonTextColor(OptionSet<StyleColorOptions>) const override;
    Color focusRingColor(OptionSet<StyleColorOptions>) const override;
    virtual Color platformFocusRingColor(OptionSet<StyleColorOptions>) const { return Color::black; }
    virtual bool supportsSelectionForegroundColors(OptionSet<StyleColorOptions>) const { return true; }
    virtual bool supportsListBoxSelectionForegroundColors(OptionSet<StyleColorOptions>) const { return true; }
    virtual float platformFocusRingWidth() const override { return 3; }
#if ENABLE(CSS_TAP_HIGHLIGHT_COLOR)
    Color tapHighlightColor() const override;
#endif
#if ENABLE(CSS_TAP_HIGHLIGHT_COLOR)
    virtual Color platformTapHighlightColor() const;
#endif
    virtual void platformColorsDidChange() override;
    virtual Color systemColor(CSSValueID, OptionSet<StyleColorOptions>) const override;
    virtual int minimumMenuListSize(const Style::ComputedStyle&) const override { return 0; }
    virtual void adjustSliderThumbSize(Style::ComputedStyle&, const Element*) const override { }
    Style::PaddingBox popupInternalPaddingBox(const Style::ComputedStyle&) const;
    bool supportsMeter(StyleAppearance) const override { return false; }
    bool hasAppearanceForElementTypeFromUAStyle(const Element&) const override;
    virtual void adjustTextControlInnerContainerStyle(Style::ComputedStyle&, const Style::ComputedStyle&, const Element*) const override { }
    virtual void adjustTextControlInnerPlaceholderStyle(Style::ComputedStyle&, const Style::ComputedStyle&, const Element*) const override { }
    virtual void adjustTextControlInnerTextStyle(Style::ComputedStyle&, const Style::ComputedStyle&, const Element*) const override { }
    virtual bool mayNeedBleedAvoidance(const Style::ComputedStyle&) const override { return true; }
    virtual Style::PreferredSizePair controlSize(StyleAppearance, const FontCascade&, const Style::PreferredSizePair&, float zoomFactor) const;
    virtual Color platformActiveSelectionBackgroundColor(OptionSet<StyleColorOptions>) const;
    virtual Color platformInactiveSelectionBackgroundColor(OptionSet<StyleColorOptions>) const;
    virtual Color platformActiveSelectionForegroundColor(OptionSet<StyleColorOptions>) const;
    virtual Color platformInactiveSelectionForegroundColor(OptionSet<StyleColorOptions>) const;
    virtual Color platformActiveListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions>) const;
    virtual Color platformInactiveListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions>) const;
    virtual Color platformActiveListBoxSelectionForegroundColor(OptionSet<StyleColorOptions>) const;
    virtual Color platformInactiveListBoxSelectionForegroundColor(OptionSet<StyleColorOptions>) const;
    virtual Color platformTextSearchHighlightColor(OptionSet<StyleColorOptions>) const;
    virtual Color platformAnnotationHighlightBackgroundColor(OptionSet<StyleColorOptions>) const;
    virtual Color platformDefaultButtonTextColor(OptionSet<StyleColorOptions>) const;
    virtual Color platformSpellingMarkerColor(OptionSet<StyleColorOptions>) const;
    virtual Color platformDictationAlternativesMarkerColor(OptionSet<StyleColorOptions>) const;
    virtual Color platformAutocorrectionReplacementMarkerColor(OptionSet<StyleColorOptions>) const;
    virtual Color platformGrammarMarkerColor(OptionSet<StyleColorOptions>) const;
    virtual void adjustCheckboxStyle(Style::ComputedStyle&, const Element*) const;
    virtual void adjustRadioStyle(Style::ComputedStyle&, const Element*) const;
    virtual void adjustButtonStyle(Style::ComputedStyle&, const Element*) const;
    virtual void adjustColorWellStyle(Style::ComputedStyle&, const Element*) const;
    virtual void adjustColorWellSwatchStyle(Style::ComputedStyle&, const Element*) const { }
    virtual void adjustColorWellSwatchOverlayStyle(Style::ComputedStyle&, const Element*) const { }
    virtual void adjustColorWellSwatchWrapperStyle(Style::ComputedStyle&, const Element*) const { }
    virtual void adjustInnerSpinButtonStyle(Style::ComputedStyle&, const Element*) const;
    virtual void adjustTextFieldStyle(Style::ComputedStyle&, const Element*) const { }
    virtual void adjustTextAreaStyle(Style::ComputedStyle&, const Element*) const { }
    virtual void adjustMenuListStyle(Style::ComputedStyle&, const Element*) const;
    virtual void adjustMenuListButtonStyle(Style::ComputedStyle&, const Element*) const { }
    virtual void adjustMeterStyle(Style::ComputedStyle&, const Element*) const;
#if ENABLE(APPLE_PAY)
    virtual void adjustApplePayButtonStyle(Style::ComputedStyle&, const Element*) const { }
#endif
    virtual void adjustListButtonStyle(Style::ComputedStyle&, const Element*) const { }
#if ENABLE(SERVICE_CONTROLS)
    virtual void adjustImageControlsButtonStyle(Style::ComputedStyle&, const Element*) const { }
#endif
#if ENABLE(SERVICE_CONTROLS)
    virtual bool isImageControlsButton(const Element&) const { return false; }
#endif
    virtual void adjustProgressBarStyle(Style::ComputedStyle&, const Element*) const { }
    virtual void adjustSliderTrackStyle(Style::ComputedStyle&, const Element*) const { }
    virtual void adjustSliderThumbStyle(Style::ComputedStyle&, const Element*) const;
    virtual void adjustSearchFieldStyle(Style::ComputedStyle&, const Element*) const { }
    virtual void adjustSearchFieldCancelButtonStyle(Style::ComputedStyle&, const Element*) const { }
    virtual void adjustSearchFieldDecorationPartStyle(Style::ComputedStyle&, const Element*) const { }
    virtual void adjustSearchFieldResultsDecorationPartStyle(Style::ComputedStyle&, const Element*) const { }
    virtual void adjustSearchFieldResultsButtonStyle(Style::ComputedStyle&, const Element*) const { }
    virtual void adjustSwitchStyle(Style::ComputedStyle&, const Element*) const;
    virtual std::optional<FontCascadeDescription> controlFont(StyleAppearance, const FontCascade&, float) const;
    virtual Style::PaddingBox platformPopupInternalPaddingBox(const Style::ComputedStyle&) const;
    virtual Style::PaddingBox controlPadding(StyleAppearance, const Style::PaddingBox&, float zoomFactor) const;
    Style::MinimumSizePair minimumControlSize(StyleAppearance, const FontCascade&, const Style::MinimumSizePair&, const Style::PreferredSizePair&, float zoomFactor) const;
    virtual Style::LineWidthBox controlBorder(StyleAppearance, const FontCascade&, const Style::LineWidthBox& zoomedBox, float zoomFactor, const Element*) const;
    virtual bool controlRequiresPreWhiteSpace(StyleAppearance) const { return false; }
    float usedZoomForComputedStyle(const Style::ComputedStyle&) const;
    void adjustButtonOrCheckboxOrColorWellOrInnerSpinButtonOrRadioStyle(Style::ComputedStyle&, const Element*) const;
    virtual ColorCache& colorCache(OptionSet<StyleColorOptions>) const;
    virtual Style::MinimumSizePair minimumControlSize(StyleAppearance, const FontCascade&, const Style::MinimumSizePair&, float zoomFactor) const;
    StyleAppearance autoAppearanceForElement(Style::ComputedStyle&, const Element*) const;
    StyleAppearance adjustAppearanceForElement(Style::ComputedStyle&, const Style::ComputedStyle& parentStyle, const Element*, StyleAppearance) const;
    Color spellingMarkerColor(OptionSet<StyleColorOptions>) const;
    Color dictationAlternativesMarkerColor(OptionSet<StyleColorOptions>) const;
    Color grammarMarkerColor(OptionSet<StyleColorOptions>) const;
private:
    mutable HashMap<uint8_t, ColorCache, DefaultHash<uint8_t>, WTF::UnsignedWithZeroKeyHashTraits<uint8_t>> m_colorCacheMap;
};
} // namespace WebCore
