// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/Color.h>
#include <WebCore/ScrollTypes.h>
#include <WebCore/StyleAppearance.h>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/Seconds.h>

namespace WebCore {

class FileList;
class FontCascade;
class FormControlTheme;
class RenderElement;
class RenderProgress;
enum class StyleColorOptions : uint8_t;

// What the render tree asks the native theme while it builds and updates renderers: selection colours, the texts and
// timings of native controls, and the facts the DOM asks through the render layer (FormControlTheme). RenderTheme, which
// also draws the controls, implements it in the engine; the default bodies here are RenderTheme's base answers, used when
// nothing is set.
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

    static RenderTreeTheme& singleton();
    using Provider = RenderTreeTheme& (*)();
    static void setThemeProvider(Provider);
};

} // namespace WebCore
