// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's SVG DOM (the SVG element classes, their attribute parsing and reflection, length resolution) on a DOM tree created by
// the domtree crate. Nodes are the raw `WebCore::Node*` handles of domtree's C ABI, and every function runs on the process's engine thread (margen_wtf::engine). No
// SVG renderer, no filter, no rasteriser and no style resolution is behind it: where an SVG element asks the render or style layer, the
// layer registry answers with its null implementation.
#include "config.h"
#include "AffineTransform.h"
#include "DOMLayerRegistry.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "ExceptionOr.h"
#include "SVGElement.h"
#include "SVGElementTypeHelpers.h"
#include "SVGGraphicsElement.h"
#include "SVGLengthContext.h"
#include "SVGLengthValue.h"
#include "SVGNames.h"
#include "SVGParsingError.h"
#include "SVGSVGElement.h"
#include "SVGTransformList.h"
#include "SVGUnitTypes.h"
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <wtf/RefPtr.h>
#include <wtf/text/AtomString.h>
#include <wtf/text/WTFString.h>

// A node handle of margen/domtree.h is the engine's Node.
#define MARGEN_DOMTREE_HANDLE_TYPES
typedef WebCore::Node margen_dom_node;
#include <margen/svgdom.h>

// Every C function defined here is declared in margen/svgdom.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

namespace {

String fromUTF8(const char* data, size_t length)
{
    return String::fromUTF8(std::span<const char8_t> { reinterpret_cast<const char8_t*>(data), length });
}

char* copyOut(const String& string, size_t* length)
{
    auto utf8 = string.utf8();
    auto size = utf8.length();
    auto* out = static_cast<char*>(std::malloc(size + 1));
    std::memcpy(out, utf8.data(), size);
    out[size] = 0;
    if (length)
        *length = size;
    return out;
}

} // namespace

extern "C" {

// Registers the SVG namespace provider (the SVG element factory and document extensions) with the DOM layer registry:
// Document::createElementNS and the parsers ask it for the provider of the SVG namespace, and without one they make plain
// elements of an unknown namespace. Called once, by the Rust side's SVG_NAMESPACE initializer on the engine thread,
// before any other function here (the integrated engine registers the same provider in registerEngineDOMLayers()).
void margen_svg_register_namespace()
{
    registerSVGNamespace();
}

// An element in the SVG namespace, null when the name is invalid. Known SVG names create their class; unknown ones a plain SVGElement.
Node* margen_svg_create_element(Node* node, const char* name, size_t length)
{
    auto* document = dynamicDowncast<Document>(*node);
    if (!document)
        return nullptr;
    auto result = document->createElementNS(AtomString { SVGNames::svgNamespaceURI }, AtomString { fromUTF8(name, length) });
    if (result.hasException())
        return nullptr;
    return &Ref<Node> { result.releaseReturnValue() }.leakRef();
}

// 1 when the node is an SVGElement, 2 when it is an <svg> element, 0 otherwise.
int margen_svg_kind(Node* node)
{
    if (is<SVGSVGElement>(*node))
        return 2;
    return is<SVGElement>(*node) ? 1 : 0;
}

// The viewBox of an <svg> element after attribute parsing: 1 and four numbers when it is valid, 0 otherwise.
int margen_svg_view_box(Node* node, float* out)
{
    auto* svg = dynamicDowncast<SVGSVGElement>(*node);
    if (!svg || !svg->hasValidViewBox())
        return 0;
    auto box = svg->viewBox();
    out[0] = box.x();
    out[1] = box.y();
    out[2] = box.width();
    out[3] = box.height();
    return 1;
}

// The local transform of a graphics element (its transform attribute, the matrix of the list): 1 and a b c d e f, 0 when it is not one.
int margen_svg_transform_attribute(Node* node, double* out)
{
    auto* graphics = dynamicDowncast<SVGGraphicsElement>(*node);
    if (!graphics)
        return 0;
    auto matrix = graphics->transform().concatenate().value_or(AffineTransform { });
    out[0] = matrix.a();
    out[1] = matrix.b();
    out[2] = matrix.c();
    out[3] = matrix.d();
    out[4] = matrix.e();
    out[5] = matrix.f();
    return 1;
}

// A length attribute value in user units: parses `text` in the given mode (0 other, 1 width, 2 height) and resolves its unit with the
// element as context. Returns 0 on a parse error.
int margen_svg_resolve_length(Node* node, const char* text, size_t length, int mode, float* out)
{
    auto* element = dynamicDowncast<SVGElement>(*node);
    if (!element)
        return 0;
    SVGLengthMode lengthMode = mode == 1 ? SVGLengthMode::Width : mode == 2 ? SVGLengthMode::Height : SVGLengthMode::Other;
    SVGParsingError error = SVGParsingError::None;
    auto value = SVGLengthValue::construct(lengthMode, fromUTF8(text, length), error);
    if (error != SVGParsingError::None)
        return 0;
    *out = SVGLengthContext::resolveLength(element, SVGUnitTypes::SVG_UNIT_TYPE_USERSPACEONUSE, value);
    return 1;
}

// The canonical string of a parsed length (unit and number normalised), empty-null on a parse error.
char* margen_svg_normalize_length(const char* text, size_t length, size_t* outLength)
{
    SVGParsingError error = SVGParsingError::None;
    auto value = SVGLengthValue::construct(SVGLengthMode::Other, fromUTF8(text, length), error);
    if (error != SVGParsingError::None)
        return nullptr;
    return copyOut(value.valueAsString(), outLength);
}

// Frees a string returned by a margen_svg_* function. The strings are allocated here, so they are freed here.
void margen_svg_string_free(char* string)
{
    std::free(string);
}

} // extern "C"
