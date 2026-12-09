// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "FontFormatSupport.h"

#include "FontCustomPlatformData.h"

namespace WebCore {

bool supportsFontFormat(const String& format)
{
    return FontCustomPlatformData::supportsFormat(format);
}

bool supportsFontTechnology(const FontTechnology& technology)
{
    return FontCustomPlatformData::supportsTechnology(technology);
}

} // namespace WebCore
