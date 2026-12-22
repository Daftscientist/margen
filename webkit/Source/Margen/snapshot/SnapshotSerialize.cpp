// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include "SnapshotModel.h"
#include "snapshot_generated.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace Margen::Snapshot {

namespace fb = flatbuffers;

// ---------------------------------------------------------------------------------------------------
// FlatBuffers

namespace {

std::vector<Rect> toGenerated(const std::vector<RectF>& in)
{
    std::vector<Rect> out;
    out.reserve(in.size());
    for (const auto& r : in)
        out.emplace_back(r.x, r.y, r.width, r.height);
    return out;
}

std::vector<Insets> toGenerated(const std::vector<InsetsF>& in)
{
    std::vector<Insets> out;
    out.reserve(in.size());
    for (const auto& r : in)
        out.emplace_back(r.top, r.right, r.bottom, r.left);
    return out;
}

template<typename Enum>
std::vector<Enum> toEnum(const std::vector<uint8_t>& in)
{
    std::vector<Enum> out;
    out.reserve(in.size());
    for (uint8_t v : in)
        out.push_back(static_cast<Enum>(v));
    return out;
}

template<typename T>
void copyVector(const fb::Vector<T>* in, std::vector<T>& out)
{
    out.clear();
    if (!in)
        return;
    out.reserve(in->size());
    for (fb::uoffset_t i = 0; i < in->size(); ++i)
        out.push_back(in->Get(i));
}

template<typename Enum>
void copyEnumVector(const fb::Vector<Enum>* in, std::vector<uint8_t>& out)
{
    out.clear();
    if (!in)
        return;
    out.reserve(in->size());
    for (fb::uoffset_t i = 0; i < in->size(); ++i)
        out.push_back(static_cast<uint8_t>(in->Get(i)));
}

void copyRects(const fb::Vector<const Rect*>* in, std::vector<RectF>& out)
{
    out.clear();
    if (!in)
        return;
    out.reserve(in->size());
    for (fb::uoffset_t i = 0; i < in->size(); ++i) {
        const Rect* r = in->Get(i);
        out.push_back({ r->x(), r->y(), r->width(), r->height() });
    }
}

void copyInsets(const fb::Vector<const Insets*>* in, std::vector<InsetsF>& out)
{
    out.clear();
    if (!in)
        return;
    out.reserve(in->size());
    for (fb::uoffset_t i = 0; i < in->size(); ++i) {
        const Insets* r = in->Get(i);
        out.push_back({ r->top(), r->right(), r->bottom(), r->left() });
    }
}

} // namespace

std::vector<uint8_t> toFlatBuffer(const Model& m)
{
    fb::FlatBufferBuilder b(4096);

    std::vector<fb::Offset<fb::String>> stringOffsets;
    stringOffsets.reserve(m.strings.size());
    for (const auto& s : m.strings)
        stringOffsets.push_back(b.CreateString(s));
    auto strings = b.CreateVector(stringOffsets);

    fb::Offset<Nodes> nodes = 0;
    if (m.sections & SectionTree) {
        auto kind = toEnum<NodeKind>(m.nodes.kind);
        nodes = CreateNodes(b, b.CreateVector(m.nodes.parent), b.CreateVector(kind), b.CreateVector(m.nodes.name),
            b.CreateVector(m.nodes.idAttr), b.CreateVector(m.nodes.classAttr), b.CreateVector(m.nodes.text),
            b.CreateVector(m.nodes.attrFirst), b.CreateVector(m.nodes.attrCount), b.CreateVector(m.nodes.attrName),
            b.CreateVector(m.nodes.attrValue), b.CreateVector(m.nodes.box));
    }

    fb::Offset<Boxes> boxes = 0;
    fb::Offset<Lines> lines = 0;
    fb::Offset<fb::Vector<float>> transforms = 0;
    fb::Offset<fb::Vector<const Rect*>> clips = 0;
    if (m.sections & SectionBoxes) {
        auto pseudo = toEnum<Pseudo>(m.boxes.pseudo);
        auto borderBox = toGenerated(m.boxes.borderBox);
        auto localBox = toGenerated(m.boxes.localBox);
        auto bounding = toGenerated(m.boxes.bounding);
        auto padding = toGenerated(m.boxes.padding);
        auto border = toGenerated(m.boxes.border);
        auto margin = toGenerated(m.boxes.margin);
        boxes = CreateBoxes(b, b.CreateVector(m.boxes.parent), b.CreateVector(m.boxes.node), b.CreateVector(pseudo),
            b.CreateVector(m.boxes.className), b.CreateVector(m.boxes.anonymous), b.CreateVector(m.boxes.style),
            b.CreateVectorOfStructs(borderBox), b.CreateVectorOfStructs(localBox), b.CreateVectorOfStructs(bounding),
            b.CreateVectorOfStructs(padding), b.CreateVectorOfStructs(border), b.CreateVectorOfStructs(margin),
            b.CreateVector(m.boxes.transform), b.CreateVector(m.boxes.clip), b.CreateVector(m.boxes.scrollWidth),
            b.CreateVector(m.boxes.scrollHeight));
        auto lineRects = toGenerated(m.lines.rect);
        lines = CreateLines(b, b.CreateVector(m.lines.ownerBox), b.CreateVectorOfStructs(lineRects), b.CreateVector(m.lines.baseline));
        transforms = b.CreateVector(m.transforms);
        auto clipRects = toGenerated(m.clips);
        clips = b.CreateVectorOfStructs(clipRects);
    }

    fb::Offset<Styles> styles = 0;
    if (m.sections & SectionStyles) {
        styles = CreateStyles(b, b.CreateVector(m.styles.first), b.CreateVector(m.styles.count), b.CreateVector(m.styles.prop),
            b.CreateVector(m.styles.value), b.CreateVector(m.styles.used));
    }

    fb::Offset<Fragments> fragments = 0;
    if (m.sections & SectionFragments) {
        auto rects = toGenerated(m.fragments.rect);
        fragments = CreateFragments(b, b.CreateVector(m.fragments.box), b.CreateVector(m.fragments.line), b.CreateVectorOfStructs(rects),
            b.CreateVector(m.fragments.text), b.CreateVector(m.fragments.start), b.CreateVector(m.fragments.end),
            b.CreateVector(m.fragments.fontFamily), b.CreateVector(m.fragments.fontSize), b.CreateVector(m.fragments.fontWeight),
            b.CreateVector(m.fragments.rtl));
    }

    auto root = CreateSnapshot(b, m.versionMajor, m.versionMinor, m.sections, m.viewportWidth, m.viewportHeight,
        m.devicePixelRatio, strings, nodes, boxes, styles, lines, fragments, transforms, clips);
    FinishSnapshotBuffer(b, root);
    return std::vector<uint8_t>(b.GetBufferPointer(), b.GetBufferPointer() + b.GetSize());
}

