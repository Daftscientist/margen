// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebCore's font backend: a FontCascade (a font description turned into fonts, through the FontCache and
// fontconfig), its primary font, glyph lookup with fallback, text widths, and shaped runs from the two shapers,
// WidthIterator (the simple path: one glyph per character from the font's character map) and ComplexTextController
// (the complex path: HarfBuzz through SkiaHarfBuzzFont). Every answer comes from the engine's own code; the Rust side
// (src/fonts.rs) only carries values.
//
// Font descriptions come from the font value crate's C ABI (fontvalues' shim/fontvalues_ffi.cpp). Everything here is
// called on the engine thread only (margen_wtf::engine): the font cache belongs to the thread that uses it. Strings cross as UTF-8 and come back in malloc buffers the caller frees
// with margen_textshape_string_free().
#include "config.h"
#include "ComplexTextController.h"
#include "Font.h"
#include "FontCache.h"
#include "FontCascade.h"
#include "FontCascadeDescription.h"
#include "FontCascadeInlines.h"
#include "GlyphBuffer.h"
#include "GraphicsContext.h"
#include "TextRun.h"
#include "WidthIterator.h"
#include <cstdlib>
#include <cstring>
#include <wtf/text/AtomString.h>
#include <wtf/text/CString.h>
#include <wtf/text/WTFString.h>

// The handles of margen/textshape.h, and those of margen/fontvalues.h it uses, are these engine objects.
namespace WebCore {
class FontGenericFamilies;
class FontCascadeDescription;
class FontCascade;
}
#define MARGEN_FONTVALUES_HANDLE_TYPES
typedef WebCore::FontGenericFamilies margen_fontvalues_generic_families;
typedef WebCore::FontCascadeDescription margen_fontvalues_description;
#define MARGEN_TEXTSHAPE_HANDLE_TYPES
typedef WebCore::FontCascade margen_textshape_cascade;
#include <margen/textshape.h>

// Every C function defined here is declared in margen/textshape.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

namespace {

String fromUTF8(const char* utf8, size_t length)
{
    return String::fromUTF8(std::span { reinterpret_cast<const char8_t*>(utf8), length });
}

char* copyOut(const String& string, size_t* length)
{
    auto utf8 = string.utf8();
    auto* out = static_cast<char*>(std::malloc(utf8.length() + 1));
    RELEASE_ASSERT(out);
    std::memcpy(out, utf8.data(), utf8.length());
    out[utf8.length()] = 0;
    *length = utf8.length();
    return out;
}

// The family of a loaded font, as its typeface names it (fontconfig's family name, not the name that was asked for).
String familyOf(const Font& font)
{
    return font.platformData().familyName();
}

} // namespace

// A run of shaped glyphs, in visual order (left to right), with the font each glyph comes from.
struct margen_textshape_shaped_run {
    struct Glyph {
        uint16_t glyph;
        float advance;
        // The UTF-16 offset in the text of the character the glyph starts at, or -1 when the shaper gives none.
        int64_t offset;
        String family;
    };
    Vector<Glyph> glyphs;
    float width { 0 };
};

