// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once
#include <wtf/AbstractRefCounted.h>
namespace WebCore {
// A font as drawing sees it: graphics contexts and display lists (paintlist) hold fonts by this handle, and the font layer's
// Font (textshape) is one. It sits with the graphics value types because both of those layers name it.
class PaintFont : public AbstractRefCounted {
public:
    virtual ~PaintFont() = default;
    virtual bool isFont() const = 0;
};
}
