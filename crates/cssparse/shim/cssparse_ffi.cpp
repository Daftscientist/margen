// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's CSS tokenizer, parser and serializer. Tokens, rules and text are copied out into plain data,
// so nothing WebKit-typed crosses the boundary and the Rust side never sees engine object lifetimes.
#include "config.h"
#include "CSSParser.h"
#include "CSSParserContext.h"
#include "CSSParserToken.h"
#include "CSSParserTokenRange.h"
#include "CSSPropertyNames.h"
#include "CSSSelectorList.h"
#include "CSSSelectorParser.h"
#include "CSSSerializationContext.h"
#include "CSSTokenizer.h"
#include "CommonAtomStrings.h"
#include "HTMLNames.h"
#include "MathMLNames.h"
#include "QualifiedName.h"
#include "SVGNames.h"
#include "TagName.h"
#include "WebKitFontFamilyNames.h"
#include "XLinkNames.h"
#include "XMLNSNames.h"
#include "XMLNames.h"
#include <wtf/MainThread.h>
#include "FontFormatSupport.h"
#include "MutableStyleProperties.h"
#include "StyleProperties.h"
#include "StyleRule.h"
#include "StyleRuleImport.h"
#include "StyleSheetContents.h"
#include <cstdint>
#include <mutex>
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


// MARK: - Parsing and serialization (G2 Z: the css model standing alone)

namespace {

// The name and atom tables the engine builds in ProcessWarming::initializeNames(). Atoms belong to the thread that creates them, so the Rust side
// runs every parser call on one engine thread (src/lib.rs) and this runs once on it.
void initializeEngine()
{
    static std::once_flag once;
    std::call_once(once, [] {
        // The engine thread plays the role of the main thread: the common atom strings assert it.
        WTF::initializeMainThread();
        using namespace WebCore;
        initializeCommonAtomStrings();
        HTMLNames::init();
        QualifiedName::init();
        SVGNames::init();
        XLinkNames::init();
        MathMLNames::init();
        XMLNSNames::init();
        XMLNames::init();
        WebKitFontFamilyNames::init();
        initializeTagNameStrings();
    });
}

char* copyOut(const String& string, size_t* length)
{
    auto utf8 = string.utf8();
    auto* out = static_cast<char*>(malloc(utf8.length() + 1));
    memcpy(out, utf8.data(), utf8.length());
    out[utf8.length()] = 0;
    if (length)
        *length = utf8.length();
    return out;
}

String fromUTF8(const char* utf8, size_t len)
{
    return String::fromUTF8(std::span<const char8_t> { reinterpret_cast<const char8_t*>(utf8), len });
}

} // namespace

struct MargenCssRule {
    uint32_t type; // WebCore::StyleRuleType
    std::string selector;
    std::string declarations;
    std::string href;       // @import: the specifier as written (never fetched: a standalone sheet has no loader)
    std::string prefix;     // @namespace: the prefix, empty for the default namespace
    std::string uri;        // @namespace: the namespace URI
    std::vector<std::vector<std::string>> layers; // @layer statement: each name's segments; @layer block, and @import layer(): the one name
    bool hasImportLayer = false; // @import with a layer() or layer clause (the anonymous layer has zero segments)
};

struct MargenCssRules {
    std::vector<MargenCssRule> rules;
};

void margen_css_string_free(char* string)
{
    free(string);
}

// Parse `value` as the value of `property` and return its serialization, or null when it does not parse.
char* margen_css_parse_value(const char* property, size_t property_len, const char* value, size_t value_len, size_t* out_len)
{
    initializeEngine();
    using namespace WebCore;
    auto id = findCSSProperty(property, static_cast<unsigned>(property_len));
    if (id == CSSPropertyInvalid)
        return nullptr;
    auto properties = MutableStyleProperties::create();
    CSSParserContext context { HTMLStandardMode };
    if (CSSParser::parseValue(properties.get(), id, fromUTF8(value, value_len), IsImportant::No, context) == CSSParser::ParseResult::Error)
        return nullptr;
    return copyOut(properties->getPropertyValue(id), out_len);
}

