/*
 * Copyright (C) 2011-2025 Apple Inc. All rights reserved.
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
#include "RenderCombineText.h"

#include "RenderBlock.h"
#include "RenderObjectInlines.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <WebCore/InlineRendererStageClients.h>
#include <WebCore/InlineRendererStageState.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderCombineText);

RenderCombineText::RenderCombineText(Text& textNode, const String& string)
    : RenderText(Type::CombineText, textNode, string)
    , m_isCombined(false)
    , m_needsFontUpdate(false)
{
    ASSERT(isRenderCombineText());
}

RenderCombineText::~RenderCombineText() = default;

void RenderCombineText::styleDidChange(Style::Difference diff, const Style::ComputedStyle* oldStyle)
{
    // FIXME: This is pretty hackish.
    // Only cache a new font style if our old one actually changed. We do this to avoid
    // clobbering width variants and shrink-to-fit changes, since we won't recombine when
    // the font doesn't change.
    if (!oldStyle || !oldStyle->fontCascadeEqual(style()))
        m_combineFontStyle = Style::ComputedStyle::clonePtr(style());

    RenderText::styleDidChange(diff, oldStyle);

    if (m_isCombined && selfNeedsLayout()) {
        // Layouts cause the text to be recombined; therefore, only only un-combine when the style diff causes a layout.
        RenderText::setRenderedText(originalText()); // This RenderCombineText has been combined once. Restore the original text for the next combineText().
        m_isCombined = false;
    }

    setNeedsFontUpdate();
}

void RenderCombineText::setRenderedText(const String& text)
{
    RenderText::setRenderedText(text);

    setNeedsFontUpdate();
}

std::optional<FloatPoint> RenderCombineText::computeTextOrigin(const FloatRect& boxRect) const
{
    return inlineRendererPaintClient(*this).computeTextOrigin(*this, boxRect);
}

String RenderCombineText::combinedStringForRendering() const
{
    if (m_isCombined) {
        auto originalText = this->originalText();
        ASSERT(!originalText.isNull());
        return originalText;
    }
 
    return { };
}

void RenderCombineText::setNeedsFontUpdate()
{
    m_needsFontUpdate = true;
    // Fitting measures the text, which is layout's work. A tree with no layout engine keeps the
    // flag, and layout fits the text before it first uses it.
    if (!layoutServiceNeverInstalled(*this))
        combineTextIfNeeded();
}

void RenderCombineText::combineTextIfNeeded()
{
    inlineRendererLayoutClient(*this).resolvePendingTextLayoutWork(*this);
}

} // namespace WebCore
