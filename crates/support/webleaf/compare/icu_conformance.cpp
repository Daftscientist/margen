// SPDX-License-Identifier: MIT OR Apache-2.0
// Runs the Unicode conformance files against the system ICU, with the calls WebKit makes: ubrk for line, character,
// word and sentence boundaries, unorm2 for normalisation and ubidi for the bidirectional algorithm. It is the ICU
// side of the comparison in docs/cut/leaf-components.md; webleaf's tests/unicode_conformance.rs is the ICU4X side.
//
//   g++ -O1 -std=c++17 icu_conformance.cpp -o icu_conformance $(pkg-config --cflags --libs icu-uc icu-i18n)
//   ./icu_conformance <directory with LineBreakTest.txt, GraphemeBreakTest.txt, WordBreakTest.txt,
//                      SentenceBreakTest.txt, NormalizationTest.txt, BidiCharacterTest.txt>
#include <unicode/ubidi.h>
#include <unicode/ubrk.h>
#include <unicode/unorm2.h>
#include <unicode/ustring.h>
#include <unicode/uversion.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using Utf16 = std::u16string;

static Utf16 fromHex(const std::string& list)
{
    Utf16 out;
    std::istringstream in(list);
    std::string token;
    while (in >> token) {
        char32_t c = std::stoul(token, nullptr, 16);
        if (c >= 0x10000) {
            c -= 0x10000;
            out.push_back(char16_t(0xD800 + (c >> 10)));
            out.push_back(char16_t(0xDC00 + (c & 0x3FF)));
        } else
            out.push_back(char16_t(c));
    }
    return out;
}

static std::string stripComment(const std::string& line)
{
    auto hash = line.find('#');
    std::string data = hash == std::string::npos ? line : line.substr(0, hash);
    size_t b = data.find_first_not_of(" \t\r\n");
    if (b == std::string::npos)
        return "";
    size_t e = data.find_last_not_of(" \t\r\n");
    return data.substr(b, e - b + 1);
}

// "÷ 0041 × 0042 ÷": text plus the UTF-16 offsets of the ÷ marks (offset 0 is dropped).
static bool parseBreakLine(const std::string& line, Utf16& text, std::vector<int>& breaks)
{
    std::string data = stripComment(line);
    if (data.empty())
        return false;
    text.clear();
    breaks.clear();
    std::istringstream in(data);
    std::string token;
    while (in >> token) {
        if (token == "\xC3\xB7") { // ÷
            if (!text.empty())
                breaks.push_back(int(text.size()));
        } else if (token == "\xC3\x97") { // ×
        } else
            text += fromHex(token);
    }
    return true;
}

static std::vector<int> iteratorBreaks(UBreakIteratorType type, const char* locale, const Utf16& text)
{
    UErrorCode status = U_ZERO_ERROR;
    UBreakIterator* it = ubrk_open(type, locale, reinterpret_cast<const UChar*>(text.data()), int32_t(text.size()), &status);
    std::vector<int> out;
    if (U_FAILURE(status))
        return out;
    for (int32_t b = ubrk_first(it); b != UBRK_DONE; b = ubrk_next(it))
        if (b != 0)
            out.push_back(b);
    ubrk_close(it);
    return out;
}

static void breakTest(const std::string& dir, const char* file, UBreakIteratorType type, const char* locale, const char* label)
{
    std::ifstream in(dir + "/" + file);
    std::string line;
    int pass = 0, total = 0;
    while (std::getline(in, line)) {
        Utf16 text;
        std::vector<int> expected;
        if (!parseBreakLine(line, text, expected))
            continue;
        ++total;
        if (iteratorBreaks(type, locale, text) == expected)
            ++pass;
    }
    printf("%-28s %-12s %d/%d\n", label, file, pass, total);
}

