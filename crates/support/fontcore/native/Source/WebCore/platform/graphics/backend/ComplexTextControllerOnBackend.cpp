/*
 * Copyright (C) 2024 Igalia S.L.
 * Copyright (c) 2026 Margen contributors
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

// The complex text path on the font backend (FontBackend.h), in place of the Skia port's
// skia/ComplexTextControllerSkia.cpp. Splitting the text into runs of one script is the engine's own (ICU); each run is
// shaped by the font's face (for Skia, with HarfBuzz in textshape's SkiaFontFace), and the shaped glyphs become a
// ComplexTextRun here, as the Skia port made one from a HarfBuzz buffer.

#include "config.h"
#include "ComplexTextController.h"

#if USE(SKIA)

#include "FontBackend.h"
#include "FontCascadeInlines.h"
#include "SurrogatePairAwareTextIterator.h"
#include "TextFlags.h"
#include "TextRun.h"
#include <unicode/uscript.h>

namespace WebCore {

ComplexTextController::ComplexTextRun::ComplexTextRun(const FontBackendShapedRun& shapedRun, const Font& font, std::span<const char16_t> characters, unsigned stringLocation, unsigned indexBegin, unsigned indexEnd)
    : m_initialAdvance(0, 0)
    , m_font(font)
    , m_characters(characters)
    , m_indexBegin(indexBegin)
    , m_indexEnd(indexEnd)
    , m_glyphCount(shapedRun.glyphs.size())
    , m_stringLocation(stringLocation)
    , m_isLTR(shapedRun.isLTR)
{
    if (!m_glyphCount)
        return;

    m_glyphs.grow(m_glyphCount);
    m_baseAdvances.grow(m_glyphCount);
    m_glyphOrigins.grow(m_glyphCount);
    m_coreTextIndices.grow(m_glyphCount);

    // The backend gives the glyphs in visual order, so a right-to-left run needs no flipping.
    for (unsigned i = 0; i < m_glyphCount; ++i) {
        m_coreTextIndices[i] = shapedRun.stringIndices[i];

        auto glyph = shapedRun.glyphs[i];
        m_glyphs[i] = glyph;
        if (m_font->isZeroWidthSpaceGlyph(glyph) || !m_font->platformData().size()) {
            m_baseAdvances[i] = { };
            m_glyphOrigins[i] = { };
            continue;
        }

        m_baseAdvances[i] = shapedRun.advances[i];
        m_glyphOrigins[i] = shapedRun.offsets[i];
    }
    m_initialAdvance = toFloatSize(m_glyphOrigins[0]);
}

static std::optional<UScriptCode> characterScript(char32_t character)
{
    UErrorCode errorCode = U_ZERO_ERROR;
    UScriptCode script = uscript_getScript(character, &errorCode);
    if (U_FAILURE(errorCode))
        return std::nullopt;
    return script;
}

// OpenType has one script tag for both kinds of kana, so fonts have rules, such as kerning, between the two, and Japanese
// text that mixes them is shaped as one run.
static bool isSameOpenTypeScript(UScriptCode a, UScriptCode b)
{
    auto isKana = [](UScriptCode script) {
        return script == USCRIPT_HIRAGANA || script == USCRIPT_KATAKANA || script == USCRIPT_KATAKANA_OR_HIRAGANA;
    };
    return a == b || (isKana(a) && isKana(b));
}

struct ScriptRun {
    unsigned startIndex;
    unsigned endIndex;
    UScriptCode script;
};

static std::optional<ScriptRun> findNextRun(std::span<const char16_t> characters, unsigned offset)
{
    SurrogatePairAwareTextIterator textIterator(characters.subspan(offset), offset, characters.size());
    char32_t character;
    unsigned clusterLength = 0;
    if (!textIterator.consume(character, clusterLength))
        return std::nullopt;

    auto currentScript = characterScript(character);
    if (!currentScript)
        return std::nullopt;

    unsigned startIndex = offset;
    for (textIterator.advance(clusterLength); textIterator.consume(character, clusterLength); textIterator.advance(clusterLength)) {
        if (FontCascade::treatAsZeroWidthSpace(character))
            continue;

        auto nextScript = characterScript(character);
        if (!nextScript)
            return std::nullopt;

        // §5.1 Handling Characters with the Common Script Property.
        // Programs must resolve any of the special Script property values, such as Common,
        // based on the context of the surrounding characters. A simple heuristic uses the
        // script of the preceding character, which works well in many cases.
        // http://www.unicode.org/reports/tr24/#Common.
        //
        // FIXME: cover all other cases mentioned in the spec (ie. brackets or quotation marks).
        // https://bugs.webkit.org/show_bug.cgi?id=177003.
        //
        // If next script is inherited or common, keep using the current script.
        if (nextScript == USCRIPT_INHERITED || nextScript == USCRIPT_COMMON)
            continue;
        // If current script is inherited or common, set the next script as current.
        if (currentScript == USCRIPT_INHERITED || currentScript == USCRIPT_COMMON) {
            currentScript = nextScript;
            continue;
        }

        if (!isSameOpenTypeScript(*currentScript, *nextScript) && !uscript_hasScript(character, currentScript.value()))
            return std::optional<ScriptRun>({ startIndex, textIterator.currentIndex(), currentScript.value() });
    }

    return std::optional<ScriptRun>({ startIndex, textIterator.currentIndex(), currentScript.value() });
}

struct LTR {
    size_t offset { 0 };
};

struct RTL {
    size_t offset { 0 };
    Vector<ScriptRun, 1> runList;
};

template <typename IterationData>
static void forEachScriptRun(const std::span<const char16_t>& characters, Function<void(const ScriptRun&)>&& callback)
{
    IterationData data;

    while (data.offset < characters.size()) {
        auto run = findNextRun(characters, data.offset);
        if (!run)
            break;
        data.offset = run->endIndex;
        if constexpr (std::is_same_v<IterationData, LTR>)
            callback(*run);
        else
            data.runList.append(run.value());
    }

    if constexpr (std::is_same_v<IterationData, RTL>) {
        for (auto reverseIterator = data.runList.rbegin(); reverseIterator != data.runList.rend(); ++reverseIterator)
            callback(*reverseIterator);
    }
}

void ComplexTextController::collectComplexTextRunsForCharacters(std::span<const char16_t> characters, unsigned stringLocation, const Font* font)
{
    ASSERT(!characters.empty());

    auto* face = font ? font->platformData().face() : nullptr;
    if (!face) {
        // No font (or a font without a face): a run of missing glyphs from the primary font.
        m_complexTextRuns.append(ComplexTextRun::create(m_fontCascade->primaryFont(), characters, stringLocation, 0, characters.size(), m_run->ltr()));
        return;
    }

    FontBackendShapingRequest request;
    request.characters = characters;
    request.locale = m_fontCascade->fontDescription().computedLocale();
    request.enableKerning = m_fontCascade->enableKerning();
    if (!m_mayUseNaturalWritingDirection || m_run->directionalOverride())
        request.direction = m_run->rtl() ? TextDirection::RTL : TextDirection::LTR;

    auto shapeFunction = [&](const ScriptRun& run) {
        request.start = run.startIndex;
        request.end = run.endIndex;
        request.script = run.script;
        auto shapedRun = face->shape(request);
        m_complexTextRuns.append(ComplexTextRun::create(shapedRun, *font, characters, stringLocation, run.startIndex, run.endIndex));
    };
    if (m_run->ltr())
        forEachScriptRun<LTR>(characters, WTF::move(shapeFunction));
    else
        forEachScriptRun<RTL>(characters, WTF::move(shapeFunction));
}

} // namespace WebCore

#endif // USE(SKIA)
