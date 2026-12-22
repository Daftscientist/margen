// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "RenderTreeTheme.h"

#include "File.h"
#include "FileList.h"
#include "FontCascade.h"
#include "FormControlTheme.h"
#include "LocalizedStrings.h"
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

FormControlTheme& RenderTreeTheme::formControlTheme()
{
    return FormControlThemeBase::baseTheme();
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

} // namespace WebCore
