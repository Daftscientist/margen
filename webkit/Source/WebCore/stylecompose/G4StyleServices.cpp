// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "G4StyleServices.h"

#include "PlatformRenderTheme.h"
#include "RenderTheme.h"
#include "StyleTheme.h"
#include "StyleScopeInvalidationAdapter.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore::StyleCompose {

using namespace Style;

namespace {

// Transitional upper forwarding (ledger entry T-P7-theme, owner P7, removal R):
// each operation is the exact RenderTheme call cssstyle makes today.
class LegacyStyleTheme final : public StyleTheme {
public:
    WebCore::Color systemColor(CSSValueID id, OptionSet<StyleColorOptions> options) const final { return RenderTheme::singleton().systemColor(id, options); }
    WebCore::Color focusRingColor(OptionSet<StyleColorOptions> options) const final { return RenderTheme::singleton().focusRingColor(options); }
    WebCore::Color activeSelectionBackgroundColor(OptionSet<StyleColorOptions> options) const final { return RenderTheme::singleton().activeSelectionBackgroundColor(options); }
    WebCore::Color inactiveSelectionBackgroundColor(OptionSet<StyleColorOptions> options) const final { return RenderTheme::singleton().inactiveSelectionBackgroundColor(options); }
    WebCore::Color activeSelectionForegroundColor(OptionSet<StyleColorOptions> options) const final { return RenderTheme::singleton().activeSelectionForegroundColor(options); }
    WebCore::Color inactiveSelectionForegroundColor(OptionSet<StyleColorOptions> options) const final { return RenderTheme::singleton().inactiveSelectionForegroundColor(options); }
    WebCore::Color activeListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions> options) const final { return RenderTheme::singleton().activeListBoxSelectionBackgroundColor(options); }
    WebCore::Color inactiveListBoxSelectionBackgroundColor(OptionSet<StyleColorOptions> options) const final { return RenderTheme::singleton().inactiveListBoxSelectionBackgroundColor(options); }
    WebCore::Color activeListBoxSelectionForegroundColor(OptionSet<StyleColorOptions> options) const final { return RenderTheme::singleton().activeListBoxSelectionForegroundColor(options); }
    WebCore::Color inactiveListBoxSelectionForegroundColor(OptionSet<StyleColorOptions> options) const final { return RenderTheme::singleton().inactiveListBoxSelectionForegroundColor(options); }
    WebCore::Color textSearchHighlightColor(OptionSet<StyleColorOptions> options) const final { return RenderTheme::singleton().textSearchHighlightColor(options); }
    WebCore::Color annotationHighlightBackgroundColor(OptionSet<StyleColorOptions> options) const final { return RenderTheme::singleton().annotationHighlightBackgroundColor(options); }
    WebCore::Color annotationHighlightForegroundColor(OptionSet<StyleColorOptions> options) const final { return RenderTheme::singleton().annotationHighlightForegroundColor(options); }
    WebCore::Color defaultButtonTextColor(OptionSet<StyleColorOptions> options) const final { return RenderTheme::singleton().defaultButtonTextColor(options); }
#if ENABLE(CSS_TAP_HIGHLIGHT_COLOR)
    WebCore::Color tapHighlightColor() const final { return RenderTheme::tapHighlightColor(); }
#endif
    float platformFocusRingWidth() const final { return RenderTheme::singleton().platformFocusRingWidth(); }
    int minimumMenuListSize(const ComputedStyle& style) const final { return RenderTheme::singleton().minimumMenuListSize(style); }
    String extraDefaultStyleSheet() const final { return RenderTheme::singleton().extraDefaultStyleSheet(); }
#if ENABLE(ATTACHMENT_ELEMENT)
    String attachmentStyleSheet() const final { return RenderTheme::singleton().attachmentStyleSheet(); }
#endif
    void adjustStyle(ComputedStyle& style, const ComputedStyle& parentStyle, const Element* element) final { RenderTheme::singleton().adjustStyle(style, parentStyle, element); }
    bool hasAppearanceForElementTypeFromUAStyle(const Element& element) const final { return RenderTheme::hasAppearanceForElementTypeFromUAStyle(element); }
    void adjustSliderThumbSize(ComputedStyle& style, const Element* element) const final { RenderTheme::singleton().adjustSliderThumbSize(style, element); }
    void adjustTextControlInnerContainerStyle(ComputedStyle& style, const ComputedStyle& shadowHostStyle, const Element* shadowHost) const final { RenderTheme::singleton().adjustTextControlInnerContainerStyle(style, shadowHostStyle, shadowHost); }
    void adjustTextControlInnerPlaceholderStyle(ComputedStyle& style, const ComputedStyle& shadowHostStyle, const Element* shadowHost) const final { RenderTheme::singleton().adjustTextControlInnerPlaceholderStyle(style, shadowHostStyle, shadowHost); }
    void adjustTextControlInnerTextStyle(ComputedStyle& style, const ComputedStyle& shadowHostStyle, const Element* shadowHost) const final { RenderTheme::singleton().adjustTextControlInnerTextStyle(style, shadowHostStyle, shadowHost); }
    bool isControlStyled(const ComputedStyle& style) const final { return RenderTheme::singleton().isControlStyled(style); }
    bool supportsBoxShadow(const ComputedStyle& style) const final { return RenderTheme::singleton().supportsBoxShadow(style); }
    bool mayNeedBleedAvoidance(const ComputedStyle& style) const final { return RenderTheme::singleton().mayNeedBleedAvoidance(style); }
    bool supportsHover() const final { return RenderTheme::singleton().supportsHover(); }
    bool supportsMeter(StyleAppearance appearance) const final { return RenderTheme::singleton().supportsMeter(appearance); }
    void platformColorsDidChange() final { RenderTheme::singleton().platformColorsDidChange(); }
    void purgeCaches() final { RenderTheme::singleton().purgeCaches(); }
};

StyleTheme* installedTheme;

} // namespace

void initializeG4StyleServices()
{
    static NeverDestroyed<LegacyStyleTheme> theme;
    RELEASE_ASSERT(!installedTheme || installedTheme == &theme.get());
    installedTheme = &theme.get();
    Style::setDefaultStyleTheme(theme.get());
    initializeScopeInvalidationServices();
}

bool g4StyleServicesInitialized()
{
    return installedTheme;
}

StyleTheme& integratedStyleTheme()
{
    RELEASE_ASSERT(installedTheme);
    return *installedTheme;
}

} // namespace WebCore::StyleCompose
