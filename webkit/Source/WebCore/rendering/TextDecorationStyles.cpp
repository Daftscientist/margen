/*
 * (C) 1999 Lars Knoll (knoll@kde.org)
 * (C) 2000 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2004-2025 Apple Inc. All rights reserved.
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
#include "TextDecorationStyles.h"

#include "HTMLAnchorElement.h"
#include "RenderElementInlines.h"
#include "RenderObjectInlines.h"
#include "RenderText.h"
#include "StyleComputedStyle+GettersInlines.h"

namespace WebCore {

bool TextDecorationStyles::operator==(const TextDecorationStyles& other) const
{
    return underline.color == other.underline.color && overline.color == other.overline.color && linethrough.color == other.linethrough.color
        && underline.decorationStyle == other.underline.decorationStyle && overline.decorationStyle == other.overline.decorationStyle && linethrough.decorationStyle == other.linethrough.decorationStyle
        && underline.thickness == other.underline.thickness && overline.thickness == other.overline.thickness && linethrough.thickness == other.linethrough.thickness
        && underlineOffset == other.underlineOffset
        && inset == other.inset && boxDecorationBreak == other.boxDecorationBreak;
}

static void collectStylesForRenderer(TextDecorationStyles& result, const RenderObject& renderer, Style::TextDecorationLine remainingDecorations, bool firstLineStyle, OptionSet<PaintBehavior> paintBehavior, std::optional<PseudoElementType> pseudoElementType)
{
    auto extractDecorations = [&] (const Style::ComputedStyle& style, Style::TextDecorationLine decorations) {
        if (!decorations.containsAny({ Style::TextDecorationLine::Flag::Underline, Style::TextDecorationLine::Flag::Overline, Style::TextDecorationLine::Flag::LineThrough }))
            return;

        if (!result.inset) {
            result.inset = style.textDecorationInset();
            result.boxDecorationBreak = style.boxDecorationBreak();
        }

        auto color = TextDecorationStyles::decorationColor(style, paintBehavior);
        auto decorationStyle = style.textDecorationStyle();
        auto thickness = style.textDecorationThickness();

        if (decorations.hasUnderline()) {
            remainingDecorations.remove(Style::TextDecorationLine::Flag::Underline);
            result.underline.color = color;
            result.underline.decorationStyle = decorationStyle;
            result.underline.thickness = thickness;
        }
        if (decorations.hasOverline()) {
            remainingDecorations.remove(Style::TextDecorationLine::Flag::Overline);
            result.overline.color = color;
            result.overline.decorationStyle = decorationStyle;
            result.overline.thickness = thickness;
        }
        if (decorations.hasLineThrough()) {
            remainingDecorations.remove(Style::TextDecorationLine::Flag::LineThrough);
            result.linethrough.color = color;
            result.linethrough.decorationStyle = decorationStyle;
            result.linethrough.thickness = thickness;
        }
    };

    auto styleForRenderer = [&] (const RenderObject& renderer) -> CheckedRef<const Style::ComputedStyle> {
        if (pseudoElementType && renderer.style().hasPseudoStyle(*pseudoElementType)) {
            if (auto textRenderer = dynamicDowncast<RenderText>(renderer))
                return *textRenderer->lazyPseudoElementStyle({ *pseudoElementType });
            return *downcast<RenderElement>(renderer).lazyPseudoElementStyle({ *pseudoElementType });
        }
        return firstLineStyle ? renderer.firstLineStyle() : CheckedRef { renderer.style() };
    };

    auto* current = &renderer;
    do {
        CheckedRef style = styleForRenderer(*current);
        extractDecorations(style, style->textDecorationLine());

        if (current->style().display() == Style::DisplayType::RubyText)
            return;

        current = current->parent();

        if (remainingDecorations.isNone())
            break;

    } while (current && !is<HTMLAnchorElement>(current->node()));

    // If we bailed out, use the element we bailed out at (typically a <font> or <a> element).
    if (!remainingDecorations.isNone() && current)
        extractDecorations(styleForRenderer(*current), remainingDecorations);
}

Color TextDecorationStyles::decorationColor(const Style::ComputedStyle& style, OptionSet<PaintBehavior> paintBehavior)
{
    if (paintBehavior.contains(PaintBehavior::ForceBlackText))
        return Color::black;

    if (paintBehavior.contains(PaintBehavior::ForceWhiteText))
        return Color::white;

    return style.visitedDependentTextDecorationColorApplyingColorFilter(paintBehavior);
}

auto TextDecorationStyles::forRenderer(const RenderObject& renderer, Style::TextDecorationLine requestedDecorations, bool firstLineStyle, OptionSet<PaintBehavior> paintBehavior, std::optional<PseudoElementType> pseudoElementType) -> TextDecorationStyles
{
    if (requestedDecorations.isNone())
        return { };

    TextDecorationStyles result;
    collectStylesForRenderer(result, renderer, requestedDecorations, false, paintBehavior, pseudoElementType);
    if (firstLineStyle)
        collectStylesForRenderer(result, renderer, requestedDecorations, true, paintBehavior, pseudoElementType);
    return result;
}

Style::TextDecorationLine TextDecorationStyles::decorationsInEffect(const TextDecorationStyles& style)
{
    OptionSet<Style::TextDecorationLine::Flag> decorations;
    if (style.underline.color.isValid())
        decorations.add(Style::TextDecorationLine::Flag::Underline);
    if (style.overline.color.isValid())
        decorations.add(Style::TextDecorationLine::Flag::Overline);
    if (style.linethrough.color.isValid())
        decorations.add(Style::TextDecorationLine::Flag::LineThrough);
    return decorations;
}

} // namespace WebCore
