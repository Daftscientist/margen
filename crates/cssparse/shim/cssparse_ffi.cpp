// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's CSS tokenizer, parser and serializer. Tokens, rules and text are copied out into plain data,
// so nothing WebKit-typed crosses the boundary and the Rust side never sees engine object lifetimes.
#include "config.h"
#include "CSSCounterStyleDescriptors.h"
#include "CSSCustomPropertySyntax.h"
#include "CSSMarkup.h"
#include "CSSParser.h"
#include "CSSParserContext.h"
#include "CSSParserToken.h"
#include "CSSParserTokenRange.h"
#include "CSSPropertyNames.h"
#include "CSSPropertyParser.h"
#include "CSSSelectorList.h"
#include "CSSSelectorParser.h"
#include "CSSSerializationContext.h"
#include "CSSTokenizer.h"
#include "CSSVariableData.h"
#include "ColorSerialization.h"
#include "CommonAtomStrings.h"
#include "ContainerQuery.h"
#include "FontFeatureValues.h"
#include "HTMLNames.h"
#include "MathMLNames.h"
#include "MediaQueryParser.h"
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
#include "StyleRuleCounterStyle.h"
#include "StyleRuleFunction.h"
#include "StyleRuleImport.h"
#include "StyleRuleKeyframe.h"
#include "StyleRuleKeyframes.h"
#include "StyleRulePositionTry.h"
#include "StyleRuleViewTransition.h"
#include "StyleSheetContents.h"
#include <cstdint>
#include <string>
#include <vector>
#include <wtf/text/CString.h>
#include <wtf/text/StringBuilder.h>
#include <wtf/text/WTFString.h>
#include <margen/cssparse.h>

// Every C function defined here is declared in margen/cssparse.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