static void normalizationTest(const std::string& dir)
{
    UErrorCode status = U_ZERO_ERROR;
    const UNormalizer2* nfc = unorm2_getNFCInstance(&status);
    const UNormalizer2* nfd = unorm2_getNFDInstance(&status);
    const UNormalizer2* nfkc = unorm2_getNFKCInstance(&status);
    const UNormalizer2* nfkd = unorm2_getNFKDInstance(&status);
    auto run = [&](const UNormalizer2* n, const Utf16& s) {
        std::vector<UChar> buffer(s.size() * 20 + 16);
        UErrorCode st = U_ZERO_ERROR;
        int32_t len = unorm2_normalize(n, reinterpret_cast<const UChar*>(s.data()), int32_t(s.size()), buffer.data(), int32_t(buffer.size()), &st);
        return Utf16(reinterpret_cast<char16_t*>(buffer.data()), len);
    };
    std::ifstream in(dir + "/NormalizationTest.txt");
    std::string line;
    int pass = 0, total = 0;
    while (std::getline(in, line)) {
        std::string data = stripComment(line);
        if (data.empty() || data[0] == '@')
            continue;
        std::vector<Utf16> c;
        std::istringstream fields(data);
        std::string field;
        while (c.size() < 5 && std::getline(fields, field, ';'))
            c.push_back(fromHex(field));
        bool ok = run(nfc, c[0]) == c[1] && run(nfc, c[1]) == c[1] && run(nfc, c[2]) == c[1] && run(nfc, c[3]) == c[3] && run(nfc, c[4]) == c[3]
            && run(nfd, c[0]) == c[2] && run(nfd, c[1]) == c[2] && run(nfd, c[2]) == c[2] && run(nfd, c[3]) == c[4] && run(nfd, c[4]) == c[4];
        for (auto& x : c)
            ok = ok && run(nfkc, x) == c[3] && run(nfkd, x) == c[4];
        ++total;
        pass += ok;
    }
    printf("%-28s %-12s %d/%d\n", "unorm2", "Normalization", pass, total);
}

static void bidiTest(const std::string& dir)
{
    std::ifstream in(dir + "/BidiCharacterTest.txt");
    std::string line;
    int pass = 0, total = 0;
    UErrorCode status = U_ZERO_ERROR;
    UBiDi* bidi = ubidi_open();
    while (std::getline(in, line)) {
        std::string data = stripComment(line);
        if (data.empty() || data[0] == '@')
            continue;
        std::vector<std::string> f;
        std::istringstream fields(data);
        std::string field;
        while (std::getline(fields, field, ';'))
            f.push_back(field);
        Utf16 text = fromHex(f[0]);
        UBiDiLevel base = f[1] == "0" ? 0 : f[1] == "1" ? 1 : UBIDI_DEFAULT_LTR;
        int wantLevel = std::stoi(f[2]);
        std::vector<int> wantLevels; // -1 for x
        std::istringstream ls(f[3]);
        std::string t;
        while (ls >> t)
            wantLevels.push_back(t == "x" ? -1 : std::stoi(t));
        status = U_ZERO_ERROR;
        ubidi_setPara(bidi, reinterpret_cast<const UChar*>(text.data()), int32_t(text.size()), base, nullptr, &status);
        ++total;
        if (U_FAILURE(status))
            continue;
        const UBiDiLevel* levels = ubidi_getLevels(bidi, &status);
        bool ok = ubidi_getParaLevel(bidi) == wantLevel;
        // One level per code point: take the level of its first UTF-16 unit.
        size_t cp = 0;
        for (size_t i = 0; i < text.size() && ok; ++cp) {
            if (cp >= wantLevels.size()) { ok = false; break; }
            if (wantLevels[cp] >= 0 && levels[i] != wantLevels[cp])
                ok = false;
            i += (text[i] >= 0xD800 && text[i] < 0xDC00 && i + 1 < text.size()) ? 2 : 1;
        }
        ok = ok && cp == wantLevels.size();
        pass += ok;
    }
    ubidi_close(bidi);
    printf("%-28s %-12s %d/%d\n", "ubidi", "BidiCharacter", pass, total);
}

int main(int argc, char** argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s <data directory>\n", argv[0]);
        return 2;
    }
    std::string dir = argv[1];
    printf("ICU %s, Unicode %s\n", U_ICU_VERSION, U_UNICODE_VERSION);
    breakTest(dir, "LineBreakTest.txt", UBRK_LINE, "en", "ubrk line (default)");
    breakTest(dir, "LineBreakTest.txt", UBRK_LINE, "en@lb=strict", "ubrk line (lb=strict)");
    breakTest(dir, "GraphemeBreakTest.txt", UBRK_CHARACTER, "en", "ubrk character");
    breakTest(dir, "WordBreakTest.txt", UBRK_WORD, "en", "ubrk word");
    breakTest(dir, "SentenceBreakTest.txt", UBRK_SENTENCE, "en", "ubrk sentence");
    normalizationTest(dir);
    bidiTest(dir);
    return 0;
}
