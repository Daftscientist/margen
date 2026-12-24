// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "RenderTreeTheme.h"

#include "Adwaita.h"
#include "File.h"
#include "FileList.h"
#include "FontCascade.h"
#include "FormControlTheme.h"
#include "HTMLInputElement.h"
#include "LocalizedStrings.h"
#include "RenderBox.h"
#include "RenderMeter.h"
#include "RenderObjectInlines.h"
#include "RenderProgress.h"
#include "StringTruncator.h"
#include "StyleThemeAdwaita.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

static RenderTreeTheme::Provider themeProvider;

RenderTreeTheme& RenderTreeTheme::singleton()
{
    if (themeProvider)
        return themeProvider();
    static NeverDestroyed<RenderTreeTheme> theme;
    return theme.get();
}

void RenderTreeTheme::setThemeProvider(Provider provider)
{
    themeProvider = provider;
}

namespace {

// What the DOM and the shadow trees of controls ask about the engine's theme (Adwaita): the same answers as RenderThemeAdwaita's,
// so that a control has the same content and padding when nothing draws it.
class AdwaitaFormControlTheme final : public FormControlTheme {
public:
    bool shouldHaveSpinButton(const HTMLInputElement& input) const final { return base().shouldHaveSpinButton(input); }
    bool shouldHaveCapsLockIndicator(const HTMLInputElement& input) const final { return input.isPasswordField(); }
    bool supportsMeter(StyleAppearance appearance) const final { return StyleThemeAdwaita::singleton().supportsMeter(appearance); }
    bool supportsHover() const final { return true; }

    bool popsMenuByArrowKeys() const final { return false; }
    bool popsMenuBySpaceOrReturn() const final { return true; }
    PopupMenuStyle::Size popupMenuSize(const Style::ComputedStyle& style, IntRect& rect) const final { return base().popupMenuSize(style, rect); }
    Style::PaddingBox popupInternalPaddingBox(const Style::ComputedStyle& style) const final { return StyleThemeAdwaita::singleton().popupInternalPaddingBox(style); }

    int sliderTickOffsetFromTrackCenter() const final { return -16; }
    IntSize sliderTickSize() const final { return { 1, 7 }; }
    LayoutUnit sliderTickSnappingThreshold() const final { return base().sliderTickSnappingThreshold(); }

    bool hasSwitchHapticFeedback(SwitchTrigger trigger) const final { return base().hasSwitchHapticFeedback(trigger); }
    Seconds switchAnimationHeldDuration() const final { return base().switchAnimationHeldDuration(); }
    Seconds spinButtonInitialRepeatDelay() const final { return base().spinButtonInitialRepeatDelay(); }
    Seconds spinButtonRepeatDelay() const final { return base().spinButtonRepeatDelay(); }
    Seconds switchAnimationVisuallyOnDuration() const final { return base().switchAnimationVisuallyOnDuration(); }
    float switchPointerTrackingMagnitudeProportion() const final { return base().switchPointerTrackingMagnitudeProportion(); }

    Color datePlaceholderTextColor(const Color& textColor, const Color& backgroundColor) const final { return base().datePlaceholderTextColor(textColor, backgroundColor); }
    void createColorWellSwatchSubtree(HTMLElement& swatch) final { base().createColorWellSwatchSubtree(swatch); }
    void setColorWellSwatchBackground(HTMLElement& swatch, Color color) final { base().setColorWellSwatchBackground(swatch, WTF::move(color)); }

private:
    // RenderTheme's answers where Adwaita has none of its own.
    static FormControlTheme& base() { return FormControlThemeBase::baseTheme(); }
};

} // namespace

FormControlTheme& RenderTreeTheme::formControlTheme()
{
    static NeverDestroyed<AdwaitaFormControlTheme> theme;
    return theme.get();
}

Color RenderTreeTheme::activeSelectionBackgroundColor(OptionSet<StyleColorOptions> options) const
{
    return StyleThemeAdwaita::singleton().activeSelectionBackgroundColor(options);
}

Color RenderTreeTheme::inactiveSelectionBackgroundColor(OptionSet<StyleColorOptions> options) const
{
    return StyleThemeAdwaita::singleton().inactiveSelectionBackgroundColor(options);
}

Color RenderTreeTheme::activeSelectionForegroundColor(OptionSet<StyleColorOptions> options) const
{
    return StyleThemeAdwaita::singleton().activeSelectionForegroundColor(options);
}

Color RenderTreeTheme::inactiveSelectionForegroundColor(OptionSet<StyleColorOptions> options) const
{
    return StyleThemeAdwaita::singleton().inactiveSelectionForegroundColor(options);
}

Color RenderTreeTheme::transformSelectionBackgroundColor(const Color& color, OptionSet<StyleColorOptions> options) const
{
    return StyleThemeAdwaita::singleton().transformSelectionBackgroundColor(color, options);
}

String RenderTreeTheme::fileListDefaultLabel(bool multipleFilesAllowed) const
{
    if (multipleFilesAllowed)
        return fileButtonNoFilesSelectedLabel();
    return fileButtonNoFileSelectedLabel();
}

String RenderTreeTheme::fileListNameForWidth(const FileList* fileList, const FontCascade& font, int width, bool multipleFilesAllowed) const
{
    if (width <= 0)
        return String();

    String string;
    if (fileList->isEmpty())
        string = fileListDefaultLabel(multipleFilesAllowed);
    else if (fileList->length() == 1)
        string = fileList->item(0)->name();
    else
        return StringTruncator::rightTruncate(multipleFileUploadText(fileList->length()), width, font);

    return StringTruncator::centerTruncate(string, width, font);
}

int RenderTreeTheme::minimumMenuListSize(const Style::ComputedStyle& style) const
{
    return StyleThemeAdwaita::singleton().minimumMenuListSize(style);
}

Style::PaddingBox RenderTreeTheme::popupInternalPaddingBox(const Style::ComputedStyle& style) const
{
    return StyleThemeAdwaita::singleton().popupInternalPaddingBox(style);
}

Style::PreferredSizePair RenderTreeTheme::controlSize(StyleAppearance appearance, const FontCascade& font, const Style::PreferredSizePair& zoomedSize, float zoomFactor) const
{
    return StyleThemeAdwaita::singleton().controlSize(appearance, font, zoomedSize, zoomFactor);
}

IntRect RenderTreeTheme::progressBarRectForBounds(const RenderProgress& renderer, const IntRect& bounds) const
{
    bool isHorizontal = renderer.isHorizontalWritingMode();
    return { bounds.x(), bounds.y(), isHorizontal ? bounds.width() : Adwaita::progressBarSize, isHorizontal ? Adwaita::progressBarSize : bounds.height() };
}

FloatSize RenderTreeTheme::meterSizeForBounds(const RenderMeter&, const FloatRect& bounds) const
{
    return bounds.size();
}

bool RenderTreeTheme::isControlContainer(StyleAppearance appearance) const
{
    return appearance != StyleAppearance::Checkbox && appearance != StyleAppearance::Radio;
}

int RenderTreeTheme::baselinePosition(const RenderBox& box) const
{
    return box.isHorizontalWritingMode() ? box.borderBoxHeight() : LayoutUnit(box.borderBoxWidth() / 2.0f);
}

} // namespace WebCore
