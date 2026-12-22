// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once

// The fonts of the Skia font backend: a font set is the ordered list of font sources a program gives (margen-fonts'
// FontList: the bundled fonts by default, the host's fonts only when the program asks for them), opened as Skia
// typefaces. SkiaFontManager is the SkFontMgr over the active set, so that matching families, generic families and
// fallback are lookups in the list, and no machine catalogue (fontconfig) takes part.

#if USE(SKIA) && defined(MARGEN_FONT_SET)

#include "FontBackend.h"
#include <wtf/Vector.h>
#include <wtf/text/AtomString.h>
#include <wtf/text/StringView.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_BEGIN
#include <skia/core/SkFontMgr.h>
#include <skia/core/SkFontStyle.h>
#include <skia/core/SkTypeface.h>
WTF_IGNORE_WARNINGS_IN_THIRD_PARTY_CODE_END

// margen-fonts' list of font sources (margen/fonts.h).
struct margen_fonts_list;

namespace WebCore {

// The faces of one family, in source order, for CSS face matching.
class SkiaFamilyStyles final : public SkFontStyleSet {
public:
    explicit SkiaFamilyStyles(const AtomString& family)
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

// One immutable snapshot of a font list. Keeps the original order for fallback even when non-adjacent entries are
// grouped together for CSS face matching.
class SkiaFontSet final : public FontBackendFontSet {
public:
    // A snapshot of the list; a null list is the bundled fonts. Data that is not a font is ignored.
    static Ref<SkiaFontSet> create(const margen_fonts_list*);

    sk_sp<SkiaFamilyStyles> find(const AtomString& name) const;
    // The family a name asks for: an installed family, or the generic family the set answers it with.
    sk_sp<SkiaFamilyStyles> match(const char* name) const;
    // The face to draw a character cluster with: one that has the whole cluster, else the first that has the base
    // character and the most marks. Variation selectors have no ink. Null when no face has the base character.
    sk_sp<SkTypeface> forCluster(StringView cluster) const;

    Vector<sk_sp<SkiaFamilyStyles>> families;
    Vector<sk_sp<SkTypeface>> fallback;

private:
    explicit SkiaFontSet(const margen_fonts_list*);
    sk_sp<SkiaFamilyStyles> generic(ASCIILiteral name) const;
};

// The font manager of a font cache: it belongs to one thread's cache and answers from the active set. Fonts opened from
// bytes (web fonts) do not depend on the set.
class SkiaFontManager final : public SkFontMgr {
public:
    SkiaFontManager();

    SkiaFontSet& activeSet() const LIFETIME_BOUND { return m_active.get(); }
    Ref<SkiaFontSet> active() const { return m_active; }
    void select(Ref<SkiaFontSet>&& set) { m_active = WTF::move(set); }

private:
    int onCountFamilies() const override;
    void onGetFamilyName(int index, SkString* name) const override;
    sk_sp<SkFontStyleSet> onCreateStyleSet(int index) const override;
    sk_sp<SkFontStyleSet> onMatchFamily(const char* name) const override;
    sk_sp<SkTypeface> onMatchFamilyStyle(const char* name, const SkFontStyle&) const override;
    sk_sp<SkTypeface> onLegacyMakeTypeface(const char* name, SkFontStyle) const override;
    sk_sp<SkTypeface> onMatchFamilyStyleCharacter(const char* name, const SkFontStyle&, const char*[], int, SkUnichar) const override;
    sk_sp<SkTypeface> onMakeFromData(sk_sp<SkData>, int index) const override;
    sk_sp<SkTypeface> onMakeFromStreamIndex(std::unique_ptr<SkStreamAsset>, int index) const override;
    sk_sp<SkTypeface> onMakeFromStreamArgs(std::unique_ptr<SkStreamAsset>, const SkFontArguments&) const override;
    sk_sp<SkTypeface> onMakeFromFile(const char* path, int index) const override;

    Ref<SkiaFontSet> m_active;
};

} // namespace WebCore

#endif // USE(SKIA) && defined(MARGEN_FONT_SET)