// Parse a declaration list and return it serialized (`color: red; margin: 0px;`), or null when nothing parsed.
char* margen_css_parse_declarations(const char* css, size_t len, size_t* out_len)
{
    initializeEngine();
    using namespace WebCore;
    auto properties = MutableStyleProperties::create();
    CSSParserContext context { HTMLStandardMode };
    if (!CSSParser::parseDeclarationList(properties.get(), fromUTF8(css, len), context))
        return nullptr;
    return copyOut(properties->asText(CSS::defaultSerializationContext()), out_len);
}

// Parse a selector list and return its serialization (`a > b, c`), or null when it is invalid.
char* margen_css_parse_selector_list(const char* css, size_t len, size_t* out_len)
{
    initializeEngine();
    using namespace WebCore;
    CSSParserContext context { HTMLStandardMode };
    auto list = CSSSelectorParser::parseSelectorList(fromUTF8(css, len), context);
    if (!list)
        return nullptr;
    return copyOut(list->selectorsText(), out_len);
}

// Parse a style sheet and describe its top-level rules.
//
// WebKit's StyleSheetContents keeps four groups: leading @layer statements, @import rules, @namespace rules, then every other rule. Their
// concatenation (ruleCount()/ruleAt()) is the sheet's rule list in source order, which the parser's placement rules guarantee: a valid @import comes only
// after @charset and leading @layer statements, a valid @namespace only after those and imports, and a misplaced @import or @namespace is dropped by the
// parser exactly as in the engine (CSS Cascade 4 / CSS Namespaces). The sheet is created without a loader client, so StyleRuleImport::requestStyleSheet
// returns before fetching: imports are reported, never loaded. @charset is not a rule in WebKit's model (it only selects the encoding) and is not reported.
MargenCssRules* margen_css_parse_stylesheet(const char* css, size_t len)
{
    initializeEngine();
    using namespace WebCore;
    auto* out = new MargenCssRules;
    auto sheet = StyleSheetContents::create(CSSParserContext { HTMLStandardMode });
    sheet->parseString(fromUTF8(css, len));
    auto toStd = [](const String& string) { return string.utf8().toStdString(); };
    auto nameSegments = [&](const CascadeLayerName& name) {
        std::vector<std::string> segments;
        for (auto& segment : name)
            segments.push_back(toStd(segment));
        return segments;
    };
    for (unsigned i = 0; i < sheet->ruleCount(); ++i) {
        Ref rule = *sheet->ruleAt(i);
        MargenCssRule entry;
        entry.type = static_cast<uint32_t>(rule->type());
        if (RefPtr styleRule = dynamicDowncast<StyleRule>(rule.ptr())) {
            entry.selector = toStd(styleRule->selectorList().selectorsText());
            entry.declarations = toStd(styleRule->properties().asText(CSS::defaultSerializationContext()));
        } else if (RefPtr importRule = dynamicDowncast<StyleRuleImport>(rule.ptr())) {
            entry.href = toStd(importRule->href());
            if (auto& layer = importRule->cascadeLayerName()) {
                entry.hasImportLayer = true;
                entry.layers.push_back(nameSegments(*layer));
            }
        } else if (RefPtr namespaceRule = dynamicDowncast<StyleRuleNamespace>(rule.ptr())) {
            entry.prefix = toStd(namespaceRule->prefix());
            entry.uri = toStd(namespaceRule->uri());
        } else if (RefPtr layerRule = dynamicDowncast<StyleRuleLayer>(rule.ptr())) {
            if (layerRule->isStatement()) {
                for (auto& name : layerRule->nameList())
                    entry.layers.push_back(nameSegments(name));
            } else
                entry.layers.push_back(nameSegments(layerRule->name()));
        }
        out->rules.push_back(std::move(entry));
    }
    return out;
}

size_t margen_css_rules_len(const MargenCssRules* rules)
{
    return rules ? rules->rules.size() : 0;
}

