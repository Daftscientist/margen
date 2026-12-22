// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// The in-memory form of a RenderSnapshot (schema: docs/SNAPSHOT-SCHEMA.md). The capture code fills it,
// the serializers turn it into FlatBuffers bytes, JSON or a layout text, and the decoder fills it from bytes.
// Plain data only: no WebCore types, so it can be used and tested without the engine.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Margen::Snapshot {

enum Section : uint32_t {
    SectionTree = 1,
    SectionBoxes = 2,
    SectionStyles = 4,
    SectionFragments = 8,
};

struct RectF {
    float x { 0 }, y { 0 }, width { 0 }, height { 0 };
    bool operator==(const RectF&) const = default;
};

struct InsetsF {
    float top { 0 }, right { 0 }, bottom { 0 }, left { 0 };
    bool operator==(const InsetsF&) const = default;
};

struct NodeColumns {
    std::vector<int32_t> parent;
    std::vector<uint8_t> kind; // 0 Document, 1 Element, 2 Text
    std::vector<uint32_t> name;
    std::vector<int32_t> idAttr, classAttr, text;
    std::vector<uint32_t> attrFirst, attrCount, attrName, attrValue;
    std::vector<int32_t> box;
    bool operator==(const NodeColumns&) const = default;
};

struct BoxColumns {
    std::vector<int32_t> parent, node;
    std::vector<uint8_t> pseudo; // 0 None, 1 Before, 2 After, 3 Marker, 4 FirstLine, 5 FirstLetter, 6 Other
    std::vector<uint32_t> className;
    std::vector<uint8_t> anonymous;
    std::vector<int32_t> style;
    std::vector<RectF> borderBox, localBox, bounding;
    std::vector<InsetsF> padding, border, margin;
    std::vector<int32_t> transform, clip, scrollWidth, scrollHeight;
    bool operator==(const BoxColumns&) const = default;
};

struct LineColumns {
    std::vector<uint32_t> ownerBox;
    std::vector<RectF> rect;
    std::vector<float> baseline;
    bool operator==(const LineColumns&) const = default;
};

struct FragmentColumns {
    std::vector<uint32_t> box;
    std::vector<int32_t> line;
    std::vector<RectF> rect;
    std::vector<uint32_t> text, start, end, fontFamily;
    std::vector<float> fontSize;
    std::vector<uint16_t> fontWeight;
    std::vector<uint8_t> rtl;
    bool operator==(const FragmentColumns&) const = default;
};

struct StyleColumns {
    std::vector<uint32_t> first, count, prop, value;
    std::vector<uint8_t> used;
    bool operator==(const StyleColumns&) const = default;
};

struct Model {
    uint16_t versionMajor { 0 };
    uint16_t versionMinor { 1 };
    uint32_t sections { 0 };
    float viewportWidth { 0 }, viewportHeight { 0 }, devicePixelRatio { 1 };
    std::vector<std::string> strings;
    NodeColumns nodes;
    BoxColumns boxes;
    StyleColumns styles;
    LineColumns lines;
    FragmentColumns fragments;
    std::vector<float> transforms; // 16 floats per entry
    std::vector<RectF> clips;
    bool operator==(const Model&) const = default;
};

std::vector<uint8_t> toFlatBuffer(const Model&);
bool fromFlatBuffer(const uint8_t* data, size_t size, Model& out);
std::string toJSON(const Model&);
std::string toLayoutText(const Model&);

} // namespace Margen::Snapshot
