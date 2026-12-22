// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
// Built together with FontCache.cpp for access to its private family map.
#include "FontCache.h"
#include "FontCascadeDescription.h"
#include "font_set.h"
#include <margen/fonts.h>
#include <margen/textshape.h>
#include <wtf/text/CharacterProperties.h>

WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/core/SkData.h>
#include <skia/core/SkStream.h>
#include <skia/ports/SkFontScanner_FreeType.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END

#pragma clang diagnostic error "-Wmissing-prototypes"

namespace WebCore {

class FamilyStyles final : public SkFontStyleSet {
public:
    explicit FamilyStyles(const AtomString& family)
        : name(family)
    {
    }

    int count() override { return faces.size(); }
    void getStyle(int index, SkFontStyle* style, SkString* label) override
    {
        if (style)
            *style = faces[index]->fontStyle();
        if (label)
            label->reset();
    }
    sk_sp<SkTypeface> createTypeface(int index) override { return faces[index]; }
    sk_sp<SkTypeface> matchStyle(const SkFontStyle& style) override { return matchStyleCSS3(style); }

    AtomString name;
    Vector<sk_sp<SkTypeface>> faces;
};

// One immutable snapshot. Keep the original order for fallback even when
// non-adjacent entries are grouped together for CSS face matching.
class FontSetCache final : public SkRefCnt {
public:
    explicit FontSetCache(const margen_fonts_list* list)
    {
        auto scanner = SkFontScanner_Make_FreeType();
        auto count = margen_fonts_count(list);
        const uint8_t* previous = nullptr;
        sk_sp<SkData> data;
        for (size_t i = 0; i < count; ++i) {
            size_t length;
            int64_t index;
            bool namedOnly;
            auto* bytes = margen_fonts_get(list, i, &length, &index, &namedOnly);
            if (!bytes || !length || index > std::numeric_limits<int>::max())
                continue;
            // A typeface can outlive both this snapshot and its Rust source
            // (e.g. glyphs retained in a display list). All TTC faces share data.
            if (previous != bytes || data->size() != length) {
                data = list ? SkData::MakeWithCopy(bytes, length) : SkData::MakeWithoutCopy(bytes, length);
                previous = bytes;
            }
            int faceCount = 1;
            if (index < 0) {
                SkMemoryStream stream(data);
                if (!scanner->scanFile(&stream, &faceCount))
                    continue;
            }
            for (int j = 0; j < faceCount; ++j) {
                auto args = SkFontArguments().setCollectionIndex(index < 0 ? j : static_cast<int>(index));
                auto face = scanner->MakeFromStream(std::make_unique<SkMemoryStream>(data), args);
                if (!face)
                    continue;
                SkString label;
                face->getFamilyName(&label);
                AtomString name { String::fromUTF8(label.c_str()) };
                if (name.isEmpty())
                    continue;
                auto family = find(name);
                if (!family) {
                    family = sk_make_sp<FamilyStyles>(name);
                    families.append(family);
                }
                family->faces.append(face);
                if (!namedOnly)
                    fallback.append(WTF::move(face));
            }
        }
    }

    sk_sp<FamilyStyles> find(const AtomString& name) const
    {
        for (auto& family : families) {
            if (FontCascadeDescription::familyNamesAreEqual(name, family->name))
                return family;
        }
        return nullptr;
    }

    sk_sp<FamilyStyles> match(const char* label) const
    {
        if (families.isEmpty())
            return nullptr;
        if (!label || !*label)
            return families.first();
        AtomString name { String::fromUTF8(label) };
        if (auto exact = find(name))
            return exact;
        if (equalLettersIgnoringASCIICase(name, "serif"_s))
            return generic("Noto Serif"_s);
        if (equalLettersIgnoringASCIICase(name, "monospace"_s)) {
            for (auto& family : families) {
                if (family->faces.first()->isFixedPitch())
                    return family;
            }
            return generic("Noto Sans Mono"_s);
        }
        if (equalLettersIgnoringASCIICase(name, "sans-serif"_s) || equalLettersIgnoringASCIICase(name, "system-ui"_s))
            return generic("Noto Sans"_s);
        return nullptr;
    }

    // Prefer a complete cluster. Otherwise keep the first face covering the
    // base and the largest number of marks. Variation selectors have no ink.
    sk_sp<SkTypeface> forCluster(StringView cluster) const
    {
        Vector<SkUnichar, 8> characters;
        for (auto c : cluster.codePoints()) {
            if (!isDefaultIgnorableCodePoint(c))
                characters.append(c);
        }
        if (characters.isEmpty())
            return nullptr;
        sk_sp<SkTypeface> best;
        size_t bestScore = 0;
        for (auto& face : fallback) {
            if (!face->unicharToGlyph(characters.first()))
                continue;
            size_t score = 1;
            for (size_t i = 1; i < characters.size(); ++i)
                score += !!face->unicharToGlyph(characters[i]);
            if (score == characters.size())
                return face;
            if (score > bestScore) {
                best = face;
                bestScore = score;
            }
        }
        return best;
    }