bool fromFlatBuffer(const uint8_t* data, size_t size, Model& out)
{
    fb::Verifier verifier(data, size);
    if (!VerifySnapshotBuffer(verifier))
        return false;
    const Snapshot* s = GetSnapshot(data);

    out = Model { };
    out.versionMajor = s->version_major();
    out.versionMinor = s->version_minor();
    out.sections = s->sections();
    out.viewportWidth = s->viewport_width();
    out.viewportHeight = s->viewport_height();
    out.devicePixelRatio = s->device_pixel_ratio();
    if (const auto* strings = s->strings()) {
        for (fb::uoffset_t i = 0; i < strings->size(); ++i)
            out.strings.push_back(strings->Get(i)->str());
    }

    if (const Nodes* n = s->nodes()) {
        copyVector(n->parent(), out.nodes.parent);
        copyEnumVector(n->kind(), out.nodes.kind);
        copyVector(n->name(), out.nodes.name);
        copyVector(n->id_attr(), out.nodes.idAttr);
        copyVector(n->class_attr(), out.nodes.classAttr);
        copyVector(n->text(), out.nodes.text);
        copyVector(n->attr_first(), out.nodes.attrFirst);
        copyVector(n->attr_count(), out.nodes.attrCount);
        copyVector(n->attr_name(), out.nodes.attrName);
        copyVector(n->attr_value(), out.nodes.attrValue);
        copyVector(n->box(), out.nodes.box);
    }
    if (const Boxes* x = s->boxes()) {
        copyVector(x->parent(), out.boxes.parent);
        copyVector(x->node(), out.boxes.node);
        copyEnumVector(x->pseudo(), out.boxes.pseudo);
        copyVector(x->class_name(), out.boxes.className);
        copyVector(x->anonymous(), out.boxes.anonymous);
        copyVector(x->style(), out.boxes.style);
        copyRects(x->border_box(), out.boxes.borderBox);
        copyRects(x->local_box(), out.boxes.localBox);
        copyRects(x->bounding(), out.boxes.bounding);
        copyInsets(x->padding(), out.boxes.padding);
        copyInsets(x->border(), out.boxes.border);
        copyInsets(x->margin(), out.boxes.margin);
        copyVector(x->transform(), out.boxes.transform);
        copyVector(x->clip(), out.boxes.clip);
        copyVector(x->scroll_width(), out.boxes.scrollWidth);
        copyVector(x->scroll_height(), out.boxes.scrollHeight);
    }
    if (const Lines* l = s->lines()) {
        copyVector(l->owner_box(), out.lines.ownerBox);
        copyRects(l->rect(), out.lines.rect);
        copyVector(l->baseline(), out.lines.baseline);
    }
    if (const Fragments* f = s->fragments()) {
        copyVector(f->box(), out.fragments.box);
        copyVector(f->line(), out.fragments.line);
        copyRects(f->rect(), out.fragments.rect);
        copyVector(f->text(), out.fragments.text);
        copyVector(f->start(), out.fragments.start);
        copyVector(f->end(), out.fragments.end);
        copyVector(f->font_family(), out.fragments.fontFamily);
        copyVector(f->font_size(), out.fragments.fontSize);
        copyVector(f->font_weight(), out.fragments.fontWeight);
        copyVector(f->rtl(), out.fragments.rtl);
    }
    if (const Styles* st = s->styles()) {
        copyVector(st->first(), out.styles.first);
        copyVector(st->count(), out.styles.count);
        copyVector(st->prop(), out.styles.prop);
        copyVector(st->value(), out.styles.value);
        copyVector(st->used(), out.styles.used);
    }
    copyVector(s->transforms(), out.transforms);
    copyRects(s->clips(), out.clips);
    return true;
}

