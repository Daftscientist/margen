// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include "view_support.h"
#include "popups.h"
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <utility>

using namespace Margen;

namespace MargenView {

namespace {

// A small JSON reader for snapshotJSON() output (numbers, strings, arrays, objects).
struct Json {
    enum class Type { Number, String, Array, Object } type { Type::Number };
    double number { 0 };
    std::string string;
    std::vector<Json> array;
    std::vector<std::string> keys;
    std::vector<Json> values;

    const Json* get(const char* key) const
    {
        for (size_t i = 0; i < keys.size(); ++i) {
            if (keys[i] == key)
                return &values[i];
        }
        return nullptr;
    }
    size_t size() const { return array.size(); }
    const Json& at(size_t i) const { return array[i]; }
    double num(size_t i, double fallback = 0) const { return i < array.size() ? array[i].number : fallback; }
};

class JsonReader {
public:
    explicit JsonReader(const std::string& text)
        : m_text(text)
    {
    }
    bool parse(Json& out)
    {
        return value(out);
    }

private:
    void space()
    {
        while (m_at < m_text.size() && std::isspace(static_cast<unsigned char>(m_text[m_at])))
            ++m_at;
    }
    bool value(Json& out)
    {
        space();
        if (m_at >= m_text.size())
            return false;
        char c = m_text[m_at];
        if (c == '{') {
            out.type = Json::Type::Object;
            ++m_at;
            space();
            if (m_text[m_at] == '}') {
                ++m_at;
                return true;
            }
            for (;;) {
                space();
                Json key;
                if (!stringValue(key))
                    return false;
                space();
                if (m_at >= m_text.size() || m_text[m_at++] != ':')
                    return false;
                Json v;
                if (!value(v))
                    return false;
                out.keys.push_back(std::move(key.string));
                out.values.push_back(std::move(v));
                space();
                if (m_at >= m_text.size())
                    return false;
                char d = m_text[m_at++];
                if (d == '}')
                    return true;
                if (d != ',')
                    return false;
            }
        }
        if (c == '[') {
            out.type = Json::Type::Array;
            ++m_at;
            space();
            if (m_text[m_at] == ']') {
                ++m_at;
                return true;
            }
            for (;;) {
                Json v;
                if (!value(v))
                    return false;
                out.array.push_back(std::move(v));
                space();
                if (m_at >= m_text.size())
                    return false;
                char d = m_text[m_at++];
                if (d == ']')
                    return true;
                if (d != ',')
                    return false;
            }
        }
        if (c == '"')
            return stringValue(out);
        char* end = nullptr;
        out.type = Json::Type::Number;
        out.number = std::strtod(m_text.c_str() + m_at, &end);
        if (end == m_text.c_str() + m_at)
            return false;
        m_at = static_cast<size_t>(end - m_text.c_str());
        return true;
    }
    bool stringValue(Json& out)
    {
        space();
        if (m_at >= m_text.size() || m_text[m_at] != '"')
            return false;
        ++m_at;
        out.type = Json::Type::String;
        out.string.clear();
        while (m_at < m_text.size() && m_text[m_at] != '"') {
            char c = m_text[m_at++];
            if (c == '\\' && m_at < m_text.size()) {
                char e = m_text[m_at++];
                switch (e) {
                case 'n': out.string += '\n'; break;
                case 't': out.string += '\t'; break;
                case 'r': out.string += '\r'; break;
                case 'b': out.string += '\b'; break;
                case 'f': out.string += '\f'; break;
                case 'u': {
                    unsigned code = static_cast<unsigned>(std::strtoul(m_text.substr(m_at, 4).c_str(), nullptr, 16));
                    m_at += 4;
                    if (code < 0x80)
                        out.string += static_cast<char>(code);
                    else if (code < 0x800) {
                        out.string += static_cast<char>(0xC0 | (code >> 6));
                        out.string += static_cast<char>(0x80 | (code & 0x3F));
                    } else {
                        out.string += static_cast<char>(0xE0 | (code >> 12));
                        out.string += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                        out.string += static_cast<char>(0x80 | (code & 0x3F));
                    }
                    break;
                }
                default: out.string += e;
                }
            } else
                out.string += c;
        }
        if (m_at >= m_text.size())
            return false;
        ++m_at;
        return true;
    }