uint32_t margen_css_rules_type(const MargenCssRules* rules, size_t index)
{
    return rules && index < rules->rules.size() ? rules->rules[index].type : 0;
}

const char* margen_css_rules_selector(const MargenCssRules* rules, size_t index, size_t* len)
{
    if (!rules || index >= rules->rules.size()) {
        *len = 0;
        return nullptr;
    }
    *len = rules->rules[index].selector.size();
    return rules->rules[index].selector.data();
}

const char* margen_css_rules_declarations(const MargenCssRules* rules, size_t index, size_t* len)
{
    if (!rules || index >= rules->rules.size()) {
        *len = 0;
        return nullptr;
    }
    *len = rules->rules[index].declarations.size();
    return rules->rules[index].declarations.data();
}

const char* margen_css_rules_field(const MargenCssRules* rules, size_t index, uint32_t field, size_t* len)
{
    if (!rules || index >= rules->rules.size()) {
        *len = 0;
        return nullptr;
    }
    auto& rule = rules->rules[index];
    const std::string* text = nullptr;
    switch (field) {
    case 0: text = &rule.href; break;
    case 1: text = &rule.prefix; break;
    case 2: text = &rule.uri; break;
    default:
        *len = 0;
        return nullptr;
    }
    *len = text->size();
    return text->data();
}

// Layer names of rule `index`: the count, each name's segment count, and one segment. `margen_css_rules_has_import_layer` tells an @import without a layer
// from one with the anonymous `layer` (both have no segments).
size_t margen_css_rules_layer_count(const MargenCssRules* rules, size_t index)
{
    return rules && index < rules->rules.size() ? rules->rules[index].layers.size() : 0;
}

uint32_t margen_css_rules_has_import_layer(const MargenCssRules* rules, size_t index)
{
    return rules && index < rules->rules.size() && rules->rules[index].hasImportLayer ? 1 : 0;
}

size_t margen_css_rules_layer_segment_count(const MargenCssRules* rules, size_t index, size_t layer)
{
    if (!rules || index >= rules->rules.size() || layer >= rules->rules[index].layers.size())
        return 0;
    return rules->rules[index].layers[layer].size();
}

const char* margen_css_rules_layer_segment(const MargenCssRules* rules, size_t index, size_t layer, size_t segment, size_t* len)
{
    if (!rules || index >= rules->rules.size() || layer >= rules->rules[index].layers.size() || segment >= rules->rules[index].layers[layer].size()) {
        *len = 0;
        return nullptr;
    }
    auto& text = rules->rules[index].layers[layer][segment];
    *len = text.size();
    return text.data();
}

void margen_css_rules_free(MargenCssRules* rules)
{
    delete rules;
}

} // extern "C"

// MARK: - Platform queries the parser makes (outside the extern "C" block: C++ linkage, as declared in FontFormatSupport.h)

// CSS @supports font-format() / font-tech(): the engine asks its font backend (FontCustomPlatformData). A standalone parser has no font backend and
// answers with the formats WebKit's Skia port loads (platform/graphics/skia/FontCustomPlatformDataSkia.cpp).
namespace WebCore {

bool supportsFontFormat(const String& format)
{
    return equalLettersIgnoringASCIICase(format, "truetype"_s)
        || equalLettersIgnoringASCIICase(format, "opentype"_s)
        || equalLettersIgnoringASCIICase(format, "woff2"_s)
        || equalLettersIgnoringASCIICase(format, "woff2-variations"_s)
        || equalLettersIgnoringASCIICase(format, "woff-variations"_s)
        || equalLettersIgnoringASCIICase(format, "truetype-variations"_s)
        || equalLettersIgnoringASCIICase(format, "opentype-variations"_s)
        || equalLettersIgnoringASCIICase(format, "woff"_s)
        || equalLettersIgnoringASCIICase(format, "svg"_s);
}

bool supportsFontTechnology(const FontTechnology&)
{
    return true;
}

} // namespace WebCore
