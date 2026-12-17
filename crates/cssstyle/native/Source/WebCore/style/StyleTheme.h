// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// G4 D5: the style-only half of the platform theme (system colors, focus/selection
// metrics, UA style sheet text and control style adjustment). Painting stays in
// RenderTheme. Every session receives its theme explicitly. The integrated engine
// and isolated cssstyle clients install the renderer-free StyleThemeAdwaita.
// Signatures copy RenderTheme's (same parameters, return types and constness).

#include <WebCore/Color.h>
#include <WebCore/StyleColorOptions.h>
#include <wtf/OptionSet.h>
#include <wtf/text/WTFString.h>

namespace WebCore {
class Element;
enum CSSValueID : uint16_t;
enum class StyleAppearance : uint8_t;
namespace Style {
class ComputedStyle;

class StyleTheme {
public:
    virtual ~StyleTheme() = default;

    // Colors (StyleColor/StyleKeywordColor, computed defaults).
    virtual WebCore::Color systemColor(CSSValueID, OptionSet<StyleColorOptions>) const = 0;
    virtual WebCore::Color focusRingColor(OptionSet<StyleColorOptions>) const = 0;
    virtual WebCore::Color activeSelectionBackgroundColor(OptionSet<StyleColorOptions>) const = 0;
    virtual WebCore::Color inactiveSelectionBackgroundColor(OptionSet<StyleColorOptions>) const = 0;
    virtual WebCore::Color activeSelectionForegroundColor(OptionSet<StyleColorOptions>) const = 0;
    virtual WebCore::Color inactiveSelectionForegroundColor(OptionSet<StyleColorOptions>) const = 0;
    virtual WebCore::Color activeListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions>) const = 0;
    virtual WebCore::Color inactiveListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions>) const = 0;
    virtual WebCore::Color activeListBoxSelectionForegroundColor(OptionSet<StyleColorOptions>) const = 0;
    virtual WebCore::Color inactiveListBoxSelectionForegroundColor(OptionSet<StyleColorOptions>) const = 0;
    virtual WebCore::Color textSearchHighlightColor(OptionSet<StyleColorOptions>) const = 0;
    virtual WebCore::Color annotationHighlightBackgroundColor(OptionSet<StyleColorOptions>) const = 0;
    virtual WebCore::Color annotationHighlightForegroundColor(OptionSet<StyleColorOptions>) const = 0;
    virtual WebCore::Color defaultButtonTextColor(OptionSet<StyleColorOptions>) const = 0;
#if ENABLE(CSS_TAP_HIGHLIGHT_COLOR)
    virtual WebCore::Color tapHighlightColor() const = 0;
#endif

    // Metrics.
    virtual float platformFocusRingWidth() const = 0;
    virtual int minimumMenuListSize(const ComputedStyle&) const = 0;

    // UA style sheets (UserAgentStyle).
    virtual WTF::String extraDefaultStyleSheet() const = 0;
#if ENABLE(ATTACHMENT_ELEMENT)
    virtual WTF::String attachmentStyleSheet() const = 0;
#endif

    // Control style adjustment (Adjuster, BuilderState). adjustStyle dispatches to
    // every style-only per-appearance adjust* virtual exactly as RenderTheme does.
    virtual void adjustStyle(ComputedStyle&, const ComputedStyle& parentStyle, const WebCore::Element*) = 0;
    virtual bool hasAppearanceForElementTypeFromUAStyle(const WebCore::Element&) const = 0;
    virtual void adjustSliderThumbSize(ComputedStyle&, const WebCore::Element*) const = 0;
    virtual void adjustTextControlInnerContainerStyle(ComputedStyle&, const ComputedStyle& shadowHostStyle, const WebCore::Element* shadowHost) const = 0;
    virtual void adjustTextControlInnerPlaceholderStyle(ComputedStyle&, const ComputedStyle& shadowHostStyle, const WebCore::Element* shadowHost) const = 0;
    virtual void adjustTextControlInnerTextStyle(ComputedStyle&, const ComputedStyle& shadowHostStyle, const WebCore::Element* shadowHost) const = 0;
    virtual bool isControlStyled(const ComputedStyle&) const = 0;
    virtual bool supportsBoxShadow(const ComputedStyle&) const = 0;
    virtual bool supportsHover() const = 0;
    virtual bool supportsMeter(StyleAppearance) const = 0;
    virtual bool mayNeedBleedAvoidance(const ComputedStyle&) const = 0;

    // Cache invalidation shared with the renderer theme (one source of truth).
    // platformColorsDidChange() clears the style-side caches and then runs the
    // platform-colors notifier below (page restyle when one is registered);
    // purgeCaches() only clears the caches.
    virtual void platformColorsDidChange() = 0;
    virtual void purgeCaches() = 0;
};

// Process-wide theme, installed once before the first style resolution.
// Reinstalling the same theme is idempotent; a different theme is an error.
// Access before installation fails closed, without a generic fallback.
WEBCORE_EXPORT StyleTheme& defaultStyleTheme();
WEBCORE_EXPORT void setDefaultStyleTheme(StyleTheme&);

// Observer for platform color changes (accent, light/dark): style cannot restyle
// pages itself, so the integrated installer (stylecompose) registers one that
// restyles every page. A theme calls notifyPlatformColorsDidChange() after it has
// cleared its caches. With no notifier (isolated cssstyle) only the caches clear.
// Registering the same function again is idempotent; a different one is an error.
using PlatformColorsDidChangeNotifier = void (*)();
WEBCORE_EXPORT void setPlatformColorsDidChangeNotifier(PlatformColorsDidChangeNotifier);
WEBCORE_EXPORT void notifyPlatformColorsDidChange();

} // namespace Style
} // namespace WebCore
