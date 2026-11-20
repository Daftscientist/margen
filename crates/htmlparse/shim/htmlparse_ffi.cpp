// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's HTML tokenizer. Tokens are copied into plain data. The tokenizer normally gets its
// state switches (script, style, RCDATA elements, plaintext) from the tree builder; this shim applies the
// same switches on start tags so raw-text elements tokenize correctly without one.
#include "config.h"
#include "HTMLParserOptions.h"
#include "HTMLToken.h"
#include "HTMLTokenizer.h"
#include "SegmentedString.h"
#include <cstdint>
#include <string>
#include <vector>
#include <wtf/text/CString.h>
#include <wtf/text/WTFString.h>

// Seam: upstream defines the default HTMLParserOptions constructor in HTMLParserOptions.cpp next to the
// Document-based one, which pulls in Document and Settings. This crate only needs the defaults (scripting
// flag off, no pre-HTML5 quirks, depth limit as Settings::defaultMaximumHTMLParserDOMTreeDepth).
namespace WebCore {
HTMLParserOptions::HTMLParserOptions()
    : scriptingFlag(false)
    , usePreHTML5ParserQuirks(false)
    , enhancedSelect(false)
    , enhancedSelectQuirk(false)
    , maximumDOMTreeDepth(512)
{
}
}

extern "C" {

struct MargenHtmlAttr {
    const char* name;
    size_t name_len;
    const char* value;
    size_t value_len;
};

// Layout must match `RawToken` in src/lib.rs.
struct MargenHtmlToken {
    uint32_t kind; // 1 DOCTYPE, 2 StartTag, 3 EndTag, 4 Comment, 5 Character, 6 EndOfFile
    uint32_t self_closing;
    uint32_t force_quirks;
    uint32_t has_public_id;
    uint32_t has_system_id;
    uint32_t reserved;
    const char* name;       // tag or doctype name
    size_t name_len;
    const char* data;       // characters, comment text, public id (DOCTYPE)
    size_t data_len;
    const char* system_id;  // DOCTYPE only
    size_t system_id_len;
    const MargenHtmlAttr* attrs;
    size_t attr_count;
};

struct MargenHtmlTokens {
    struct Entry {
        MargenHtmlToken raw { };
        std::string name, data, system_id;
        std::vector<std::string> attr_strings; // name, value, name, value, ...
        std::vector<MargenHtmlAttr> attrs;
    };
    std::vector<Entry> entries;
};

static std::string utf8(std::span<const char16_t> units)
{
    return String(units).utf8().toStdString();
}

MargenHtmlTokens* margen_html_tokenize(const char* bytes, size_t len)
{
    using namespace WebCore;
    auto* list = new MargenHtmlTokens;
    SegmentedString input { String::fromUTF8(std::span<const char8_t> { reinterpret_cast<const char8_t*>(bytes), len }) };
    input.close();
    HTMLTokenizer tokenizer;
    for (;;) {
        auto token = tokenizer.nextToken(input);
        if (!token)
            break;
        MargenHtmlTokens::Entry entry;
        entry.raw.kind = static_cast<uint32_t>(token->type());
        bool done = false;
        switch (token->type()) {
        case HTMLToken::Type::DOCTYPE: {
            entry.name = utf8(token->name().span());
            auto data = token->releaseDoctypeData();
            if (data) {
                entry.raw.force_quirks = data->forceQuirks;
                entry.raw.has_public_id = data->hasPublicIdentifier;
                entry.raw.has_system_id = data->hasSystemIdentifier;
                entry.data = utf8(data->publicIdentifier.span());
                entry.system_id = utf8(data->systemIdentifier.span());
            }
            break;
        }
        case HTMLToken::Type::StartTag:
        case HTMLToken::Type::EndTag: {
            entry.name = utf8(token->name().span());
            entry.raw.self_closing = token->selfClosing();
            for (auto& attribute : token->attributes()) {
                entry.attr_strings.push_back(utf8(attribute.name.span()));
                entry.attr_strings.push_back(utf8(attribute.value.span()));
            }
            if (token->type() == HTMLToken::Type::StartTag) {
                const std::string& n = entry.name;
                if (n == "script")
                    tokenizer.setScriptDataState();
                else if (n == "style" || n == "xmp" || n == "iframe" || n == "noembed" || n == "noframes")
                    tokenizer.setRAWTEXTState();
                else if (n == "title" || n == "textarea")
                    tokenizer.setRCDATAState();
                else if (n == "plaintext")
                    tokenizer.setPLAINTEXTState();
            }
            break;
        }
        case HTMLToken::Type::Comment:
            entry.data = utf8(token->comment().span());
            break;
        case HTMLToken::Type::Character:
            entry.data = utf8(token->characters().span());
            break;
        case HTMLToken::Type::EndOfFile:
            done = true;
            break;
        case HTMLToken::Type::Uninitialized:
            break;
        }
        list->entries.push_back(std::move(entry));
        if (done)
            break;
    }
    for (auto& entry : list->entries) {
        for (size_t i = 0; i + 1 < entry.attr_strings.size(); i += 2)
            entry.attrs.push_back({ entry.attr_strings[i].data(), entry.attr_strings[i].size(), entry.attr_strings[i + 1].data(), entry.attr_strings[i + 1].size() });
        entry.raw.name = entry.name.data();
        entry.raw.name_len = entry.name.size();
        entry.raw.data = entry.data.data();
        entry.raw.data_len = entry.data.size();
        entry.raw.system_id = entry.system_id.data();
        entry.raw.system_id_len = entry.system_id.size();
        entry.raw.attrs = entry.attrs.data();
        entry.raw.attr_count = entry.attrs.size();
    }
    return list;
}

size_t margen_html_tokens_len(const MargenHtmlTokens* list) { return list ? list->entries.size() : 0; }

const MargenHtmlToken* margen_html_tokens_at(const MargenHtmlTokens* list, size_t index)
{
    return list && index < list->entries.size() ? &list->entries[index].raw : nullptr;
}

void margen_html_tokens_free(MargenHtmlTokens* list) { delete list; }

} // extern "C"
