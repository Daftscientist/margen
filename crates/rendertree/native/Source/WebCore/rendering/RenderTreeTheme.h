// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/Color.h>
#include <WebCore/FloatSize.h>
#include <WebCore/IntRect.h>
#include <WebCore/ScrollTypes.h>
#include <WebCore/StyleAppearance.h>
#include <WebCore/StylePadding.h>
#include <WebCore/StylePreferredSize.h>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/Seconds.h>

namespace WebCore {

class Element;
class FileList;
class FloatRect;
class FontCascade;
class FormControlTheme;
class RenderAttachment;
class RenderBox;
class RenderElement;
class RenderMeter;
class RenderProgress;
enum class StyleColorOptions : uint8_t;

namespace Style {
class ComputedStyle;
}

// What the render tree and its layout ask the native theme: selection colours, the texts and timings of native controls,
// the sizes and baselines controls are laid out with, and the facts the DOM asks through the render layer
// (FormControlTheme). RenderTheme, which also draws the controls, implements it in the engine; the default bodies here
// are the answers of the engine's theme, used when nothing is set, so controls have the same size with and without it.
class RenderTreeTheme {
public:
    virtual ~RenderTreeTheme() = default;

    enum class InnerSpinButtonLayout { Vertical, HorizontalUpLeft, HorizontalUpRight };

    virtual FormControlTheme& formControlTheme();

    virtual Color activeSelectionBackgroundColor(OptionSet<StyleColorOptions>) const;
    virtual Color inactiveSelectionBackgroundColor(OptionSet<StyleColorOptions>) const;
    virtual Color activeSelectionForegroundColor(OptionSet<StyleColorOptions>) const;
    virtual Color inactiveSelectionForegroundColor(OptionSet<StyleColorOptions>) const;
    virtual Color transformSelectionBackgroundColor(const Color&, OptionSet<StyleColorOptions>) const;

    // What a file upload control shows while no file is chosen; layout measures it too.
    virtual String fileListDefaultLabel(bool multipleFilesAllowed) const;
    // The text of a file upload control, cut to the width.
    virtual String fileListNameForWidth(const FileList*, const FontCascade&, int width, bool multipleFilesAllowed) const;

    virtual ScrollbarWidth scrollbarWidthStyleForPart(StyleAppearance) { return ScrollbarWidth::Auto; }
    virtual InnerSpinButtonLayout innerSpinButtonLayout(const RenderElement&) const { return InnerSpinButtonLayout::Vertical; }

    // Zero when the theme does not animate progress bars.
    virtual Seconds animationRepeatIntervalForProgressBar(const RenderProgress&) const { return 0_s; }
    virtual Seconds animationDurationForProgressBar() const { return 0_s; }

    // The metrics that controls are laid out with. Sizes are in zoomed coordinates.
    virtual int minimumMenuListSize(const Style::ComputedStyle&) const;
    virtual Style::PaddingBox popupInternalPaddingBox(const Style::ComputedStyle&) const;
    virtual Style::PreferredSizePair controlSize(StyleAppearance, const FontCascade&, const Style::PreferredSizePair&, float zoomFactor) const;
    virtual float adjustedMaximumLogicalWidthForControl(const Style::ComputedStyle&, const Element&, float maximumLogicalWidth) const { return maximumLogicalWidth; }
    virtual IntRect progressBarRectForBounds(const RenderProgress&, const IntRect& bounds) const;
    virtual FloatSize meterSizeForBounds(const RenderMeter&, const FloatRect& bounds) const;
    // Controls with content of their own (a button, a text field) take their baseline from it. The others, check boxes and
    // radio buttons, are given one by the theme.
    virtual bool isControlContainer(StyleAppearance) const;
    virtual int baselinePosition(const RenderBox&) const;
#if ENABLE(ATTACHMENT_ELEMENT)
    virtual int attachmentBaseline(const RenderAttachment&) const { return -1; }
#endif
    // Grows the area a control may draw in beyond its box.
    virtual void adjustRepaintRect(const RenderBox&, FloatRect&) { }

    static RenderTreeTheme& singleton();
    using Provider = RenderTreeTheme& (*)();
    static void setThemeProvider(Provider);
};

} // namespace WebCore