extern "C" {

void margen_textshape_string_free(char* string)
{
    std::free(string);
}

// A font cascade over a copy of `description`: its families resolved to fonts through the font cache, which asks
// fontconfig, with no web fonts (no font selector).
FontCascade* margen_textshape_cascade_new(const FontCascadeDescription* description)
{
    auto* cascade = new FontCascade(FontCascadeDescription { *description });
    cascade->update(nullptr);
    return cascade;
}

void margen_textshape_cascade_free(FontCascade* cascade)
{
    delete cascade;
}

// The primary font: the first family of the list that is installed (the font cache's last resort font when none
// is). Returns its family name and fills `info`.
char* margen_textshape_cascade_primary_font(const FontCascade* cascade, margen_textshape_font_info* info, size_t* familyLength)
{
    const Font& font = cascade->primaryFont();
    auto& metrics = font.fontMetrics();
    *info = {
        font.platformData().size(),
        metrics.ascent(),
        metrics.descent(),
        metrics.lineSpacing(),
        metrics.xHeight().value_or(0),
        font.spaceWidth(),
        metrics.unitsPerEm(),
    };
    return copyOut(familyOf(font), familyLength);
}

// The primary font as the drawing vocabulary sees it (a WebCore::PaintFont), with a reference taken for the caller, who
// draws glyphs with it and drops the reference through paintlist.
const margen_paintlist_font* margen_textshape_cascade_primary_paint_font(const FontCascade* cascade)
{
    const Font& font = cascade->primaryFont();
    font.ref();
    // paintlist's handle for a font is the engine's PaintFont.
    return reinterpret_cast<const margen_paintlist_font*>(static_cast<const PaintFont*>(&font));
}

// The glyph the cascade draws `character` with: the first font of the family list that has it, else a system
// fallback font from fontconfig. Returns the font's family name, or null when no installed font has the character.
char* margen_textshape_cascade_glyph(const FontCascade* cascade, uint32_t character, uint16_t* glyph, size_t* familyLength)
{
    auto data = cascade->glyphDataForCharacter(character, false);
    if (!data.isValid() || !data.font)
        return nullptr;
    *glyph = data.glyph;
    return copyOut(familyOf(*data.font), familyLength);
}

// Which shaper the engine picks for the text: 0 simple, 1 complex, 2 simple with glyph overflow (FontCascadeCodePath).
uint8_t margen_textshape_cascade_code_path(const FontCascade* cascade, const char* text, size_t length)
{
    return static_cast<uint8_t>(cascade->codePath(TextRun { fromUTF8(text, length) }));
}

// The width of the text, laid out the way the engine measures it for layout (FontCascade::width picks the shaper).
float margen_textshape_cascade_width(const FontCascade* cascade, const char* text, size_t length, bool rtl)
{
    TextRun run { fromUTF8(text, length), 0, 0, ExpansionBehavior::defaultBehavior(), rtl ? TextDirection::RTL : TextDirection::LTR };
    return cascade->width(run);
}

// Draws the text into a graphics context (paintlist's) as the engine paints a run of text, its baseline starting at
// (x, y); returns the run's width.
float margen_textshape_cascade_draw_text(const FontCascade* cascade, margen_paintlist_context* context, const char* text, size_t length, bool rtl, float x, float y)
{
    TextRun run { fromUTF8(text, length), 0, 0, ExpansionBehavior::defaultBehavior(), rtl ? TextDirection::RTL : TextDirection::LTR };
    // paintlist's handle for a graphics context is the engine's GraphicsContext.
    return cascade->drawText(*reinterpret_cast<GraphicsContext*>(context), run, FloatPoint(x, y)).width();
}

// Shape the text with one of the two shapers: `complex` false runs WidthIterator, true runs ComplexTextController
// (HarfBuzz). `rtl` lays the run out right to left.
margen_textshape_shaped_run* margen_textshape_cascade_shape(const FontCascade* cascade, const char* text, size_t length, bool rtl, bool complex)
{
    TextRun run { fromUTF8(text, length), 0, 0, ExpansionBehavior::defaultBehavior(), rtl ? TextDirection::RTL : TextDirection::LTR };
    GlyphBuffer buffer;
    auto* shaped = new margen_textshape_shaped_run;
    if (complex) {
        ComplexTextController controller(*cascade, run);
        controller.advance(run.length(), &buffer);
        shaped->width = controller.runWidthSoFar();
    } else {
        WidthIterator iterator(*cascade, run);
        iterator.advance(run.length(), buffer);
        iterator.finalize(buffer);
        shaped->width = iterator.runWidthSoFar();
    }
    for (unsigned i = 0; i < buffer.size(); ++i) {
        auto offset = buffer.checkedStringOffsetAt(i, run.length());
        shaped->glyphs.append({
            buffer.glyphAt(i),
            WebCore::width(buffer.advanceAt(i)),
            offset ? static_cast<int64_t>(*offset) : -1,
            familyOf(buffer.fontAt(i)),
        });
    }
    return shaped;
}

size_t margen_textshape_shaped_run_count(const margen_textshape_shaped_run* run)
{
    return run->glyphs.size();
}

float margen_textshape_shaped_run_width(const margen_textshape_shaped_run* run)
{
    return run->width;
}

// Glyph `index` of the run; returns the family name of its font.
char* margen_textshape_shaped_run_glyph(const margen_textshape_shaped_run* run, size_t index, margen_textshape_shaped_glyph* glyph, size_t* familyLength)
{
    auto& entry = run->glyphs[index];
    *glyph = { entry.glyph, entry.advance, entry.offset };
    return copyOut(entry.family, familyLength);
}

void margen_textshape_shaped_run_free(margen_textshape_shaped_run* run)
{
    delete run;
}

// The family fontconfig gives for a family name, when the font cache finds an installed font of that family: the
// name as the font spells it ("ahem" finds "Ahem"), or null when no installed font has the family.
char* margen_textshape_installed_family(const char* family, size_t length, size_t* familyLength)
{
    FontCascadeDescription description;
    description.setSpecifiedSize(16);
    description.setComputedSize(16);
    RefPtr font = FontCache::forCurrentThread().fontForFamily(description, fromUTF8(family, length));
    if (!font)
        return nullptr;
    return copyOut(familyOf(*font), familyLength);
}

} // extern "C"