// ---------------------------------------------------------------------------------------------------
// JSON

namespace {

class Json {
public:
    std::string out;

    void raw(const char* text) { out += text; }

    void string(const std::string& s)
    {
        out += '"';
        for (unsigned char c : s) {
            switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buffer[8];
                    std::snprintf(buffer, sizeof buffer, "\\u%04x", c);
                    out += buffer;
                } else
                    out += static_cast<char>(c);
            }
        }
        out += '"';
    }

    void number(float v)
    {
        char buffer[32];
        if (std::isfinite(v))
            std::snprintf(buffer, sizeof buffer, "%.9g", v);
        else
            std::snprintf(buffer, sizeof buffer, "0");
        out += buffer;
    }

    template<typename T>
    void integer(T v) { out += std::to_string(v); }

    template<typename T>
    void ints(const char* key, const std::vector<T>& values)
    {
        field(key);
        out += '[';
        for (size_t i = 0; i < values.size(); ++i) {
            if (i)
                out += ',';
            integer(static_cast<int64_t>(values[i]));
        }
        out += ']';
    }

    void floats(const char* key, const std::vector<float>& values)
    {
        field(key);
        out += '[';
        for (size_t i = 0; i < values.size(); ++i) {
            if (i)
                out += ',';
            number(values[i]);
        }
        out += ']';
    }

    void rects(const char* key, const std::vector<RectF>& values)
    {
        field(key);
        out += '[';
        for (size_t i = 0; i < values.size(); ++i) {
            if (i)
                out += ',';
            out += '[';
            number(values[i].x); out += ','; number(values[i].y); out += ','; number(values[i].width); out += ','; number(values[i].height);
            out += ']';
        }
        out += ']';
    }

    void insets(const char* key, const std::vector<InsetsF>& values)
    {
        field(key);
        out += '[';
        for (size_t i = 0; i < values.size(); ++i) {
            if (i)
                out += ',';
            out += '[';
            number(values[i].top); out += ','; number(values[i].right); out += ','; number(values[i].bottom); out += ','; number(values[i].left);
            out += ']';
        }
        out += ']';
    }

    void field(const char* key)
    {
        if (!out.empty() && out.back() != '{' && out.back() != ',')
            out += ',';
        out += '"';
        out += key;
        out += "\":";
    }

    void open(const char* key)
    {
        field(key);
        out += '{';
    }
    void close() { out += '}'; }
};

} // namespace