    const std::string& m_text;
    size_t m_at { 0 };
};

std::string stringAt(const Json& strings, double index)
{
    size_t i = static_cast<size_t>(index);
    return index >= 0 && i < strings.size() ? strings.at(i).string : std::string();
}

} // namespace

std::vector<double> measureTexts(Engine& engine, const std::vector<std::string>& texts, const std::string& css)
{
    std::vector<double> widths;
    auto page = engine.createPage("margen-measure", 1000, 400, 1.0f);
    if (!page)
        return widths;
    std::string html = "<!DOCTYPE html><html><head><meta charset=utf-8><style>body{margin:0}div{white-space:pre}span{display:inline-block;" + css + "}</style></head><body>";
    for (const std::string& text : texts)
        html += "<div><span>" + htmlEscape(text) + "</span></div>";
    html += "</body></html>";
    if (!page->loadHTML(html, "margen-measure:///", "text/html"))
        return widths;
    SnapshotOptions options;
    options.sections = SnapshotTree | SnapshotBoxes;
    Json root;
    std::string json = page->snapshotJSON(options);
    if (!JsonReader(json).parse(root))
        return widths;
    const Json *strings = root.get("strings"), *nodes = root.get("nodes"), *boxes = root.get("boxes");
    if (!strings || !nodes || !boxes)
        return widths;
    const Json *name = nodes->get("name"), *box = nodes->get("box"), *kind = nodes->get("kind"), *borderBox = boxes->get("border_box");
    if (!name || !box || !kind || !borderBox)
        return widths;
    for (size_t i = 0; i < name->size(); ++i) {
        if (kind->num(i) != 1 || stringAt(*strings, name->num(i)) != "span")
            continue;
        int b = static_cast<int>(box->num(i, -1));
        widths.push_back(b >= 0 && static_cast<size_t>(b) < borderBox->size() ? std::ceil(borderBox->at(b).num(2)) : 0);
    }
    if (widths.size() != texts.size())
        widths.clear();
    return widths;
}

std::string resolveUrl(const std::string& base, const std::string& reference)
{
    if (reference.empty())
        return base;
    size_t colon = reference.find(':');
    size_t slash = reference.find_first_of("/?#");
    if (colon != std::string::npos && colon > 0 && (slash == std::string::npos || colon < slash) && std::isalpha(static_cast<unsigned char>(reference[0])))
        return reference; // has a scheme
    size_t schemeEnd = base.find("://");
    std::string origin = schemeEnd == std::string::npos ? std::string() : base.substr(0, base.find('/', schemeEnd + 3) == std::string::npos ? base.size() : base.find('/', schemeEnd + 3));
    std::string basePath = base.substr(origin.size());
    size_t cut = basePath.find_first_of("?#");
    std::string baseNoQuery = basePath.substr(0, cut);
    if (reference[0] == '#')
        return origin + baseNoQuery + reference;
    if (reference.compare(0, 2, "//") == 0)
        return base.substr(0, schemeEnd == std::string::npos ? 0 : schemeEnd) + ":" + reference;
    size_t suffixAt = reference.find_first_of("?#");
    std::string path = reference.substr(0, suffixAt), suffix = suffixAt == std::string::npos ? std::string() : reference.substr(suffixAt);
    std::string full = path.empty() ? baseNoQuery : path[0] == '/' ? path : baseNoQuery.substr(0, baseNoQuery.rfind('/') + 1) + path;
    // Remove dot segments.
    std::vector<std::string> parts;
    size_t at = 0;
    while (at <= full.size()) {
        size_t next = full.find('/', at);
        std::string part = full.substr(at, next == std::string::npos ? std::string::npos : next - at);
        if (part == "..") {
            if (parts.size() > 1)
                parts.pop_back();
        } else if (part != ".")
            parts.push_back(part);
        if (next == std::string::npos)
            break;
        at = next + 1;
    }
    std::string normalized;
    for (size_t i = 0; i < parts.size(); ++i)
        normalized += (i ? "/" : "") + parts[i];
    return origin + normalized + suffix;
}

namespace {

// The snapshot tables needed to hit-test a point and walk up from the node found.
struct HitTables {
    Json root;
    const Json *strings { nullptr }, *boxNode { nullptr }, *borderBox { nullptr }, *parent { nullptr }, *name { nullptr }, *attrFirst { nullptr }, *attrCount { nullptr }, *attrName { nullptr }, *attrValue { nullptr };

