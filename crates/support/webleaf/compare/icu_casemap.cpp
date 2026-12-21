// SPDX-License-Identifier: MIT OR Apache-2.0
// Prints the case mappings the system ICU gives (the calls WebKit makes for text-transform and String::convertTo*Case):
// one line per assigned code point and per locale, then a few strings that need context. examples/casemap_dump.rs
// prints the same lines from ICU4X; diff the two outputs (see compare/run.sh).
//
//   g++ -O1 -std=c++17 icu_casemap.cpp -o icu_casemap $(pkg-config --cflags --libs icu-uc)
#include <unicode/uchar.h>
#include <unicode/ustring.h>
#include <cstdio>
#include <string>
#include <vector>

static std::string hex(const std::vector<UChar>& s, int len)
{
    std::string out;
    for (int i = 0; i < len;) {
        UChar32 c;
        U16_NEXT(s.data(), i, len, c);
        char buffer[16];
        snprintf(buffer, sizeof buffer, "%s%04X", out.empty() ? "" : " ", c);
        out += buffer;
    }
    return out;
}

static std::string mapAll(const std::u16string& text, const char* locale, int kind)
{
    std::vector<UChar> out(text.size() * 4 + 8);
    UErrorCode status = U_ZERO_ERROR;
    const UChar* in = reinterpret_cast<const UChar*>(text.data());
    int32_t len = kind == 0 ? u_strToUpper(out.data(), int32_t(out.size()), in, int32_t(text.size()), locale, &status)
        : kind == 1 ? u_strToLower(out.data(), int32_t(out.size()), in, int32_t(text.size()), locale, &status)
        : u_strFoldCase(out.data(), int32_t(out.size()), in, int32_t(text.size()), locale && locale[0] == 't' ? U_FOLD_CASE_EXCLUDE_SPECIAL_I : U_FOLD_CASE_DEFAULT, &status);
    return hex(out, len);
}

static std::u16string one(UChar32 c)
{
    std::u16string s;
    if (c >= 0x10000) {
        s.push_back(char16_t(0xD800 + ((c - 0x10000) >> 10)));
        s.push_back(char16_t(0xDC00 + ((c - 0x10000) & 0x3FF)));
    } else
        s.push_back(char16_t(c));
    return s;
}

int main()
{
    const char* locales[] = { "", "tr", "lt", "el" };
    for (UChar32 c = 0; c <= 0x10FFFF; ++c) {
        if (c >= 0xD800 && c < 0xE000)
            continue;
        if (u_charType(c) == U_UNASSIGNED || !u_isUAlphabetic(c))
            continue;
        auto s = one(c);
        for (const char* locale : locales) {
            printf("%04X\t%s\tU %s\tL %s\n", c, locale[0] ? locale : "und", mapAll(s, locale, 0).c_str(), mapAll(s, locale, 1).c_str());
        }
        printf("%04X\tfold\t%s\t%s\n", c, mapAll(s, "", 2).c_str(), mapAll(s, "tr", 2).c_str());
    }
    // Strings whose mapping depends on context.
    const std::u16string strings[] = { u"Σ", u"AΣ", u"AΣB", u"AΣ.", u"ΑΣ ", u"İ", u"İ", u"i̇",
        u"Ì", u"i̇̀", u"ά", u"Ά", u"ΐ", u"ﬃ", u"ß", u"ẞ", u"ŉ", u"ǰ",
        u"ᾀ", u"ᾳ", u"ͅ", u"Aͅ", u"Ӏ", u"ı", u"i", u"I", u"և" };
    for (const auto& s : strings) {
        for (const char* locale : locales)
            printf("S %s\t%s\tU %s\tL %s\n", hex(std::vector<UChar>(s.begin(), s.end()), int(s.size())).c_str(), locale[0] ? locale : "und", mapAll(s, locale, 0).c_str(), mapAll(s, locale, 1).c_str());
    }
}
