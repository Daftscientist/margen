/*
 * Copyright (C) 2025 Igalia S.L.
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
 *
 */

#include "config.h"
#include "SystemFontDatabase.h"

#include "SystemSettings.h"
#include "WebKitFontFamilyNames.h"

namespace WebCore {

// Margen: the system fonts of the GLib port, from the desktop's font setting (SystemSettings). The database itself is in
// the font value crate (fontvalues), which has no backend; this answer is installed into it when the font cache starts
// (FontCache::platformInit), in place of upstream's SystemFontDatabase::platformSystemFontShorthandInfo().
static SystemFontDatabase::SystemFontShorthandInfo systemFontShorthandInfoFromSettings(SystemFontDatabase::FontShorthand)
{
    auto& systemSettings = SystemSettings::singleton();
    auto systemFontFamily = systemSettings.fontFamily();
    // Margen: with no desktop font set, the answer is system-ui, which the font backend resolves. Upstream answers the
    // standard family here, so that a caption would look like body text (webkit.org/b/213507).
    return { systemFontFamily ? AtomString(*systemFontFamily) : WebKitFontFamilyNames::systemUiFamily, systemSettings.fontSize().value_or(16), FontSelectionValue(systemSettings.fontWeight().value_or(400)) };
}

void installSystemFontsFromSettings()
{
    SystemFontDatabase::installPlatformProvider(systemFontShorthandInfoFromSettings);
}

} // namespace WebCore