    bool load(Page& page)
    {
        SnapshotOptions options;
        options.sections = SnapshotTree | SnapshotBoxes;
        std::string json = page.snapshotJSON(options);
        if (!JsonReader(json).parse(root))
            return false;
        strings = root.get("strings");
        const Json *nodes = root.get("nodes"), *boxes = root.get("boxes");
        if (!strings || !nodes || !boxes)
            return false;
        boxNode = boxes->get("node");
        borderBox = boxes->get("border_box");
        parent = nodes->get("parent");
        name = nodes->get("name");
        attrFirst = nodes->get("attr_first");
        attrCount = nodes->get("attr_count");
        attrName = nodes->get("attr_name");
        attrValue = nodes->get("attr_value");
        return boxNode && borderBox && parent && name && attrFirst && attrCount && attrName && attrValue;
    }

    // The last node (paint order) whose box contains the point, or -1.
    int nodeAt(double px, double py) const
    {
        int hit = -1;
        for (size_t i = 0; i < borderBox->size(); ++i) {
            if (boxNode->num(i, -1) < 0)
                continue;
            const Json& r = borderBox->at(i);
            if (px >= r.num(0) && px < r.num(0) + r.num(2) && py >= r.num(1) && py < r.num(1) + r.num(3))
                hit = static_cast<int>(boxNode->num(i));
        }
        return hit;
    }

    int parentOf(int node) const { return static_cast<int>(parent->num(static_cast<size_t>(node), -1)); }
    std::string tag(int node) const { return stringAt(*strings, name->num(static_cast<size_t>(node))); }
    std::string attribute(int node, const char* wanted) const
    {
        size_t first = static_cast<size_t>(attrFirst->num(static_cast<size_t>(node))), count = static_cast<size_t>(attrCount->num(static_cast<size_t>(node)));
        for (size_t k = first; k < first + count; ++k) {
            if (stringAt(*strings, attrName->num(k)) == wanted)
                return stringAt(*strings, attrValue->num(k));
        }
        return std::string();
    }
};

} // namespace

std::string linkAt(Page& page, const std::string& baseUrl, double x, double y)
{
    double scrollX = 0, scrollY = 0;
    page.scrollPosition(scrollX, scrollY);
    HitTables tables;
    if (!tables.load(page))
        return std::string();
    for (int node = tables.nodeAt(x + scrollX, y + scrollY); node > 0; node = tables.parentOf(node)) {
        if (tables.tag(node) != "a")
            continue;
        std::string href = tables.attribute(node, "href");
        if (!href.empty())
            return resolveUrl(baseUrl, href);
    }
    return std::string();
}

std::string controlIdAt(Page& page, double x, double y)
{
    double scrollX = 0, scrollY = 0;
    page.scrollPosition(scrollX, scrollY);
    HitTables tables;
    if (!tables.load(page))
        return std::string();
    for (int node = tables.nodeAt(x + scrollX, y + scrollY); node > 0; node = tables.parentOf(node)) {
        std::string tag = tables.tag(node);
        if (tag != "input" && tag != "select")
            continue;
        return tables.attribute(node, "id");
    }
    return std::string();
}

} // namespace MargenView