std::string toJSON(const Model& m)
{
    Json j;
    j.raw("{");
    j.field("version");
    j.raw("[");
    j.integer(m.versionMajor);
    j.raw(",");
    j.integer(m.versionMinor);
    j.raw("]");
    j.field("sections");
    j.integer(m.sections);
    j.field("viewport");
    j.raw("[");
    j.number(m.viewportWidth);
    j.raw(",");
    j.number(m.viewportHeight);
    j.raw("]");
    j.field("device_pixel_ratio");
    j.number(m.devicePixelRatio);
    j.field("strings");
    j.raw("[");
    for (size_t i = 0; i < m.strings.size(); ++i) {
        if (i)
            j.raw(",");
        j.string(m.strings[i]);
    }
    j.raw("]");

    if (m.sections & SectionTree) {
        j.open("nodes");
        j.ints("parent", m.nodes.parent);
        j.ints("kind", m.nodes.kind);
        j.ints("name", m.nodes.name);
        j.ints("id_attr", m.nodes.idAttr);
        j.ints("class_attr", m.nodes.classAttr);
        j.ints("text", m.nodes.text);
        j.ints("attr_first", m.nodes.attrFirst);
        j.ints("attr_count", m.nodes.attrCount);
        j.ints("attr_name", m.nodes.attrName);
        j.ints("attr_value", m.nodes.attrValue);
        j.ints("box", m.nodes.box);
        j.close();
    }
    if (m.sections & SectionBoxes) {
        j.open("boxes");
        j.ints("parent", m.boxes.parent);
        j.ints("node", m.boxes.node);
        j.ints("pseudo", m.boxes.pseudo);
        j.ints("class_name", m.boxes.className);
        j.ints("anonymous", m.boxes.anonymous);
        j.ints("style", m.boxes.style);
        j.rects("border_box", m.boxes.borderBox);
        j.rects("local_box", m.boxes.localBox);
        j.rects("bounding", m.boxes.bounding);
        j.insets("padding", m.boxes.padding);
        j.insets("border", m.boxes.border);
        j.insets("margin", m.boxes.margin);
        j.ints("transform", m.boxes.transform);
        j.ints("clip", m.boxes.clip);
        j.ints("scroll_width", m.boxes.scrollWidth);
        j.ints("scroll_height", m.boxes.scrollHeight);
        j.close();
        j.open("lines");
        j.ints("owner_box", m.lines.ownerBox);
        j.rects("rect", m.lines.rect);
        j.floats("baseline", m.lines.baseline);
        j.close();
        j.floats("transforms", m.transforms);
        j.rects("clips", m.clips);
    }
    if (m.sections & SectionStyles) {
        j.open("styles");
        j.ints("first", m.styles.first);
        j.ints("count", m.styles.count);
        j.ints("prop", m.styles.prop);
        j.ints("value", m.styles.value);
        j.ints("used", m.styles.used);
        j.close();
    }
    if (m.sections & SectionFragments) {
        j.open("fragments");
        j.ints("box", m.fragments.box);
        j.ints("line", m.fragments.line);
        j.rects("rect", m.fragments.rect);
        j.ints("text", m.fragments.text);
        j.ints("start", m.fragments.start);
        j.ints("end", m.fragments.end);
        j.ints("font_family", m.fragments.fontFamily);
        j.floats("font_size", m.fragments.fontSize);
        j.ints("font_weight", m.fragments.fontWeight);
        j.ints("rtl", m.fragments.rtl);
        j.close();
    }
    j.raw("}");
    return j.out;
}

// ---------------------------------------------------------------------------------------------------
// Layout text (the engine's classic render-tree dump, generated from the snapshot)

namespace {

std::string num(float v)
{
    char buffer[32];
    float rounded = std::round(v);
    if (std::fabs(v - rounded) < 0.005f)
        std::snprintf(buffer, sizeof buffer, "%d", static_cast<int>(rounded));
    else
        std::snprintf(buffer, sizeof buffer, "%.2f", v);
    return buffer;
}

std::string upper(std::string s)
{
    for (char& c : s)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

const std::string& str(const Model& m, uint32_t index)
{
    static const std::string empty;
    return index < m.strings.size() ? m.strings[index] : empty;
}

} // namespace

std::string toLayoutText(const Model& m)
{
    std::string out;
    size_t boxCount = m.boxes.parent.size();
    std::vector<int> depth(boxCount, 0);
    // Fragments grouped by box, in snapshot (visual) order.
    std::vector<std::vector<size_t>> fragmentsOf(boxCount);
    for (size_t i = 0; i < m.fragments.box.size(); ++i) {
        if (m.fragments.box[i] < boxCount)
            fragmentsOf[m.fragments.box[i]].push_back(i);
    }

    for (size_t i = 0; i < boxCount; ++i) {
        int parent = m.boxes.parent[i];
        depth[i] = parent < 0 ? 0 : depth[parent] + 1;
        std::string indent(static_cast<size_t>(depth[i]) * 2, ' ');
        const std::string& className = str(m, m.boxes.className[i]);
        std::string label;
        int node = m.boxes.node[i];
        if (m.boxes.anonymous[i])
            label = " (anonymous)";
        else if (node >= 0 && static_cast<size_t>(node) < m.nodes.kind.size()) {
            label = m.nodes.kind[node] == 2 ? " {#text}" : " {" + upper(str(m, m.nodes.name[node])) + "}";
        }
        const RectF& r = m.boxes.localBox[i];
        out += indent + className + label + " at (" + num(r.x) + "," + num(r.y) + ") size " + num(r.width) + "x" + num(r.height) + "\n";
        for (size_t f : fragmentsOf[i]) {
            const RectF& fr = m.fragments.rect[f];
            const RectF& origin = m.boxes.borderBox[i];
            out += indent + "  text run at (" + num(fr.x - origin.x) + "," + num(fr.y - origin.y) + ") width " + num(fr.width) + ": \"" + str(m, m.fragments.text[f]) + "\"\n";
        }
    }
    return out;
}

} // namespace Margen::Snapshot
