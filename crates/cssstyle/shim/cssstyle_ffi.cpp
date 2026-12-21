// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebKit's style resolution on a DOM tree created by the domtree crate: the style layer registration, the
// viewport a document without a host is styled for, and computed values by property name.
// Nodes and documents are the raw `WebCore::Node*` handles of domtree's C ABI, and every function runs on the process's
// engine thread (margen_wtf::engine). No render tree, layout or page is behind it: values are computed values (what
// the cascade and the style builder produce), never used values that need a laid-out box.
#include "config.h"
#include "CSSPropertyNames.h"
#include "CSSPropertyParser.h"
#include "CSSSerializationContext.h"
#include "CSSValuePool.h"
#include "ComputedStyleSerializer.h"
#include "DOMLayerRegistry.h"
#include "DOMStyleLayer.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "StyleComputedStyle.h"
#include "StyleStandaloneViewport.h"
#include "StyleThemeAdwaita.h"
#include <cstdlib>
#include <cstring>
#include <wtf/text/AtomString.h>
#include <wtf/text/WTFString.h>

// A node handle of margen/domtree.h is the engine's Node.
namespace WebCore {
class Node;
}
#define MARGEN_DOMTREE_HANDLE_TYPES
typedef WebCore::Node margen_dom_node;
#include <margen/cssstyle.h>

// Every C function defined here is declared in margen/cssstyle.h, which the compiler checks it against.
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

// The computed style of a connected element, resolved (with its ancestors) when missing or out of date, as
// Element::computedStyle() and getComputedStyle() resolve it for an element without a renderer.
const Style::ComputedStyle* resolvedStyle(Element& element)
{
    if (!element.isConnected())
        return nullptr;
    return DOMLayerRegistry::style().resolveComputedStyle(element, ResolveComputedStyleMode::Normal);
}

} // namespace

extern "C" {

// Installs the style theme (Adwaita: system colours and the form control styles) and registers the style layer with the
// DOM layer registry, which the DOM asks for style sheets, style resolution and media queries; without it a document
// has no style. Called once, by the Rust side's STYLE_LAYER initializer on the engine thread, before any other function
// here. The integrated engine installs the same theme and registers the same layer (registerEngineDOMLayers()).
void margen_style_register_layer()
{
    initializeDefaultStyleTheme();
    registerStyleLayer();
}

// Gives a document without a host (every document the domtree crate creates) a viewport of `width` x `height` CSS pixels,
// which viewport-percentage units and the viewport media features measure. Returns 1, or 0 when `documentNode` is not a
// document or the document has a host.
int margen_style_set_viewport(Node* documentNode, unsigned width, unsigned height)
{
    RefPtr document = dynamicDowncast<Document>(documentNode);
    if (!document)
        return 0;
    return Style::setStandaloneViewport(*document, { IntSize(clampTo<int>(width), clampTo<int>(height)) });
}

// The computed value of a property of an element, serialized as getComputedStyle() serializes computed values: a
// longhand, a shorthand, or a custom property (`--name`). Returns a UTF-8 string (free it with margen_style_string_free()), or
// null when the node is not a connected element (status 1) or the property name is unknown (status 2).
char* margen_style_computed_value(Node* node, const char* name, size_t nameLength, size_t* outLength, int* status)
{
    *status = 0;
    RefPtr element = dynamicDowncast<Element>(node);
    auto* style = element ? resolvedStyle(*element) : nullptr;
    if (!style) {
        *status = 1;
        return nullptr;
    }
    auto propertyName = fromUTF8(name, nameLength);
    CSS::SerializationContext context;
    if (propertyName.startsWith("--"_s))
        return copyOut(Style::ComputedStyleSerializer::customPropertyValueSerialization(*style, AtomString { propertyName }, context), outLength);
    auto property = cssPropertyID(propertyName);
    if (property == CSSPropertyInvalid) {
        *status = 2;
        return nullptr;
    }
    return copyOut(Style::ComputedStyleSerializer::propertyValueSerialization(*style, property, context, CSSValuePool::singleton()), outLength);
}

// Frees a string returned by a margen_style_* function. The strings are allocated here, so they are freed here.
void margen_style_string_free(char* string)
{
    std::free(string);
}

} // extern "C"
