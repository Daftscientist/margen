// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's CSS tokenizer. Tokens are copied out into plain data, so nothing WebKit-typed
// crosses the boundary and the Rust side never sees engine object lifetimes.
#include "config.h"
#include "CSSParserToken.h"
#include "CSSParserTokenRange.h"
#include "CSSTokenizer.h"
#include <cstdint>
#include <string>
#include <vector>
#include <wtf/text/CString.h>
#include <wtf/text/WTFString.h>

extern "C" {

// Layout must match `RawToken` in src/lib.rs.
struct MargenCssToken {
    uint32_t kind;        // WebCore::CSSParserTokenType
    uint32_t delimiter;   // code unit for DelimiterToken, else 0
    uint32_t number_kind; // 0 integer, 1 number (NumberToken, PercentageToken, DimensionToken)
    uint32_t sign;        // 0 none, 1 plus, 2 minus
    uint32_t hash_kind;   // 0 id, 1 unrestricted (HashToken)
    uint32_t reserved;
    double number;
    const char* text;     // UTF-8 value (identifier, string, url, function name, ...)
    size_t text_len;
    const char* unit;     // UTF-8 unit for DimensionToken
    size_t unit_len;
};

struct MargenCssTokens {
    struct Entry {
        MargenCssToken raw;
        std::string text;
        std::string unit;
    };
    std::vector<Entry> entries;
};

MargenCssTokens* margen_css_tokenize(const char* utf8, size_t len)
{
    using namespace WebCore;
    auto* list = new MargenCssTokens;
    String input = String::fromUTF8(std::span<const char8_t> { reinterpret_cast<const char8_t*>(utf8), len });
    CSSTokenizer tokenizer { input };
    auto range = tokenizer.tokenRange();
    for (auto& token : range.span()) {
        MargenCssTokens::Entry entry { };
        auto type = token.type();
        entry.raw.kind = static_cast<uint32_t>(type);
        switch (type) {
        case DelimiterToken:
            entry.raw.delimiter = token.delimiter();
            break;
        case NumberToken:
        case PercentageToken:
        case DimensionToken:
            entry.raw.number = token.numericValue();
            // Integer/number kind and sign are only defined for plain NumberTokens (WebKit asserts otherwise).
            if (type == NumberToken) {
                entry.raw.number_kind = token.numericValueType() == NumberValueType ? 1 : 0;
                entry.raw.sign = static_cast<uint32_t>(token.numericSign());
            }
            if (type == DimensionToken)
                entry.unit = token.unitString().toString().utf8().toStdString();
            break;
        case HashToken:
            entry.raw.hash_kind = token.getHashTokenType() == HashTokenId ? 0 : 1;
            [[fallthrough]];
        case IdentToken:
        case FunctionToken:
        case AtKeywordToken:
        case UrlToken:
        case StringToken:
            entry.text = token.value().toString().utf8().toStdString();
            break;
        default:
            break;
        }
        list->entries.push_back(std::move(entry));
    }
    // WebKit's token range ends implicitly; the Rust API documents an explicit final EOF token.
    MargenCssTokens::Entry eof { };
    eof.raw.kind = static_cast<uint32_t>(EOFToken);
    list->entries.push_back(std::move(eof));
    // Pointers are fixed up after the vector stops growing.
    for (auto& entry : list->entries) {
        entry.raw.text = entry.text.data();
        entry.raw.text_len = entry.text.size();
        entry.raw.unit = entry.unit.data();
        entry.raw.unit_len = entry.unit.size();
    }
    return list;
}

size_t margen_css_tokens_len(const MargenCssTokens* list)
{
    return list ? list->entries.size() : 0;
}

const MargenCssToken* margen_css_tokens_at(const MargenCssTokens* list, size_t index)
{
    return list && index < list->entries.size() ? &list->entries[index].raw : nullptr;
}

void margen_css_tokens_free(MargenCssTokens* list)
{
    delete list;
}

} // extern "C"