extern "C" {

struct margen_css_tokens {
    struct Entry {
        margen_css_token raw;
        std::string text;
        std::string unit;
    };
    std::vector<Entry> entries;
};

margen_css_tokens* margen_css_tokenize(const char* utf8, size_t len)
{
    using namespace WebCore;
    auto* list = new margen_css_tokens;
    String input = String::fromUTF8(std::span<const char8_t> { reinterpret_cast<const char8_t*>(utf8), len });
    CSSTokenizer tokenizer { input };
    auto range = tokenizer.tokenRange();
    for (auto& token : range.span()) {
        margen_css_tokens::Entry entry { };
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
    margen_css_tokens::Entry eof { };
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

size_t margen_css_tokens_len(const margen_css_tokens* list)
{
    return list ? list->entries.size() : 0;
}

const margen_css_token* margen_css_tokens_at(const margen_css_tokens* list, size_t index)
{
    return list && index < list->entries.size() ? &list->entries[index].raw : nullptr;
}

void margen_css_tokens_free(margen_css_tokens* list)
{
    delete list;
}


// MARK: - Parsing and serialization (G2 Z: the css model standing alone)
//
// The parser reads the name tables and makes atom strings, which belong to the thread that creates them, so the Rust
// side calls these functions on the process's engine thread (margen_wtf::engine) once webnames has built the tables
// there (its NAME_TABLES initializer, the engine's ProcessWarming::initializeNames()).

namespace {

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
    std::string prelude;    // What stands between the name of an at-rule and its block or end, serialized
    uint32_t depth { 0 };   // How many rules this one is inside of
};

struct margen_css_rules {
    std::vector<MargenCssRule> rules;
};

void margen_css_string_free(char* string)
{
    free(string);
}

// Parse `value` as the value of `property` and return its serialization, or null when it does not parse.
char* margen_css_parse_value(const char* property, size_t property_len, const char* value, size_t value_len, size_t* out_len)
{
    using namespace WebCore;
    // cssPropertyID() rejects names that are too long or not ASCII, and lowercases: the perfect-hash lookup behind
    // findCSSProperty() indexes its tables with the bytes of the name and reads out of bounds for any other name.
    auto id = cssPropertyID(fromUTF8(property, property_len));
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
    using namespace WebCore;
    CSSParserContext context { HTMLStandardMode };
    auto list = CSSSelectorParser::parseSelectorList(fromUTF8(css, len), context);
    if (!list)
        return nullptr;
    return copyOut(list->selectorsText(), out_len);
}

} // extern "C"

namespace {

using namespace WebCore;

std::string toStd(const String& string)
{
    return string.utf8().toStdString();
}

std::vector<std::string> nameSegments(const CascadeLayerName& name)
{
    std::vector<std::string> segments;
    for (auto& segment : name)
        segments.push_back(toStd(segment));
    return segments;
}

String identifierText(const AtomString& name)
{
    StringBuilder builder;
    serializeIdentifier(builder, name);
    return builder.toString();
}

String fontFamiliesText(const Vector<AtomString>& families)
{
    StringBuilder builder;
    for (auto& family : families) {
        if (!builder.isEmpty())
            builder.append(", "_s);
        serializeFontFamily(builder, family);
    }
    return builder.toString();
}

// Writes `name: value;` after a space when it is not the first; nothing when there is no value.
void appendDescriptor(StringBuilder& builder, ASCIILiteral name, const String& value)
{
    if (value.isEmpty())
        return;
    if (!builder.isEmpty())
        builder.append(' ');
    builder.append(name, ": "_s, value, ';');
}

String counterStyleText(const StyleRuleCounterStyle& rule)
{
    StringBuilder builder;
    appendDescriptor(builder, "system"_s, rule.system());
    appendDescriptor(builder, "symbols"_s, rule.symbols());
    appendDescriptor(builder, "additive-symbols"_s, rule.additiveSymbols());
    appendDescriptor(builder, "negative"_s, rule.negative());
    appendDescriptor(builder, "prefix"_s, rule.prefix());
    appendDescriptor(builder, "suffix"_s, rule.suffix());
    appendDescriptor(builder, "pad"_s, rule.pad());
    appendDescriptor(builder, "range"_s, rule.range());
    appendDescriptor(builder, "fallback"_s, rule.fallback());
    return builder.toString();
}

String propertyDescriptorsText(const StyleRuleProperty::Descriptor& descriptor)
{
    StringBuilder builder;
    if (!descriptor.syntax.isNull()) {
        StringBuilder syntax;
        serializeString(syntax, descriptor.syntax);
        appendDescriptor(builder, "syntax"_s, syntax.toString());
    }
    if (descriptor.inherits)
        appendDescriptor(builder, "inherits"_s, *descriptor.inherits ? "true"_s : "false"_s);
    if (RefPtr initialValue = descriptor.initialValue)
        appendDescriptor(builder, "initial-value"_s, initialValue->serialize());
    return builder.toString();
}

String fontPaletteText(const StyleRuleFontPaletteValues& rule)
{
    StringBuilder builder;
    appendDescriptor(builder, "font-family"_s, fontFamiliesText(rule.fontFamilies()));
    if (auto palette = rule.basePalette()) {
        auto text = palette->type == FontPaletteIndex::Type::Light ? "light"_str : palette->type == FontPaletteIndex::Type::Dark ? "dark"_str : String::number(palette->integer);
        appendDescriptor(builder, "base-palette"_s, text);
    }
    StringBuilder colors;
    for (auto& [index, color] : rule.overrideColors()) {
        if (!colors.isEmpty())
            colors.append(", "_s);
        colors.append(index, ' ', serializationForCSS(color));
    }
    appendDescriptor(builder, "override-colors"_s, colors.toString());
    return builder.toString();
}

// The blocks of @font-feature-values (@styleset { double-W: 14; }), which the engine keeps as one value and not as rules.
String fontFeatureBlocksText(const FontFeatureValues& values)
{
    StringBuilder builder;
    auto append = [&](ASCIILiteral block, const auto& tags) {
        if (tags.isEmpty())
            return;
        if (!builder.isEmpty())
            builder.append(' ');
        builder.append('@', block, " { "_s);
        for (auto& tag : tags) {
            serializeIdentifier(builder, tag.key);
            builder.append(':');
            for (auto number : tag.value)
                builder.append(' ', number);
            builder.append("; "_s);
        }
        builder.append('}');
    };
    append("swash"_s, values.swash());
    append("stylistic"_s, values.stylistic());
    append("ornaments"_s, values.ornaments());
    append("annotation"_s, values.annotation());
    append("character-variant"_s, values.characterVariant());
    append("styleset"_s, values.styleset());
    return builder.toString();
}

String viewTransitionText(const StyleRuleViewTransition& rule)
{
    StringBuilder builder;
    if (auto navigation = rule.navigation())
        appendDescriptor(builder, "navigation"_s, *navigation == ViewTransitionNavigation::Auto ? "auto"_s : "none"_s);
    if (rule.explicitlySetTypes()) {
        StringBuilder types;
        for (auto& type : rule.types()) {
            if (!types.isEmpty())
                types.append(' ');
            serializeIdentifier(types, type);
        }
        appendDescriptor(builder, "types"_s, types.isEmpty() ? "none"_str : types.toString());
    }
    return builder.toString();
}

String scopePrelude(const StyleRuleScope& rule)
{
    StringBuilder builder;
    if (!rule.originalScopeStart().isEmpty())
        builder.append('(', rule.originalScopeStart().selectorsText(), ')');
    if (!rule.originalScopeEnd().isEmpty())
        builder.append(builder.isEmpty() ? ""_s : " "_s, "to ("_s, rule.originalScopeEnd().selectorsText(), ')');
    return builder.toString();
}

String functionPrelude(const StyleRuleFunction& rule)
{
    StringBuilder builder;
    serializeIdentifier(builder, rule.name());
    builder.append('(');
    auto separator = ""_s;
    for (auto& parameter : rule.parameters()) {
        builder.append(separator);
        serializeIdentifier(builder, parameter.name);
        if (!parameter.type.isUniversal()) {
            builder.append(' ');
            serializeCustomPropertySyntaxAsCSSType(builder, parameter.type);
        }
        if (RefPtr defaultValue = parameter.defaultValue)
            builder.append(": "_s, defaultValue->serialize());
        separator = ", "_s;
    }
    builder.append(')');
    if (!rule.returnType().isUniversal()) {
        builder.append(" returns "_s);
        serializeCustomPropertySyntaxAsCSSType(builder, rule.returnType());
    }
    return builder.toString();
}

template<typename Query> String queryText(const Query& query)
{
    StringBuilder builder;
    serialize(builder, query);
    return builder.toString();
}

void appendRule(std::vector<MargenCssRule>&, const StyleRuleBase&, uint32_t depth);

template<typename Rules> void appendRules(std::vector<MargenCssRule>& out, const Rules& rules, uint32_t depth)
{
    for (auto& rule : rules)
        appendRule(out, rule.get(), depth);
}

// Appends the description of a rule, then those of the rules inside it, one level deeper.
void appendRule(std::vector<MargenCssRule>& out, const StyleRuleBase& rule, uint32_t depth)
{
    auto declarationsText = [](const StyleProperties& properties) { return toStd(properties.asText(CSS::defaultSerializationContext())); };
    auto index = out.size();
    out.push_back({ });
    // The entry moves when the rules inside are appended, so it is filled first.
    auto& entry = out[index];
    entry.type = static_cast<uint32_t>(rule.type());
    entry.depth = depth;
    if (RefPtr styleRule = dynamicDowncast<StyleRule>(rule)) {
        entry.declarations = declarationsText(styleRule->properties());
        // A rule with nesting keeps the selector as it was written in a list of its own: selectorList() stays empty until
        // a style engine resolves `&`. Declarations between nested rules (NestedDeclarations) have the selector of the rule
        // they are in, and none of their own.
        if (RefPtr nesting = dynamicDowncast<StyleRuleWithNesting>(rule)) {
            entry.selector = toStd(nesting->originalSelectorList().selectorsText());
            appendRules(out, nesting->nestedRules(), depth + 1);
        } else if (!is<StyleRuleNestedDeclarations>(rule))
            entry.selector = toStd(styleRule->selectorList().selectorsText());
    } else if (RefPtr importRule = dynamicDowncast<StyleRuleImport>(rule)) {
        entry.href = toStd(importRule->href());
        StringBuilder conditions;
        if (!importRule->supportsText().isNull())
            conditions.append("supports("_s, importRule->supportsText(), ')');
        if (!importRule->mediaQueries().isEmpty())
            conditions.append(conditions.isEmpty() ? ""_s : " "_s, queryText(importRule->mediaQueries()));
        entry.prelude = toStd(conditions.toString());
        if (auto& layer = importRule->cascadeLayerName()) {
            entry.hasImportLayer = true;
            entry.layers.push_back(nameSegments(*layer));
        }
    } else if (RefPtr namespaceRule = dynamicDowncast<StyleRuleNamespace>(rule)) {
        entry.prefix = toStd(namespaceRule->prefix());
        entry.uri = toStd(namespaceRule->uri());
    } else if (RefPtr layerRule = dynamicDowncast<StyleRuleLayer>(rule)) {
        if (layerRule->isStatement()) {
            for (auto& name : layerRule->nameList())
                entry.layers.push_back(nameSegments(name));
        } else {
            entry.layers.push_back(nameSegments(layerRule->name()));
            appendRules(out, layerRule->childRules(), depth + 1);
        }
    } else if (RefPtr group = dynamicDowncast<StyleRuleGroup>(rule)) {
        if (RefPtr media = dynamicDowncast<StyleRuleMedia>(rule))
            entry.prelude = toStd(queryText(media->mediaQueries()));
        else if (RefPtr supports = dynamicDowncast<StyleRuleSupports>(rule))
            entry.prelude = toStd(supports->conditionText());
        else if (RefPtr container = dynamicDowncast<StyleRuleContainer>(rule))
            entry.prelude = toStd(queryText(container->containerQuery()));
        else if (RefPtr scope = dynamicDowncast<StyleRuleScope>(rule))
            entry.prelude = toStd(scopePrelude(*scope));
        else if (RefPtr function = dynamicDowncast<StyleRuleFunction>(rule))
            entry.prelude = toStd(functionPrelude(*function));
        appendRules(out, group->childRules(), depth + 1);
    } else if (RefPtr functionDeclarations = dynamicDowncast<StyleRuleFunctionDeclarations>(rule))
        entry.declarations = declarationsText(functionDeclarations->properties());
    else if (RefPtr keyframes = dynamicDowncast<StyleRuleKeyframes>(rule)) {
        entry.prelude = toStd(identifierText(keyframes->name()));
        appendRules(out, keyframes->keyframes(), depth + 1);
    } else if (RefPtr keyframe = dynamicDowncast<StyleRuleKeyframe>(rule)) {
        entry.prelude = toStd(keyframe->keyText());
        entry.declarations = declarationsText(keyframe->properties());
    } else if (RefPtr fontFace = dynamicDowncast<StyleRuleFontFace>(rule))
        entry.declarations = declarationsText(fontFace->properties());
    else if (RefPtr page = dynamicDowncast<StyleRulePage>(rule)) {
        entry.prelude = toStd(page->selector().selectorText());
        entry.declarations = declarationsText(page->properties());
    } else if (RefPtr positionTry = dynamicDowncast<StyleRulePositionTry>(rule)) {
        entry.prelude = toStd(identifierText(positionTry->name()));
        entry.declarations = declarationsText(positionTry->properties());
    } else if (RefPtr counterStyle = dynamicDowncast<StyleRuleCounterStyle>(rule)) {
        entry.prelude = toStd(identifierText(counterStyle->name()));
        entry.declarations = toStd(counterStyleText(*counterStyle));
    } else if (RefPtr property = dynamicDowncast<StyleRuleProperty>(rule)) {
        entry.prelude = toStd(identifierText(property->descriptor().name));
        entry.declarations = toStd(propertyDescriptorsText(property->descriptor()));
    } else if (RefPtr palette = dynamicDowncast<StyleRuleFontPaletteValues>(rule)) {
        entry.prelude = toStd(identifierText(palette->name()));
        entry.declarations = toStd(fontPaletteText(*palette));
    } else if (RefPtr features = dynamicDowncast<StyleRuleFontFeatureValues>(rule)) {
        entry.prelude = toStd(fontFamiliesText(features->fontFamilies()));
        entry.declarations = toStd(fontFeatureBlocksText(features->value()));
    } else if (RefPtr viewTransition = dynamicDowncast<StyleRuleViewTransition>(rule))
        entry.declarations = toStd(viewTransitionText(*viewTransition));
}

} // namespace

extern "C" {

// Parse a style sheet and describe its rules.
//
// WebKit's StyleSheetContents keeps four groups: leading @layer statements, @import rules, @namespace rules, then every other rule. Their
// concatenation (ruleCount()/ruleAt()) is the sheet's rule list in source order, which the parser's placement rules guarantee: a valid @import comes only
// after @charset and leading @layer statements, a valid @namespace only after those and imports, and a misplaced @import or @namespace is dropped by the
// parser exactly as in the engine (CSS Cascade 4 / CSS Namespaces). The sheet is created without a loader client, so StyleRuleImport::requestStyleSheet
// returns before fetching: imports are reported, never loaded. @charset is not a rule in WebKit's model (it only selects the encoding) and is not reported.
margen_css_rules* margen_css_parse_stylesheet(const char* css, size_t len)
{
    using namespace WebCore;
    auto* out = new margen_css_rules;
    auto sheet = StyleSheetContents::create(CSSParserContext { HTMLStandardMode });
    sheet->parseString(fromUTF8(css, len));
    for (unsigned i = 0; i < sheet->ruleCount(); ++i)
        appendRule(out->rules, *protect(sheet->ruleAt(i)), 0);
    return out;
}

size_t margen_css_rules_len(const margen_css_rules* rules)
{
    return rules ? rules->rules.size() : 0;
}

uint32_t margen_css_rules_type(const margen_css_rules* rules, size_t index)
{
    return rules && index < rules->rules.size() ? rules->rules[index].type : 0;
}

uint32_t margen_css_rules_depth(const margen_css_rules* rules, size_t index)
{
    return rules && index < rules->rules.size() ? rules->rules[index].depth : 0;
}

const char* margen_css_rules_selector(const margen_css_rules* rules, size_t index, size_t* len)
{
    if (!rules || index >= rules->rules.size()) {
        *len = 0;
        return nullptr;
    }
    *len = rules->rules[index].selector.size();
    return rules->rules[index].selector.data();
}

const char* margen_css_rules_declarations(const margen_css_rules* rules, size_t index, size_t* len)
{
    if (!rules || index >= rules->rules.size()) {
        *len = 0;
        return nullptr;
    }
    *len = rules->rules[index].declarations.size();
    return rules->rules[index].declarations.data();
}

const char* margen_css_rules_field(const margen_css_rules* rules, size_t index, uint32_t field, size_t* len)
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
    case 3: text = &rule.prelude; break;
    default:
        *len = 0;
        return nullptr;
    }
    *len = text->size();
    return text->data();
}

// Layer names of rule `index`: the count, each name's segment count, and one segment. `margen_css_rules_has_import_layer` tells an @import without a layer
// from one with the anonymous `layer` (both have no segments).
size_t margen_css_rules_layer_count(const margen_css_rules* rules, size_t index)
{
    return rules && index < rules->rules.size() ? rules->rules[index].layers.size() : 0;
}

uint32_t margen_css_rules_has_import_layer(const margen_css_rules* rules, size_t index)
{
    return rules && index < rules->rules.size() && rules->rules[index].hasImportLayer ? 1 : 0;
}

size_t margen_css_rules_layer_segment_count(const margen_css_rules* rules, size_t index, size_t layer)
{
    if (!rules || index >= rules->rules.size() || layer >= rules->rules[index].layers.size())
        return 0;
    return rules->rules[index].layers[layer].size();
}

const char* margen_css_rules_layer_segment(const margen_css_rules* rules, size_t index, size_t layer, size_t segment, size_t* len)
{
    if (!rules || index >= rules->rules.size() || layer >= rules->rules[index].layers.size() || segment >= rules->rules[index].layers[layer].size()) {
        *len = 0;
        return nullptr;
    }
    auto& text = rules->rules[index].layers[layer][segment];
    *len = text.size();
    return text.data();
}

void margen_css_rules_free(margen_css_rules* rules)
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
