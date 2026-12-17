/*
 * Copyright (C) 2007-2026 Apple Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "LegacyTextLayout.h"

#include "ComplexTextController.h"
#include "FontCascade.h"
#include "FontCascadeInlines.h"
#include "RenderBlock.h"
#include "RenderText.h"
#include "TextRun.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

class TextLayout {
    WTF_MAKE_TZONE_ALLOCATED_INLINE(TextLayout);
public:
    static bool isNeeded(RenderText& text, const FontCascade& fontCascade)
    {
        TextRun run = RenderBlock::constructTextRun(text, protect(text.style()));
        return fontCascade.codePath(run) == FontCascade::CodePath::Complex;
    }

    TextLayout(RenderText& text, const FontCascade& fontCascade, float xPos)
        : m_fontCascade(fontCascade)
        , m_run(constructTextRun(text, xPos))
        , m_controller(makeUniqueRef<ComplexTextController>(m_fontCascade, m_run, true))
    {
    }

    float width(unsigned from, unsigned len, SingleThreadWeakHashSet<const Font>* fallbackFonts)
    {
        m_controller->advance(from, 0, GlyphIterationStyle::ByWholeGlyphs, fallbackFonts);
        float beforeWidth = m_controller->runWidthSoFar();
        if (m_fontCascade.wordSpacing() && from && FontCascade::treatAsSpace(m_run[from]))
            beforeWidth += m_fontCascade.wordSpacing();
        m_controller->advance(from + len, 0, GlyphIterationStyle::ByWholeGlyphs, fallbackFonts);
        float afterWidth = m_controller->runWidthSoFar();
        return afterWidth - beforeWidth;
    }

private:
    static TextRun constructTextRun(RenderText& text, float xPos)
    {
        TextRun run = RenderBlock::constructTextRun(text, protect(text.style()));
        run.setXPos(xPos);
        return run;
    }

    // ComplexTextController has only references to its FontCascade and TextRun so they must be kept alive here.
    FontCascade m_fontCascade;
    TextRun m_run;
    const UniqueRef<ComplexTextController> m_controller;
};

void TextLayoutDeleter::operator()(TextLayout* layout) const
{
    delete layout;
}

std::unique_ptr<TextLayout, TextLayoutDeleter> legacyTextLayout(const FontCascade& fontCascade, RenderText& text, float xPos, bool collapseWhiteSpace)
{
    if (!collapseWhiteSpace || !TextLayout::isNeeded(text, fontCascade))
        return nullptr;
    return std::unique_ptr<TextLayout, TextLayoutDeleter>(new TextLayout(text, fontCascade, xPos));
}

} // namespace WebCore
