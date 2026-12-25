// SPDX-License-Identifier: MIT OR Apache-2.0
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
#include <margen/htmlparse.h>

// Every C function defined here is declared in margen/htmlparse.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

extern "C" {

struct margen_html_tokens {
    struct Entry {
        margen_html_token raw { };
        std::string name, data, system_id;
        std::vector<std::string> attr_strings; // name, value, name, value, ...
        std::vector<margen_html_attr> attrs;
    };
    std::vector<Entry> entries;
};

static std::string utf8(std::span<const char16_t> units)
{
    return String(units).utf8().toStdString();
}

// The token kinds of margen_html_token::kind, which src/lib.rs reads. They are written out here, not taken
// from HTMLToken::Type, so that a change to the order of that enum cannot change the Rust API.
static uint32_t kindOf(WebCore::HTMLToken::Type type)
{
    using Type = WebCore::HTMLToken::Type;
    switch (type) {
    case Type::Uninitialized:
        return 0;
    case Type::DOCTYPE:
        return 1;
    case Type::StartTag:
        return 2;
    case Type::EndTag:
        return 3;
    case Type::Comment:
        return 4;
    case Type::Character:
        return 5;
    case Type::EndOfFile:
        return 6;
    case Type::ProcessingInstruction:
        return 7;
    }
    return 0;
}

margen_html_tokens* margen_html_tokenize(const char* bytes, size_t len)
{
    using namespace WebCore;
    auto* list = new margen_html_tokens;
    SegmentedString input { String::fromUTF8(std::span<const char8_t> { reinterpret_cast<const char8_t*>(bytes), len }) };
    // As the document parser does (HTMLInputStream::markEndOfFile): the tokenizer sees the end of the input
    // as one more character, the end-of-file marker, so markup that the input cuts off (an unfinished
    // comment, tag or processing instruction) is finished or dropped by its own rule.
    static constexpr Latin1Character endOfFileMarker = 0;
    input.append(String(std::span<const Latin1Character> { &endOfFileMarker, 1 }));
    input.close();
    HTMLTokenizer tokenizer;
    for (;;) {
        auto token = tokenizer.nextToken(input);
        if (!token)
            break;
        margen_html_tokens::Entry entry;
        entry.raw.kind = kindOf(token->type());
        entry.raw.end = input.numberOfCharactersConsumed();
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
        case HTMLToken::Type::ProcessingInstruction:
            entry.name = utf8(token->processingInstructionTarget().span());
            entry.data = utf8(token->processingInstructionData().span());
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

size_t margen_html_tokens_len(const margen_html_tokens* list) { return list ? list->entries.size() : 0; }

const margen_html_token* margen_html_tokens_at(const margen_html_tokens* list, size_t index)
{
    return list && index < list->entries.size() ? &list->entries[index].raw : nullptr;
}

void margen_html_tokens_free(margen_html_tokens* list) { delete list; }

} // extern "C"
