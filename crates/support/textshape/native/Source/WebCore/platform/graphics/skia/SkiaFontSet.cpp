// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "SkiaFontSet.h"

#if USE(SKIA) && defined(MARGEN_FONT_SET)

#include "FontCascadeDescription.h"
#include "SkiaFontBackend.h"
#include <margen/fonts.h>
#include <wtf/text/CharacterProperties.h>

WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/core/SkData.h>
#include <skia/core/SkStream.h>
#include <skia/ports/SkFontScanner_FreeType.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END

namespace WebCore {

Ref<SkiaFontSet> SkiaFontSet::create(const margen_fonts_list* list)
{
    return adoptRef(*new SkiaFontSet(list));
}

SkiaFontSet::SkiaFontSet(const margen_fonts_list* list)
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
        // A typeface can outlive both this snapshot and its Rust source (e.g. glyphs retained in a display list). All
        // faces of a collection share the data. The bundled fonts are static; a list's bytes are copied.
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
                family = sk_make_sp<SkiaFamilyStyles>(name);
                families.append(family);
            }
            family->faces.append(face);
            if (!namedOnly)
                fallback.append(WTF::move(face));
        }
    }
}

sk_sp<SkiaFamilyStyles> SkiaFontSet::find(const AtomString& name) const
{
    for (auto& family : families) {
        if (FontCascadeDescription::familyNamesAreEqual(name, family->name))
            return family;
    }
    return nullptr;
}

sk_sp<SkiaFamilyStyles> SkiaFontSet::match(const char* label) const
{
    if (families.isEmpty())
        return nullptr;
    if (!label || !*label)
        return families.first();
    AtomString name { String::fromUTF8(label) };
    if (auto exact = find(name))
        return exact;
    if (equalLettersIgnoringASCIICase(name, "serif"_s))
        return generic(defaultSerifFamily);
    if (equalLettersIgnoringASCIICase(name, "monospace"_s)) {
        for (auto& family : families) {
            if (family->faces.first()->isFixedPitch())
                return family;
        }
        return generic("Noto Sans Mono"_s);
    }
    // "sans" is what the font cache asks for in place of system-ui when no desktop font is set (SystemSettings::defaultSystemFont()).
    if (equalLettersIgnoringASCIICase(name, "sans-serif"_s) || equalLettersIgnoringASCIICase(name, "system-ui"_s)
        || equalLettersIgnoringASCIICase(name, "sans"_s))
        return generic("Noto Sans"_s);
    return nullptr;
}

sk_sp<SkiaFamilyStyles> SkiaFontSet::generic(ASCIILiteral name) const
{
    if (auto family = find(AtomString { name }))
        return family;
    return families.first();
}

sk_sp<SkTypeface> SkiaFontSet::forCluster(StringView cluster) const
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

SkiaFontManager::SkiaFontManager()
    : m_active(SkiaFontSet::create(nullptr))
{
}

int SkiaFontManager::onCountFamilies() const
{
    return m_active->families.size();
}

void SkiaFontManager::onGetFamilyName(int index, SkString* name) const
{
    name->set(m_active->families[index]->name.string().utf8().data());
}

sk_sp<SkFontStyleSet> SkiaFontManager::onCreateStyleSet(int index) const
{
    return m_active->families[index];
}

sk_sp<SkFontStyleSet> SkiaFontManager::onMatchFamily(const char* name) const
{
    return m_active->match(name);
}

sk_sp<SkTypeface> SkiaFontManager::onMatchFamilyStyle(const char* name, const SkFontStyle& style) const
{
    auto family = m_active->match(name);
    return family ? family->matchStyle(style) : nullptr;
}

sk_sp<SkTypeface> SkiaFontManager::onLegacyMakeTypeface(const char* name, SkFontStyle style) const
{
    return onMatchFamilyStyle(name, style);
}

sk_sp<SkTypeface> SkiaFontManager::onMatchFamilyStyleCharacter(const char* name, const SkFontStyle& style, const char*[], int, SkUnichar c) const
{
    if (auto face = onMatchFamilyStyle(name, style); face && face->unicharToGlyph(c))
        return face;
    for (auto& face : m_active->fallback) {
        if (face->unicharToGlyph(c))
            return face;
    }
    return nullptr;
}

// Opening supplied web font bytes does not depend on the set.
sk_sp<SkTypeface> SkiaFontManager::onMakeFromData(sk_sp<SkData> data, int index) const
{
    return onMakeFromStreamIndex(std::make_unique<SkMemoryStream>(WTF::move(data)), index);
}

sk_sp<SkTypeface> SkiaFontManager::onMakeFromStreamIndex(std::unique_ptr<SkStreamAsset> stream, int index) const
{
    return onMakeFromStreamArgs(WTF::move(stream), SkFontArguments().setCollectionIndex(index));
}

sk_sp<SkTypeface> SkiaFontManager::onMakeFromStreamArgs(std::unique_ptr<SkStreamAsset> stream, const SkFontArguments& args) const
{
    return SkFontScanner_Make_FreeType()->MakeFromStream(WTF::move(stream), args);
}

// Paths are host locators. Only the platform service can turn one into bytes.
sk_sp<SkTypeface> SkiaFontManager::onMakeFromFile(const char*, int) const
{
    return nullptr;
}

} // namespace WebCore

#endif // USE(SKIA) && defined(MARGEN_FONT_SET)
