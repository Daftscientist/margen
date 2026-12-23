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

#include "FontCascadeFonts.h"
#include "FontCascadeInlines.h"
#include "RenderBlock.h"
#include "RenderObjectInlines.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

const float textCombineMargin = 1.15f; // Allow em + 15% margin

void RenderCombineText::combineTextIfNeededImplementation()
{
    if (!m_needsFontUpdate)
        return;

    // An ancestor element may trigger us to lay out again, even when we're already combined.
    if (m_isCombined)
        RenderText::setRenderedText(originalText());

    m_isCombined = false;
    m_needsFontUpdate = false;

    // text-combine-upright works only in vertical typographic mode.
    if (!writingMode().isVerticalTypographic())
        return;

    auto description = originalFont().fontDescription();
    float emWidth = description.computedSize() * textCombineMargin;

    RefPtr fontSelector = style().fontCascade().fontSelector();

    description.setOrientation(FontOrientation::Horizontal); // We are going to draw combined text horizontally.

    FontCascade horizontalFont(FontCascadeDescription { description }, style().fontCascade());
    horizontalFont.update(fontSelector.copyRef());
    horizontalFont.setLetterSpacing(0);

    GlyphOverflow glyphOverflow;
    glyphOverflow.computeBounds = true;
    // Measure the text in the direction it is painted in: `unicode-bidi: bidi-override` changes which letters are neighbours, and with
    // that the kerning.
    auto measure = [&](const FontCascade& font) {
        auto run = RenderBlock::constructTextRun(text(), style(), ExpansionBehavior::defaultBehavior(), RespectDirection | RespectDirectionOverride);
        run.setCharacterScanForCodePath(!canUseSimpleFontCodePath());
        return font.width(run, nullptr, &glyphOverflow);
    };
    float combinedTextWidth = measure(horizontalFont);

    float bestFitDelta = combinedTextWidth - emWidth;
    auto bestFitDescription = description;

    m_isCombined = combinedTextWidth <= emWidth;

    if (m_isCombined) {
        m_combineFontStyle->setFontDescription(WTF::move(description)); // Need to change font orientation to horizontal.
        m_combineFontStyle->mutableFontCascadeWithoutUpdate().setLetterSpacing(0);
    } else {
        // Need to try compressed glyphs.
        static constexpr auto widthVariants = WTF::toArray<FontWidthVariant>({ FontWidthVariant::HalfWidth, FontWidthVariant::ThirdWidth, FontWidthVariant::QuarterWidth });
        for (auto widthVariant : widthVariants) {
            description.setWidthVariant(widthVariant); // When modifying this, make sure to keep it in sync with FontPlatformData::isForTextCombine()!

            FontCascade compressedFont(FontCascadeDescription { description }, style().fontCascade());
            compressedFont.update(fontSelector.copyRef());
            compressedFont.setLetterSpacing(0);

            glyphOverflow.left = glyphOverflow.top = glyphOverflow.right = glyphOverflow.bottom = 0;
            float runWidth = measure(compressedFont);
            if (runWidth <= emWidth) {
                combinedTextWidth = runWidth;
                m_isCombined = true;

                // Replace my font with the new one.
                m_combineFontStyle->setFontDescription(WTF::move(description));
                m_combineFontStyle->mutableFontCascadeWithoutUpdate().setLetterSpacing(0);
                break;
            }

            float widthDelta = runWidth - emWidth;
            if (widthDelta < bestFitDelta) {
                bestFitDelta = widthDelta;
                bestFitDescription = description;
            }
        }
    }

    if (!m_isCombined) {
        float scaleFactor = std::max(0.4f, emWidth / (emWidth + bestFitDelta));
        float originalSize = bestFitDescription.computedSize();
        do {
            float computedSize = originalSize * scaleFactor;
            bestFitDescription.setComputedSize(computedSize);
            m_combineFontStyle->setFontDescription(FontCascadeDescription { bestFitDescription });

            FontCascade compressedFont(FontCascadeDescription { bestFitDescription }, style().fontCascade());
            compressedFont.update(fontSelector.copyRef());
            compressedFont.setLetterSpacing(0);

            glyphOverflow.left = glyphOverflow.top = glyphOverflow.right = glyphOverflow.bottom = 0;
            float runWidth = measure(compressedFont);
            if (runWidth <= emWidth) {
                combinedTextWidth = runWidth;
                m_isCombined = true;
                m_combineFontStyle->mutableFontCascadeWithoutUpdate().setLetterSpacing(0);
                break;
            }
            scaleFactor -= 0.05f;
        } while (scaleFactor >= 0.4f);
    }

    if (m_isCombined) {
        static NeverDestroyed<String> objectReplacementCharacterString = span(objectReplacementCharacter);
        RenderText::setRenderedText(objectReplacementCharacterString.get());
        m_combinedTextWidth = combinedTextWidth;
        m_combinedTextAscent = glyphOverflow.top;
        m_combinedTextDescent = glyphOverflow.bottom;
        setNeedsLayout();
    }
}

} // namespace WebCore
