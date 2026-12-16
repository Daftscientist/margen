/*
 * Copyright (C) 2015, 2020 Igalia S.L.
 * Copyright (C) 2024 Sony Interactive Entertainment Inc.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

// The Adwaita helpers that paint or read the current accent color, all defined in Adwaita.cpp. They were split out of
// Adwaita.h so that the style, rendering and theme code, which only needs the metrics and colors, does not see any
// painting API. Only the graphics code (the Adwaita controls and GraphicsContextSkia) includes this header.

#if USE(THEME_ADWAITA)

#include "Adwaita.h"
#include <wtf/Forward.h>

namespace WebCore {
class GraphicsContext;
class FloatRect;
class Path;

namespace Adwaita {

enum class PaintRounded : bool { No, Yes };
void paintFocus(GraphicsContext&, const FloatRect&, int offset, const Color&, PaintRounded = PaintRounded::No);
void paintFocus(GraphicsContext&, const Path&, const Color&);
void paintFocus(GraphicsContext&, const Vector<FloatRect>&, const Color&, PaintRounded = PaintRounded::No);

enum class ArrowDirection { Up, Down };
void paintArrow(GraphicsContext&, const FloatRect&, ArrowDirection, bool useDarkAppearance);

// The accent color the host last set through AdwaitaThemeState (Adwaita blue until it sets one), and the focus ring
// color derived from it.
Color systemAccentColor();
Color systemFocusRingColor();

} // namespace Adwaita
} // namespace WebCore

#endif // USE(THEME_ADWAITA)
