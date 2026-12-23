/*
 * (C) 1999 Lars Knoll (knoll@kde.org)
 * (C) 2000 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2004-2017 Apple Inc. All rights reserved.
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

#pragma once

#include "Color.h"
#include "PaintBehavior.h"
#include "RenderStyleConstants.h"
#include "StyleTextDecorationInset.h"
#include "StyleTextDecorationLine.h"
#include "StyleTextDecorationThickness.h"
#include "StyleTextUnderlineOffset.h"
#include <optional>
#include <wtf/OptionSet.h>

namespace WebCore {

class RenderObject;

namespace Style {
class ComputedStyle;
}

// The colour, line style and thickness of each text decoration (underline, overline, line-through) that applies to a
// renderer, collected from the renderer and its ancestors. This is the style half of text decoration painting: it reads
// computed style only and draws nothing. The painter (TextDecorationPainter) draws from it, and accessibility reads it
// to report a text run's decorations, so accessibility needs no painting code.
struct TextDecorationStyles {
    bool NODELETE operator==(const TextDecorationStyles&) const;

    struct DecorationStyleAndColor {
        Color color;
        TextDecorationStyle decorationStyle { TextDecorationStyle::Solid };
        // The originating box's text-decoration-thickness, kept unresolved so each painting box can resolve it
        // against its own font size and zoom. Empty when this TextDecorationStyles has no originator (e.g. a default-constructed
        // override on a marked text that does not set a decoration); the painter then resolves auto against the
        // painting box.
        std::optional<Style::TextDecorationThickness> thickness;

        bool operator==(const DecorationStyleAndColor&) const = default;
    };
    DecorationStyleAndColor underline;
    DecorationStyleAndColor overline;
    DecorationStyleAndColor linethrough;

    std::optional<Style::TextUnderlineOffset> underlineOffset;

    std::optional<Style::TextDecorationInset> inset;
    BoxDecorationBreak boxDecorationBreak { BoxDecorationBreak::Slice };

    // The colour a decoration is drawn in for a given style, honouring the forced-black/white paint behaviours.
    static Color decorationColor(const Style::ComputedStyle&, OptionSet<PaintBehavior> paintBehavior = { });
    // The decorations of `requestedDecorations` that apply to `renderer`: each one comes from the nearest ancestor (or the
    // renderer itself) that sets it. With `firstLineStyle` the first-line style is collected too.
    static TextDecorationStyles forRenderer(const RenderObject&, Style::TextDecorationLine requestedDecorations, bool firstLineStyle = false, OptionSet<PaintBehavior> paintBehavior = { }, std::optional<PseudoElementType> = { });
    // The decorations that have a colour set in `styles`.
    static Style::TextDecorationLine NODELETE decorationsInEffect(const TextDecorationStyles&);
};

} // namespace WebCore