    Vector<sk_sp<FamilyStyles>> families;
    Vector<sk_sp<SkTypeface>> fallback;

private:
    sk_sp<FamilyStyles> generic(ASCIILiteral name) const
    {
        if (auto family = find(AtomString { name }))
            return family;
        return families.first();
    }
};

// The manager belongs to WebCore's per-thread cache. No process-wide list
// or fontconfig state participates in a lookup.
class MemoryFonts final : public SkFontMgr {
public:
    explicit MemoryFonts(FontPlatformDataCache& platformData)
        : m_platformData(platformData)
    {
    }

    void select(sk_sp<FontSetCache> fonts)
    {
        if (fonts == active)
            return;
        // These two maps use family names and descriptions without a set
        // identity. Drop their entries (including misses) at the boundary.
        // Retained cascades still own their realized ranges, and each set
        // has distinct typefaces for the caches keyed by font. A switch
        // must not advance the generation of those live cascades.
        m_platformData.clear();
        FontCascadeCache::forCurrentThread().invalidate();
        active = WTF::move(fonts);
    }

    sk_sp<FontSetCache> active = sk_make_sp<FontSetCache>(nullptr);

private:
    FontPlatformDataCache& m_platformData;

    int onCountFamilies() const override { return active->families.size(); }
    void onGetFamilyName(int index, SkString* name) const override
    {
        name->set(active->families[index]->name.string().utf8().data());
    }
    sk_sp<SkFontStyleSet> onCreateStyleSet(int index) const override { return active->families[index]; }
    sk_sp<SkFontStyleSet> onMatchFamily(const char* name) const override { return active->match(name); }
    sk_sp<SkTypeface> onMatchFamilyStyle(const char* name, const SkFontStyle& style) const override
    {
        auto family = active->match(name);
        return family ? family->matchStyle(style) : nullptr;
    }
    sk_sp<SkTypeface> onLegacyMakeTypeface(const char* name, SkFontStyle style) const override
    {
        return onMatchFamilyStyle(name, style);
    }
    sk_sp<SkTypeface> onMatchFamilyStyleCharacter(const char* name, const SkFontStyle& style, const char*[], int, SkUnichar c) const override
    {
        if (auto face = onMatchFamilyStyle(name, style); face && face->unicharToGlyph(c))
            return face;
        for (auto& face : active->fallback) {
            if (face->unicharToGlyph(c))
                return face;
        }
        return nullptr;
    }

    // FontCustomPlatformData also uses this manager to open supplied web font bytes.
    sk_sp<SkTypeface> onMakeFromData(sk_sp<SkData> data, int index) const override
    {
        return onMakeFromStreamIndex(std::make_unique<SkMemoryStream>(WTF::move(data)), index);
    }
    sk_sp<SkTypeface> onMakeFromStreamIndex(std::unique_ptr<SkStreamAsset> stream, int index) const override
    {
        return onMakeFromStreamArgs(WTF::move(stream), SkFontArguments().setCollectionIndex(index));
    }
    sk_sp<SkTypeface> onMakeFromStreamArgs(std::unique_ptr<SkStreamAsset> stream, const SkFontArguments& args) const override
    {
        return SkFontScanner_Make_FreeType()->MakeFromStream(WTF::move(stream), args);
    }
    // Paths are host locators. Only the platform service can turn one into bytes.
    sk_sp<SkTypeface> onMakeFromFile(const char*, int) const override { return nullptr; }
};

SkFontMgr& FontCache::fontManager() const
{
    if (!m_fontManager)
        m_fontManager = sk_make_sp<MemoryFonts>(m_fontDataCaches->platformData);
    return *m_fontManager;
}

static MemoryFonts& currentManager()
{
    return static_cast<MemoryFonts&>(FontCache::forCurrentThread().fontManager());
}

} // namespace WebCore

struct margen_textshape_font_set {
    sk_sp<WebCore::FontSetCache> fonts;
};

extern "C" {

margen_textshape_font_set* margen_textshape_font_set_open(const margen_fonts_list* list)
{
    return new margen_textshape_font_set { sk_make_sp<WebCore::FontSetCache>(list) };
}

margen_textshape_font_set* margen_textshape_font_set_current()
{
    return new margen_textshape_font_set { WebCore::currentManager().active };
}

margen_textshape_font_set* margen_textshape_font_set_exchange(const margen_textshape_font_set* replacement)
{
    auto* previous = margen_textshape_font_set_current();
    if (replacement)
        WebCore::currentManager().select(replacement->fonts);
    return previous;
}

bool margen_textshape_font_set_is_current(const margen_textshape_font_set* set)
{
    return set && set->fonts == WebCore::currentManager().active;
}

void margen_textshape_font_set_free(margen_textshape_font_set* set)
{
    delete set;
}

} // extern "C"
