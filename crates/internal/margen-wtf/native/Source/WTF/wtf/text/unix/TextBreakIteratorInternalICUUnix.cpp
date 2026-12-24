/*
 * Copyright (C) 2017 Igalia S.L.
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

#include "config.h"
#include <wtf/text/TextBreakIteratorInternalICU.h>

#include <locale.h>

namespace WTF {

// LC_MESSAGES is POSIX's; on margen-platform only the C standard's categories are assumed.
#if USE(MARGEN_PLATFORM)
static constexpr int localeCategory = LC_CTYPE;
#else
static constexpr int localeCategory = LC_MESSAGES;
#endif

const char* currentSearchLocaleID()
{
    if (auto* localeDefault = setlocale(localeCategory, nullptr))
        return localeDefault;
    return "";
}

const char* currentTextBreakLocaleID()
{
    if (auto* localeDefault = setlocale(localeCategory, nullptr))
        return localeDefault;
    return "en_us";
}

}
